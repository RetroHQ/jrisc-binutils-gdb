/* tc-jrisc.c -- Assembler for the Atari Jaguar RISC processors
   (TOM GPU and JERRY DSP).
   Copyright (C) 2026 Free Software Foundation, Inc.

   This file is part of GAS, the GNU Assembler.

   GAS is free software; you can redistribute it and/or modify
   it under the terms of the GNU General Public License as published by
   the Free Software Foundation; either version 3, or (at your option)
   any later version.

   GAS is distributed in the hope that it will be useful,
   but WITHOUT ANY WARRANTY; without even the implied warranty of
   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
   GNU General Public License for more details.

   You should have received a copy of the GNU General Public License
   along with GAS; see the file COPYING.  If not, write to
   the Free Software Foundation, 51 Franklin Street - Fifth Floor,
   Boston, MA 02110-1301, USA.  */

/* The accepted syntax follows Atari's MADMAC (and RMAC):

	movei	#$f03000,r0
	load	(r14+2),r1
	store	r1,(r0)
	jr	ne,loop
	jump	t,(r2)

   with GNU directives.  */

#include "as.h"
#include "safe-ctype.h"
#include "dwarf2dbg.h"
#include "dw2gencfi.h"
#include "opcode/jrisc.h"
#include "elf/jrisc.h"

const char comment_chars[] = ";";
const char line_comment_chars[] = ";*#";
const char line_separator_chars[] = "";
const char EXP_CHARS[] = "eE";
const char FLT_CHARS[] = "rRsSfFdD";

/* Command line state.  */
static unsigned int jrisc_core = JRISC_GPU;
static bool jrisc_core_explicit;
static bool jrisc_relax;
static bool warn_hazards = true;
static bool auto_nop;

/* What to do about a pipeline hazard (see check_pipeline).  */
static enum
{
  PIPELINE_ERROR,
  PIPELINE_WARN,
  PIPELINE_IGNORE
} pipeline_hazards = PIPELINE_ERROR;

static htab_t opcode_hash;
static htab_t equr_hash;

/* Fixup types that must be resolved at assembly time, numbered after
   the real relocations.  */
#define JRISC_FIX_IMM(kind) \
  ((bfd_reloc_code_real_type) (BFD_RELOC_UNUSED + 1 + (kind)))
#define JRISC_FIX_IS_IMM(r) \
  ((int) (r) > (int) BFD_RELOC_UNUSED \
   && (int) (r) <= (int) BFD_RELOC_UNUSED + 1 + JRISC_IMM_IDX)
#define JRISC_FIX_KIND(r) \
  ((enum jrisc_imm) ((int) (r) - (int) BFD_RELOC_UNUSED - 1))

/* Relaxation of "jr": state 0 is the 2-byte JR, state 1 the 8-byte
   "movei #target,r28 ; jump cc,(r28)".  The aim is measured from the
   JR itself; the displacement from PC+2 must lie in -32..30.  */
const relax_typeS md_relax_table[] =
{
  /* forward  backward  length  more */
  {   32,      -30,      2,      1 },
  {    0,        0,      8,      0 },
};

/* Hazard tracking: where the previous instruction ended and what it
   was.  An instruction that starts exactly there executes in its
   delay slot.  */
static struct
{
  fragS *frag;
  addressT end;
  segT seg;
  unsigned int flags;
  const char *name;
} prev_insn;

void
jrisc_flush_pending_output (void)
{
  prev_insn.frag = NULL;
}

static void
note_insn (const struct jrisc_opcode *op)
{
  prev_insn.frag = frag_now;
  prev_insn.end = frag_now_fix ();
  prev_insn.seg = now_seg;
  prev_insn.flags = op->flags;
  prev_insn.name = op->name;
}

static bool
in_delay_slot (void)
{
  return (prev_insn.frag == frag_now
	  && prev_insn.seg == now_seg
	  && prev_insn.end == frag_now_fix ()
	  && (prev_insn.flags & JRISC_F_BRANCH) != 0);
}

static void
emit_word (unsigned int insn)
{
  md_number_to_chars (frag_more (2), insn, 2);
}

/* Check OP against the instruction in front of it.  */

static void
check_hazards (const struct jrisc_opcode *op)
{
  const char *what = NULL;

  if (!in_delay_slot ())
    return;

  if ((op->flags & JRISC_F_BRANCH) != 0)
    what = _("a jump in the delay slot of `%s' is undefined");
  else if ((op->flags & JRISC_F_MOVEI) != 0)
    what = _("movei in the delay slot of `%s' does not work reliably");

  if (what == NULL)
    return;

  if (auto_nop)
    {
      if (warn_hazards)
	as_warn (_("inserted nop after `%s'; `%s' no longer executes in "
		   "its delay slot"), prev_insn.name, op->name);
      emit_word (JRISC_NOP_INSN);
      prev_insn.frag = NULL;
    }
  else if (warn_hazards)
    as_warn (what, prev_insn.name);
}

/* Directives.  */

static void
s_core (int core)
{
  if (jrisc_core_explicit && jrisc_core != (unsigned int) core)
    as_bad (_("cannot mix TOM (GPU) and JERRY (DSP) code in one object"));
  else
    {
      jrisc_core = core;
      jrisc_core_explicit = true;
      bfd_set_arch_mach (stdoutput, TARGET_ARCH,
			 core == JRISC_DSP ? bfd_mach_jrisc_dsp
			 : bfd_mach_jrisc_gpu);
    }
  demand_empty_rest_of_line ();
}

static int parse_reg (char **sp);

/* .equr NAME, Rn -- give a register another name (MADMAC EQUR).  */

static void
s_equr (int ignore ATTRIBUTE_UNUSED)
{
  char *name, *s;
  char c;
  int reg;

  c = get_symbol_name (&name);
  name = xstrdup (name);
  restore_line_pointer (c);
  SKIP_WHITESPACE ();
  if (*input_line_pointer != ',')
    {
      as_bad (_("expected comma after register alias name"));
      free (name);
      ignore_rest_of_line ();
      return;
    }
  input_line_pointer++;
  SKIP_WHITESPACE ();
  s = input_line_pointer;
  reg = parse_reg (&s);
  if (reg < 0)
    {
      as_bad (_("expected register r0..r31"));
      free (name);
      ignore_rest_of_line ();
      return;
    }
  input_line_pointer = s;
  for (s = name; *s; s++)
    *s = TOLOWER (*s);
  str_hash_insert (equr_hash, name, (void *) (intptr_t) (reg + 1), 1);
  demand_empty_rest_of_line ();
}

const pseudo_typeS md_pseudo_table[] =
{
  { "gpu",	s_core,	JRISC_GPU },
  { "tom",	s_core,	JRISC_GPU },
  { "dsp",	s_core,	JRISC_DSP },
  { "jerry",	s_core,	JRISC_DSP },
  { "equr",	s_equr,	0 },
  { "regequ",	s_equr,	0 },
  { NULL,	NULL,	0 }
};

/* Operand parsing.  */

enum operand_kind
{
  OPK_REG,		/* rN			*/
  OPK_PC,		/* pc			*/
  OPK_IMM,		/* #expr		*/
  OPK_IND,		/* (rN)			*/
  OPK_IDX_IMM,		/* (r14+expr)		*/
  OPK_IDX_REG,		/* (r14+rN)		*/
  OPK_CC,		/* condition name	*/
  OPK_EXPR		/* bare expression	*/
};

struct operand
{
  enum operand_kind kind;
  int reg;
  int base;
  expressionS exp;
};

#define MAX_OPERANDS 3

static char *
skip_space (char *s)
{
  while (is_whitespace (*s))
    s++;
  return s;
}

static bool
ident_char (char c)
{
  return ISALNUM (c) || c == '_' || c == '.' || c == '$';
}

/* Parse a register name (rN or an .equr alias) at *SP.  Returns the
   register number, or -1 leaving *SP alone.  */

static int
parse_reg (char **sp)
{
  char *s = skip_space (*sp);
  char *start = s;
  char buf[64];
  size_t len;
  void *alias;

  if (!ISALPHA (*s) && *s != '_')
    return -1;
  while (ident_char (*s))
    s++;
  len = s - start;
  if (len >= sizeof (buf))
    return -1;
  for (size_t i = 0; i < len; i++)
    buf[i] = TOLOWER (start[i]);
  buf[len] = 0;

  if (buf[0] == 'r' && len >= 2 && len <= 3 && ISDIGIT (buf[1])
      && (len == 2 || ISDIGIT (buf[2]))
      && !(len == 3 && buf[1] == '0'))
    {
      int n = atoi (buf + 1);

      if (n <= 31)
	{
	  *sp = s;
	  return n;
	}
      return -1;
    }

  alias = str_hash_find (equr_hash, buf);
  if (alias != NULL)
    {
      *sp = s;
      return (int) (intptr_t) alias - 1;
    }

  return -1;
}

static int
lookup_cond (const char *name, size_t len)
{
  unsigned int i;

  for (i = 0; i < jrisc_num_conds; i++)
    if (strlen (jrisc_conds[i].name) == len
	&& strncasecmp (jrisc_conds[i].name, name, len) == 0)
      return jrisc_conds[i].value;
  return -1;
}

static char *
parse_exp (char *s, expressionS *exp)
{
  char *save = input_line_pointer;

  input_line_pointer = s;
  expression (exp);
  if (exp->X_op == O_absent)
    as_bad (_("missing operand"));
  s = input_line_pointer;
  input_line_pointer = save;
  return s;
}

/* Parse one operand at *SP.  CC_OK allows a condition name, which must
   then be followed by a comma.  */

static bool
parse_operand (char **sp, struct operand *op, bool cc_ok)
{
  char *s = skip_space (*sp);
  int reg;

  memset (op, 0, sizeof (*op));

  if (*s == '#')
    {
      op->kind = OPK_IMM;
      *sp = parse_exp (s + 1, &op->exp);
      return true;
    }

  if (*s == '(')
    {
      char *p = s + 1;

      reg = parse_reg (&p);
      if (reg >= 0)
	{
	  p = skip_space (p);
	  if (*p == ')')
	    {
	      op->kind = OPK_IND;
	      op->reg = reg;
	      *sp = p + 1;
	      return true;
	    }
	  if (*p == '+')
	    {
	      int index;

	      op->base = reg;
	      p++;
	      index = parse_reg (&p);
	      if (index >= 0)
		{
		  op->kind = OPK_IDX_REG;
		  op->reg = index;
		}
	      else
		{
		  op->kind = OPK_IDX_IMM;
		  p = parse_exp (p, &op->exp);
		}
	      p = skip_space (p);
	      if (*p != ')')
		{
		  as_bad (_("missing `)'"));
		  return false;
		}
	      *sp = p + 1;
	      return true;
	    }
	}
      /* Otherwise a parenthesised expression.  */
    }

  {
    char *p = s;
    char *start;

    reg = parse_reg (&p);
    if (reg >= 0)
      {
	op->kind = OPK_REG;
	op->reg = reg;
	*sp = p;
	return true;
      }

    start = p = s;
    while (ident_char (*p))
      p++;
    if (p - start == 2 && strncasecmp (start, "pc", 2) == 0)
      {
	op->kind = OPK_PC;
	*sp = p;
	return true;
      }
    if (cc_ok && p != start && *skip_space (p) == ',')
      {
	int cc = lookup_cond (start, p - start);

	if (cc >= 0)
	  {
	    op->kind = OPK_CC;
	    op->exp.X_op = O_constant;
	    op->exp.X_add_number = cc;
	    *sp = p;
	    return true;
	  }
      }
  }

  op->kind = OPK_EXPR;
  *sp = parse_exp (s, &op->exp);
  return true;
}

/* Immediate encoding.  */

static bool
encode_imm (offsetT val, enum jrisc_imm kind, unsigned int *field,
	    const char *file, unsigned int line)
{
  offsetT lo, hi;

  switch (kind)
    {
    case JRISC_IMM_U5:
      lo = 0, hi = 31;
      break;
    case JRISC_IMM_S5:
      lo = -16, hi = 15;
      break;
    default:
      lo = 1, hi = 32;
      break;
    }

  if (val < lo || val > hi)
    {
      if (file != NULL)
	as_bad_where (file, line,
		      _("immediate %" PRId64 " out of range (%d to %d)"),
		      (int64_t) val, (int) lo, (int) hi);
      else
	as_bad (_("immediate %" PRId64 " out of range (%d to %d)"),
		(int64_t) val, (int) lo, (int) hi);
      return false;
    }

  if (kind == JRISC_IMM_SUB32)
    val = 32 - val;
  *field = val & 0x1f;
  return true;
}

static bool
is_constant (const expressionS *exp)
{
  return exp->X_op == O_constant;
}

/* Emit the instruction word INSN with a 5-bit immediate EXP in reg1.  */

static void
emit_imm_insn (unsigned int insn, expressionS *exp, enum jrisc_imm kind)
{
  unsigned int field = 0;

  if (is_constant (exp))
    {
      encode_imm (exp->X_add_number, kind, &field, NULL, 0);
      emit_word (insn | (field << 5));
    }
  else
    {
      char *p = frag_more (2);
      fixS *fix;

      md_number_to_chars (p, insn, 2);
      fix = fix_new_exp (frag_now, p - frag_now->fr_literal, 2, exp, false,
			 kind == JRISC_IMM_U5 ? BFD_RELOC_JRISC_IMM5
			 : JRISC_FIX_IMM (kind));
      fix->fx_no_overflow = 1;
    }
}

static void
emit_jr (unsigned int cc, expressionS *exp)
{
  unsigned int insn = JRISC_INSN (JRISC_OP_JR, 0, cc);

  if (jrisc_relax && exp->X_op != O_constant)
    {
      symbolS *sym;
      offsetT off;
      char *p;

      if (exp->X_op == O_symbol)
	{
	  sym = exp->X_add_symbol;
	  off = exp->X_add_number;
	}
      else
	{
	  sym = make_expr_symbol (exp);
	  off = 0;
	}
      frag_grow (8);
      p = frag_var (rs_machine_dependent, 8, 2, 0, sym, off, NULL);
      md_number_to_chars (p, insn, 2);
    }
  else
    {
      char *p = frag_more (2);
      fixS *fix;

      md_number_to_chars (p, insn, 2);
      fix = fix_new_exp (frag_now, p - frag_now->fr_literal, 2, exp, true,
			 BFD_RELOC_JRISC_JR);
      fix->fx_no_overflow = 1;
    }
}

/* Does the operand list match the table entry?  */

static bool
match_operands (const struct jrisc_opcode *op, struct operand *ops, int n)
{
  switch (op->format)
    {
    case JRISC_FMT_NONE:
      return n == 0;
    case JRISC_FMT_RD:
      return n == 1 && ops[0].kind == OPK_REG;
    case JRISC_FMT_RS_RD:
      return n == 2 && ops[0].kind == OPK_REG && ops[1].kind == OPK_REG;
    case JRISC_FMT_IMM_RD:
    case JRISC_FMT_MOVEI:
      return (n == 2
	      && (ops[0].kind == OPK_IMM || ops[0].kind == OPK_EXPR)
	      && ops[1].kind == OPK_REG);
    case JRISC_FMT_PC_RD:
      return n == 2 && ops[0].kind == OPK_PC && ops[1].kind == OPK_REG;
    case JRISC_FMT_LOAD:
      return n == 2 && ops[0].kind == OPK_IND && ops[1].kind == OPK_REG;
    case JRISC_FMT_LOAD_IDX_IMM:
      return (n == 2 && ops[0].kind == OPK_IDX_IMM
	      && ops[0].base == op->reg1 && ops[1].kind == OPK_REG);
    case JRISC_FMT_LOAD_IDX_REG:
      return (n == 2 && ops[0].kind == OPK_IDX_REG
	      && ops[0].base == op->reg1 && ops[1].kind == OPK_REG);
    case JRISC_FMT_STORE:
      return n == 2 && ops[0].kind == OPK_REG && ops[1].kind == OPK_IND;
    case JRISC_FMT_STORE_IDX_IMM:
      return (n == 2 && ops[0].kind == OPK_REG
	      && ops[1].kind == OPK_IDX_IMM && ops[1].base == op->reg1);
    case JRISC_FMT_STORE_IDX_REG:
      return (n == 2 && ops[0].kind == OPK_REG
	      && ops[1].kind == OPK_IDX_REG && ops[1].base == op->reg1);
    case JRISC_FMT_JUMP:
      return ((n == 1 && ops[0].kind == OPK_IND)
	      || (n == 2 && ops[1].kind == OPK_IND
		  && (ops[0].kind == OPK_CC || ops[0].kind == OPK_IMM
		      || ops[0].kind == OPK_EXPR)));
    case JRISC_FMT_JR:
      return ((n == 1 && ops[0].kind == OPK_EXPR)
	      || (n == 2 && ops[1].kind == OPK_EXPR
		  && (ops[0].kind == OPK_CC || ops[0].kind == OPK_IMM
		      || ops[0].kind == OPK_EXPR)));
    default:
      return false;
    }
}

/* Evaluate a condition operand.  */

static unsigned int
get_cond (struct operand *op)
{
  if (op->exp.X_op != O_constant)
    {
      as_bad (_("condition must be a name or a constant"));
      return 0;
    }
  if (op->exp.X_add_number < 0 || op->exp.X_add_number > 31)
    {
      as_bad (_("condition %" PRId64 " out of range (0 to 31)"),
	      (int64_t) op->exp.X_add_number);
      return 0;
    }
  return op->exp.X_add_number;
}

/* Pipeline hazards from Atari's TOM and JERRY bug lists that the
   pipeline does not wait out:

   - TOM bug 2: an indexed store (opcodes 49, 50, 60 and 61) does not
     wait for its data register, and stores the old value of a register
     that a divide is still to write, unless its offset field names the
     register (the offset in words, or the index register), which the
     netlist compares as a register number.  Loads are interlocked.
   - TOM bug 13: an instruction that writes a register without reading
     it does not wait for a load from main RAM, or a divide, still to
     write the same register; the late write wins.  Loads based on r14
     or r15 are taken to be from local RAM, which finish in time.
   - TOM bug 25: consecutive divides fail.  A DIV must not be issued
     while the previous one's quotient is unread.

   A divide is taken to be over after JRISC_DIV_HAZARD_INSNS
   instructions, a load when its register is read or written.  Reading
   the register (MOVE Rn,Rn, say) waits for it.  This follows straight
   line code only: a label does not end it, since it can be fallen into,
   but data, alignment, a section change or the delay slot of an
   unconditional jump does.  GCC avoids the same sequences across
   branches and calls too (gcc/config/jrisc/jrisc.cc, jrisc_hazards).  */

#define JRISC_DIV_HAZARD_INSNS 18

static struct
{
  fragS *frag;			/* Where the previous instruction ended.  */
  addressT end;
  segT seg;
  unsigned int load;		/* Registers a load may still write.  */
  int div_reg;			/* The register the divider may still
				   write, or -1.  */
  int div_age;			/* Instructions since that DIV.  */
  bool jumped;			/* The previous instruction was an
				   unconditional jump.  */
} pipe_state = { NULL, 0, NULL, 0, -1, 0, false };

static void ATTRIBUTE_PRINTF_1
pipeline_hazard (const char *fmt, ...)
{
  va_list args;
  char buf[256];

  if (pipeline_hazards == PIPELINE_IGNORE)
    return;
  va_start (args, fmt);
  vsnprintf (buf, sizeof buf, fmt, args);
  va_end (args);
  if (pipeline_hazards == PIPELINE_ERROR)
    as_bad ("%s", buf);
  else
    as_warn ("%s", buf);
}

/* Is the condition operand OP the constant `t'?  */

static bool
always_cond_p (const struct operand *op)
{
  return op->exp.X_op == O_constant && op->exp.X_add_number == 0;
}

/* Check OP, with operands OPS[0..N-1], against what the instructions
   before it leave pending, and note what it leaves.  */

static void
check_pipeline (const struct jrisc_opcode *op, struct operand *ops, int n)
{
  unsigned int reads = 0, writes = 0;
  int data = -1, field = -1;
  bool load = false;
  bool div = false;
  bool jump = false;

  if (pipe_state.frag != frag_now
      || pipe_state.end != frag_now_fix ()
      || pipe_state.seg != now_seg)
    {
      pipe_state.load = 0;
      pipe_state.div_reg = -1;
    }

#define R(r) (1u << (r))
  switch (op->format)
    {
    case JRISC_FMT_NONE:
      break;

    case JRISC_FMT_RD:
      writes = R (ops[0].reg);
      if (op->opcode != 19)		/* RESMAC writes it only.  */
	reads = R (ops[0].reg);
      break;

    case JRISC_FMT_RS_RD:
      {
	int rs = ops[0].reg, rd = ops[1].reg;
	switch (op->opcode)
	  {
	  case 34:			/* MOVE */
	  case 55:			/* MTOI */
	  case 56:			/* NORMI */
	    reads = R (rs);
	    writes = R (rd);
	    break;
	  case 36:			/* MOVETA: RD is in the other bank.  */
	    reads = R (rs);
	    break;
	  case 37:			/* MOVEFA: RS is in the other bank.  */
	    writes = R (rd);
	    break;
	  case 18:			/* IMULTN */
	  case 20:			/* IMACN */
	  case 30:			/* CMP */
	  case 54:			/* MMULT: not tracked.  */
	    reads = R (rs) | R (rd);
	    break;
	  default:
	    reads = R (rs) | R (rd);
	    writes = R (rd);
	    div = op->opcode == 21;
	    break;
	  }
      }
      break;

    case JRISC_FMT_IMM_RD:
      if (op->opcode == 35)		/* MOVEQ */
	writes = R (ops[1].reg);
      else if (op->opcode == 13 || op->opcode == 31)	/* BTST, CMPQ */
	reads = R (ops[1].reg);
      else
	reads = writes = R (ops[1].reg);
      break;

    case JRISC_FMT_MOVEI:
      writes = R (ops[1].reg);
      break;

    case JRISC_FMT_PC_RD:
      writes = R (ops[1].reg);
      break;

    case JRISC_FMT_LOAD:
      reads = R (ops[0].reg);
      writes = R (ops[1].reg);
      load = ops[0].reg != 14 && ops[0].reg != 15;
      break;

    case JRISC_FMT_LOAD_IDX_IMM:
      reads = R (op->reg1);
      writes = R (ops[1].reg);
      break;

    case JRISC_FMT_LOAD_IDX_REG:
      reads = R (op->reg1) | R (ops[0].reg);
      writes = R (ops[1].reg);
      break;

    case JRISC_FMT_STORE:
      reads = R (ops[0].reg) | R (ops[1].reg);
      break;

    case JRISC_FMT_STORE_IDX_IMM:
      reads = R (ops[0].reg) | R (op->reg1);
      data = ops[0].reg;
      if (is_constant (&ops[1].exp))
	field = ops[1].exp.X_add_number & 31;
      break;

    case JRISC_FMT_STORE_IDX_REG:
      reads = R (ops[0].reg) | R (op->reg1) | R (ops[1].reg);
      data = ops[0].reg;
      field = ops[1].reg;
      break;

    case JRISC_FMT_JUMP:
      reads = R (n == 1 ? ops[0].reg : ops[1].reg);
      jump = n == 1 || always_cond_p (&ops[0]);
      break;

    case JRISC_FMT_JR:
      jump = n == 1 || always_cond_p (&ops[0]);
      break;
    }

  int dreg = pipe_state.div_reg;
  unsigned int late = writes & ~reads;

  if (data >= 0 && data == dreg && field != data)
    pipeline_hazard (_("indexed store of r%d, which a divide is still to "
		       "write, stores its old value (TOM bug 2); wait for "
		       "it first with `move r%d,r%d'"), data, data, data);
  for (int r = 0; r < 32; r++)
    if (late & R (r) & pipe_state.load)
      pipeline_hazard (_("`%s' writes r%d while a load from main RAM into "
			 "it is pending, and the load's write wins (TOM "
			 "bug 13); wait for it first with `move r%d,r%d'"),
		       op->name, r, r, r);
    else if ((late & R (r)) && r == dreg)
      pipeline_hazard (_("`%s' writes r%d while a divide into it is in "
			 "progress, and the divide's write wins; wait for "
			 "it first with `move r%d,r%d'"), op->name, r, r, r);
  if (div && dreg >= 0 && !(reads & R (dreg)))
    pipeline_hazard (_("divide while the previous one's quotient (r%d) is "
		       "unread (TOM bug 25: consecutive divides fail); wait "
		       "for it first with `move r%d,r%d'"), dreg, dreg, dreg);

  pipe_state.load &= ~(reads | writes);
  if (dreg >= 0 && ((reads | writes) & R (dreg)))
    pipe_state.div_reg = -1;
  if (++pipe_state.div_age >= JRISC_DIV_HAZARD_INSNS)
    pipe_state.div_reg = -1;
  if (load)
    pipe_state.load |= writes;
  if (div)
    {
      pipe_state.div_reg = ops[1].reg;
      pipe_state.div_age = 0;
    }
#undef R

  /* Past the delay slot of an unconditional jump, the code is reached
     from elsewhere.  */
  if (pipe_state.jumped)
    {
      pipe_state.load = 0;
      pipe_state.div_reg = -1;
    }
  pipe_state.jumped = jump;
}

/* Note where the instruction just emitted ended.  */

static void
note_pipeline_end (void)
{
  pipe_state.frag = frag_now;
  pipe_state.end = frag_now_fix ();
  pipe_state.seg = now_seg;
}

static void
emit_insn (const struct jrisc_opcode *op, struct operand *ops, int n)
{
  unsigned int insn = JRISC_INSN (op->opcode, 0, 0);

  check_pipeline (op, ops, n);
  check_hazards (op);
  dwarf2_emit_insn (0);

  switch (op->format)
    {
    case JRISC_FMT_NONE:
      emit_word (insn);
      break;

    case JRISC_FMT_RD:
      emit_word (JRISC_INSN (op->opcode, op->reg1, ops[0].reg));
      break;

    case JRISC_FMT_RS_RD:
      emit_word (JRISC_INSN (op->opcode, ops[0].reg, ops[1].reg));
      break;

    case JRISC_FMT_PC_RD:
    case JRISC_FMT_LOAD:
    case JRISC_FMT_LOAD_IDX_REG:
      emit_word (JRISC_INSN (op->opcode, ops[0].reg, ops[1].reg));
      break;

    case JRISC_FMT_STORE:
    case JRISC_FMT_STORE_IDX_REG:
      emit_word (JRISC_INSN (op->opcode, ops[1].reg, ops[0].reg));
      break;

    case JRISC_FMT_IMM_RD:
      emit_imm_insn (JRISC_INSN (op->opcode, 0, ops[1].reg), &ops[0].exp,
		     op->imm);
      break;

    case JRISC_FMT_LOAD_IDX_IMM:
      emit_imm_insn (JRISC_INSN (op->opcode, 0, ops[1].reg), &ops[0].exp,
		     op->imm);
      break;

    case JRISC_FMT_STORE_IDX_IMM:
      emit_imm_insn (JRISC_INSN (op->opcode, 0, ops[0].reg), &ops[1].exp,
		     op->imm);
      break;

    case JRISC_FMT_MOVEI:
      {
	char *p;

	emit_word (JRISC_INSN (op->opcode, 0, ops[1].reg));
	p = frag_more (4);
	if (is_constant (&ops[0].exp))
	  {
	    valueT v = ops[0].exp.X_add_number;

	    md_number_to_chars (p, v & 0xffff, 2);
	    md_number_to_chars (p + 2, (v >> 16) & 0xffff, 2);
	  }
	else
	  {
	    md_number_to_chars (p, 0, 4);
	    fix_new_exp (frag_now, p - frag_now->fr_literal, 4, &ops[0].exp,
			 false, BFD_RELOC_JRISC_MOVEI32);
	  }
      }
      break;

    case JRISC_FMT_JUMP:
      if (n == 1)
	emit_word (JRISC_INSN (op->opcode, ops[0].reg, 0));
      else
	emit_word (JRISC_INSN (op->opcode, ops[1].reg, get_cond (&ops[0])));
      break;

    case JRISC_FMT_JR:
      if (n == 1)
	emit_jr (0, &ops[0].exp);
      else
	emit_jr (get_cond (&ops[0]), &ops[1].exp);
      break;

    default:
      abort ();
    }

  note_insn (op);
  note_pipeline_end ();
}

void
md_assemble (char *str)
{
  const struct jrisc_opcode *first, *op, *wrong_core = NULL;
  struct operand ops[MAX_OPERANDS];
  char mnem[16];
  char *s = skip_space (str);
  size_t len = 0;
  int n = 0;
  unsigned int i;

  while (ISALNUM (*s) && len < sizeof (mnem) - 1)
    mnem[len++] = TOLOWER (*s++);
  mnem[len] = 0;
  if (len == 0 || ISALNUM (*s))
    {
      as_bad (_("bad instruction `%s'"), str);
      return;
    }

  first = str_hash_find (opcode_hash, mnem);
  if (first == NULL)
    {
      as_bad (_("unknown instruction `%s'"), mnem);
      return;
    }

  s = skip_space (s);
  if (!is_end_of_stmt (*s))
    for (;;)
      {
	bool cc_ok = (n == 0 && (first->format == JRISC_FMT_JUMP
				 || first->format == JRISC_FMT_JR));

	if (n == MAX_OPERANDS)
	  {
	    as_bad (_("too many operands"));
	    return;
	  }
	if (!parse_operand (&s, &ops[n], cc_ok))
	  return;
	n++;
	s = skip_space (s);
	if (*s != ',')
	  break;
	s++;
      }

  if (!is_end_of_stmt (*s))
    {
      as_bad (_("junk at end of line: `%s'"), s);
      return;
    }

  /* (r14+0) is a plain indirection, as in MADMAC.  */
  for (int k = 0; k < n; k++)
    if (ops[k].kind == OPK_IDX_IMM && is_constant (&ops[k].exp)
	&& ops[k].exp.X_add_number == 0)
      {
	as_warn (_("zero offset ignored; using (r%d)"), ops[k].base);
	ops[k].kind = OPK_IND;
	ops[k].reg = ops[k].base;
      }

  for (int k = 0; k < n; k++)
    if ((ops[k].kind == OPK_IDX_IMM || ops[k].kind == OPK_IDX_REG)
	&& ops[k].base != 14 && ops[k].base != 15)
      {
	as_bad (_("only r14 and r15 can be indexed"));
	return;
      }

  for (i = first - jrisc_opcodes;
       i < jrisc_num_opcodes && strcmp (jrisc_opcodes[i].name, mnem) == 0;
       i++)
    {
      op = &jrisc_opcodes[i];
      if (!match_operands (op, ops, n))
	continue;
      if ((op->mach & jrisc_core) == 0)
	{
	  wrong_core = op;
	  continue;
	}
      emit_insn (op, ops, n);
      return;
    }

  if (wrong_core != NULL)
    as_bad (_("`%s' is not available on %s"), mnem,
	    jrisc_core == JRISC_DSP ? "JERRY (DSP)" : "TOM (GPU)");
  else
    as_bad (_("invalid operands for `%s'"), mnem);
}

/* Relaxation.  */

int
md_estimate_size_before_relax (fragS *fragp, segT seg)
{
  symbolS *sym = fragp->fr_symbol;

  if (fragp->fr_subtype == 0
      && (sym == NULL
	  || !S_IS_DEFINED (sym)
	  || S_GET_SEGMENT (sym) != seg
	  || S_IS_WEAK (sym)))
    fragp->fr_subtype = 1;

  return md_relax_table[fragp->fr_subtype].rlx_length;
}

void
md_convert_frag (bfd *abfd ATTRIBUTE_UNUSED, segT seg ATTRIBUTE_UNUSED,
		 fragS *fragp)
{
  char *buf = fragp->fr_literal + fragp->fr_fix;
  unsigned int cc = ((buf[0] & 0xff) << 8 | (buf[1] & 0xff)) & 0x1f;
  fixS *fix;

  if (fragp->fr_subtype == 0)
    {
      fix = fix_new (fragp, fragp->fr_fix, 2, fragp->fr_symbol,
		     fragp->fr_offset, true, BFD_RELOC_JRISC_JR);
      fix->fx_no_overflow = 1;
      fragp->fr_fix += 2;
    }
  else
    {
      md_number_to_chars (buf, JRISC_INSN (JRISC_OP_MOVEI, 0,
					   JRISC_ASM_TEMP_REGNUM), 2);
      md_number_to_chars (buf + 2, 0, 4);
      md_number_to_chars (buf + 6, JRISC_INSN (JRISC_OP_JUMP,
					       JRISC_ASM_TEMP_REGNUM, cc), 2);
      fix_new (fragp, fragp->fr_fix, 2, fragp->fr_symbol, fragp->fr_offset,
	       false, BFD_RELOC_JRISC_RELAX);
      fix_new (fragp, fragp->fr_fix + 2, 4, fragp->fr_symbol,
	       fragp->fr_offset, false, BFD_RELOC_JRISC_MOVEI32);
      fragp->fr_fix += 8;
    }
  fragp->fr_var = 0;
}

void
jrisc_handle_align (fragS *fragp)
{
  if (fragp->fr_type == rs_align_code)
    {
      int bytes = (fragp->fr_next->fr_address - fragp->fr_address
		   - fragp->fr_fix);
      char *p = fragp->fr_literal + fragp->fr_fix;

      if (bytes & 1)
	{
	  *p++ = 0;
	  fragp->fr_fix++;
	}
      md_number_to_chars (p, JRISC_NOP_INSN, 2);
      fragp->fr_var = 2;
    }

  /* Record the alignment for the linker, unless nothing follows it in
     the section (as for the padding gas adds at the end of a section):
     such padding can absorb deleted bytes without harm.  */
  if (linkrelax
      && (fragp->fr_type == rs_align || fragp->fr_type == rs_align_code)
      && fragp->fr_offset > 1
      && now_seg != bss_section)
    {
      fragS *last = fragp;

      while (last->fr_next != NULL)
	last = last->fr_next;
      if (fragp->fr_next->fr_address < last->fr_address + last->fr_fix)
	fix_new (fragp, fragp->fr_fix, 0, &abs_symbol, fragp->fr_offset,
		 false, BFD_RELOC_JRISC_ALIGN);
    }
}

/* Fixups.  */

long
jrisc_pcrel_from_section (fixS *fixp, segT sec)
{
  if (fixp->fx_addsy != NULL
      && (!S_IS_DEFINED (fixp->fx_addsy)
	  || S_GET_SEGMENT (fixp->fx_addsy) != sec))
    return 0;

  return (fixp->fx_frag->fr_address + fixp->fx_where
	  + (fixp->fx_r_type == BFD_RELOC_JRISC_JR ? 2 : 0));
}

static void
insert_reg1 (char *buf, unsigned int field)
{
  unsigned int insn = ((buf[0] & 0xff) << 8) | (buf[1] & 0xff);

  insn = (insn & ~0x03e0) | ((field & 0x1f) << 5);
  md_number_to_chars (buf, insn, 2);
}

void
md_apply_fix (fixS *fixp, valueT *valp, segT seg ATTRIBUTE_UNUSED)
{
  char *buf = fixp->fx_where + fixp->fx_frag->fr_literal;
  offsetT val = *valp;
  bool resolved;

  if (linkrelax && fixp->fx_subsy != NULL)
    {
      /* sym1 - sym2 in a relaxable section: emit a DIFF reloc holding
	 the current difference so that the linker can adjust it.  */
      switch (fixp->fx_r_type)
	{
	case BFD_RELOC_8:
	  fixp->fx_r_type = BFD_RELOC_JRISC_DIFF8;
	  break;
	case BFD_RELOC_16:
	  fixp->fx_r_type = BFD_RELOC_JRISC_DIFF16;
	  break;
	case BFD_RELOC_32:
	  fixp->fx_r_type = BFD_RELOC_JRISC_DIFF32;
	  break;
	default:
	  as_bad_subtract (fixp);
	  break;
	}

      val = (S_GET_VALUE (fixp->fx_addsy) + fixp->fx_offset
	     - S_GET_VALUE (fixp->fx_subsy));
      *valp = val;
      fixp->fx_subsy = NULL;
    }

  if (fixp->fx_subsy != NULL)
    as_bad_subtract (fixp);

  if (fixp->fx_r_type == BFD_RELOC_32 && fixp->fx_pcrel)
    fixp->fx_r_type = BFD_RELOC_32_PCREL;

  resolved = fixp->fx_addsy == NULL && !fixp->fx_pcrel;

  switch (fixp->fx_r_type)
    {
    case BFD_RELOC_8:
    case BFD_RELOC_16:
    case BFD_RELOC_32:
    case BFD_RELOC_32_PCREL:
      md_number_to_chars (buf, resolved ? val : 0, fixp->fx_size);
      break;

    case BFD_RELOC_JRISC_DIFF8:
    case BFD_RELOC_JRISC_DIFF16:
    case BFD_RELOC_JRISC_DIFF32:
      md_number_to_chars (buf, val, fixp->fx_size);
      break;

    case BFD_RELOC_JRISC_MOVEI32:
      if (resolved)
	{
	  md_number_to_chars (buf, val & 0xffff, 2);
	  md_number_to_chars (buf + 2, (val >> 16) & 0xffff, 2);
	}
      break;

    case BFD_RELOC_JRISC_JR:
      if (resolved)
	{
	  /* VAL is the byte displacement from PC+2.  */
	  if (val & 1)
	    as_bad_where (fixp->fx_file, fixp->fx_line,
			  _("jr target is not 16-bit aligned"));
	  else if (val < -32 || val > 30)
	    as_bad_where (fixp->fx_file, fixp->fx_line,
			  _("jr target out of range (%" PRId64 " words; "
			    "must be -16 to 15)"), (int64_t) val / 2);
	  else
	    insert_reg1 (buf, val >> 1);
	}
      break;

    case BFD_RELOC_JRISC_IMM5:
      if (resolved)
	{
	  if (val < 0 || val > 31)
	    as_bad_where (fixp->fx_file, fixp->fx_line,
			  _("immediate %" PRId64 " out of range (0 to 31)"),
			  (int64_t) val);
	  else
	    insert_reg1 (buf, val);
	}
      break;

    case BFD_RELOC_JRISC_RELAX:
    case BFD_RELOC_JRISC_ALIGN:
      break;

    default:
      if (JRISC_FIX_IS_IMM (fixp->fx_r_type))
	{
	  if (resolved)
	    {
	      unsigned int field;

	      if (encode_imm (val, JRISC_FIX_KIND (fixp->fx_r_type), &field,
			      fixp->fx_file, fixp->fx_line))
		insert_reg1 (buf, field);
	    }
	  else
	    as_bad_where (fixp->fx_file, fixp->fx_line,
			  _("immediate must be an assembly-time constant"));
	  /* Never emit a relocation for these.  */
	  fixp->fx_done = 1;
	  return;
	}
      abort ();
    }

  if (resolved)
    fixp->fx_done = 1;
}

arelent *
tc_gen_reloc (asection *section ATTRIBUTE_UNUSED, fixS *fixp)
{
  arelent *rel;
  bfd_reloc_code_real_type code = fixp->fx_r_type;

  if (JRISC_FIX_IS_IMM (code))
    return NULL;

  if (fixp->fx_pcrel && code != BFD_RELOC_JRISC_JR
      && code != BFD_RELOC_32_PCREL)
    {
      as_bad_where (fixp->fx_file, fixp->fx_line,
		    _("unsupported PC-relative relocation"));
      return NULL;
    }

  rel = notes_alloc (sizeof (arelent));
  rel->sym_ptr_ptr = notes_alloc (sizeof (asymbol *));
  *rel->sym_ptr_ptr = symbol_get_bfdsym (fixp->fx_addsy);
  rel->address = fixp->fx_frag->fr_address + fixp->fx_where;
  rel->addend = fixp->fx_offset;
  rel->howto = bfd_reloc_type_lookup (stdoutput, code);
  if (rel->howto == NULL)
    {
      as_bad_where (fixp->fx_file, fixp->fx_line,
		    _("cannot represent relocation type %s"),
		    bfd_get_reloc_code_name (code));
      return NULL;
    }

  return rel;
}

/* Linker relaxation hooks (see tc-jrisc.h).  */

static bool
relaxable_section (asection *sec)
{
  return ((sec->flags & SEC_DEBUGGING) == 0
	  && (sec->flags & SEC_CODE) != 0
	  && (sec->flags & SEC_ALLOC) != 0);
}

int
jrisc_force_relocation (fixS *fix)
{
  if (fix->fx_r_type == BFD_RELOC_JRISC_RELAX
      || fix->fx_r_type == BFD_RELOC_JRISC_ALIGN)
    return 1;

  if (linkrelax && fix->fx_addsy != NULL
      && relaxable_section (S_GET_SEGMENT (fix->fx_addsy))
      && !JRISC_FIX_IS_IMM (fix->fx_r_type))
    return 1;

  return generic_force_reloc (fix);
}

int
jrisc_validate_fix_sub (fixS *fix)
{
  segT add_seg;

  if (!linkrelax || fix->fx_addsy == NULL)
    return 0;

  add_seg = S_GET_SEGMENT (fix->fx_addsy);
  if (!SEG_NORMAL (add_seg) || !relaxable_section (add_seg))
    return 0;

  return S_GET_SEGMENT (fix->fx_subsy) == add_seg;
}

bool
jrisc_allow_local_subtract (expressionS *left, expressionS *right,
			    segT section)
{
  if (!linkrelax)
    return true;
  if ((section->flags & SEC_CODE) == 0)
    return true;
  if (left->X_add_symbol == right->X_add_symbol)
    return true;
  /* Relaxation may delete bytes between the two symbols.  */
  return false;
}

/* DWARF CFI.  */

void
jrisc_cfi_frame_initial_instructions (void)
{
  cfi_add_CFA_def_cfa (JRISC_SP_REGNUM, 0);
}

int
jrisc_regname_to_dw2regnum (char *name)
{
  char *s = name;
  int reg;

  if (strcasecmp (name, "pc") == 0)
    return JRISC_DWARF_PC;
  if (strcasecmp (name, "flags") == 0)
    return JRISC_DWARF_FLAGS;
  reg = parse_reg (&s);
  if (reg >= 0 && *s == 0)
    return JRISC_DWARF_R0 + reg;
  return -1;
}

/* Generic hooks.  */

void
md_begin (void)
{
  unsigned int i;

  opcode_hash = str_htab_create ();
  equr_hash = str_htab_create ();

  for (i = 0; i < jrisc_num_opcodes; i++)
    str_hash_insert (opcode_hash, jrisc_opcodes[i].name, &jrisc_opcodes[i],
		     0);

  literal_prefix_dollar_hex = true;
  linkrelax = jrisc_relax;

  bfd_set_arch_mach (stdoutput, TARGET_ARCH,
		     jrisc_core == JRISC_DSP ? bfd_mach_jrisc_dsp
		     : bfd_mach_jrisc_gpu);
}

const char *
md_atof (int type, char *litp, int *sizep)
{
  return ieee_md_atof (type, litp, sizep, true);
}

void
md_number_to_chars (char *ptr, valueT use, int nbytes)
{
  number_to_chars_bigendian (ptr, use, nbytes);
}

const char md_shortopts[] = "";

enum
{
  OPTION_CPU = OPTION_MD_BASE,
  OPTION_GPU,
  OPTION_DSP,
  OPTION_RELAX,
  OPTION_NO_RELAX,
  OPTION_AUTO_NOP,
  OPTION_NO_AUTO_NOP,
  OPTION_WARN_HAZARDS,
  OPTION_NO_WARN_HAZARDS,
  OPTION_PIPELINE_HAZARDS
};

const struct option md_longopts[] =
{
  { "mcpu", required_argument, NULL, OPTION_CPU },
  { "mgpu", no_argument, NULL, OPTION_GPU },
  { "mdsp", no_argument, NULL, OPTION_DSP },
  { "mrelax", no_argument, NULL, OPTION_RELAX },
  { "mno-relax", no_argument, NULL, OPTION_NO_RELAX },
  { "mauto-nop", no_argument, NULL, OPTION_AUTO_NOP },
  { "auto-nop", no_argument, NULL, OPTION_AUTO_NOP },
  { "mno-auto-nop", no_argument, NULL, OPTION_NO_AUTO_NOP },
  { "warn-hazards", no_argument, NULL, OPTION_WARN_HAZARDS },
  { "no-warn-hazards", no_argument, NULL, OPTION_NO_WARN_HAZARDS },
  { "mpipeline-hazards", required_argument, NULL, OPTION_PIPELINE_HAZARDS },
  { NULL, no_argument, NULL, 0 }
};
const size_t md_longopts_size = sizeof (md_longopts);

int
md_parse_option (int c, const char *arg)
{
  switch (c)
    {
    case OPTION_CPU:
      if (strcasecmp (arg, "gpu") == 0 || strcasecmp (arg, "tom") == 0)
	jrisc_core = JRISC_GPU;
      else if (strcasecmp (arg, "dsp") == 0 || strcasecmp (arg, "jerry") == 0)
	jrisc_core = JRISC_DSP;
      else
	{
	  as_bad (_("unknown cpu `%s'; use tom, gpu, jerry or dsp"), arg);
	  return 0;
	}
      jrisc_core_explicit = true;
      break;
    case OPTION_GPU:
      jrisc_core = JRISC_GPU;
      jrisc_core_explicit = true;
      break;
    case OPTION_DSP:
      jrisc_core = JRISC_DSP;
      jrisc_core_explicit = true;
      break;
    case OPTION_RELAX:
      jrisc_relax = true;
      break;
    case OPTION_NO_RELAX:
      jrisc_relax = false;
      break;
    case OPTION_AUTO_NOP:
      auto_nop = true;
      break;
    case OPTION_NO_AUTO_NOP:
      auto_nop = false;
      break;
    case OPTION_WARN_HAZARDS:
      warn_hazards = true;
      break;
    case OPTION_NO_WARN_HAZARDS:
      warn_hazards = false;
      break;
    case OPTION_PIPELINE_HAZARDS:
      if (strcmp (arg, "error") == 0)
	pipeline_hazards = PIPELINE_ERROR;
      else if (strcmp (arg, "warn") == 0)
	pipeline_hazards = PIPELINE_WARN;
      else if (strcmp (arg, "ignore") == 0)
	pipeline_hazards = PIPELINE_IGNORE;
      else
	{
	  as_bad (_("unknown -mpipeline-hazards value `%s'; use error, warn "
		    "or ignore"), arg);
	  return 0;
	}
      break;
    default:
      return 0;
    }
  return 1;
}

void
md_show_usage (FILE *stream)
{
  fprintf (stream, _("\
Atari Jaguar RISC options:\n\
  -mcpu=tom|gpu           assemble for TOM (GPU) [default]\n\
  -mcpu=jerry|dsp         assemble for JERRY (DSP)\n\
  -mgpu, -mdsp            shorthand for the above\n\
  -mrelax                 expand out-of-range jr into movei+jump using r28,\n\
                          and emit relocations for linker relaxation\n\
  -mauto-nop              insert a nop rather than place a jump or movei\n\
                          in a delay slot\n\
  --no-warn-hazards       do not warn about delay slot hazards\n\
  -mpipeline-hazards=error|warn|ignore\n\
                          what to do about a divide or load that a later\n\
                          instruction does not wait for [default: error]\n"));
}
