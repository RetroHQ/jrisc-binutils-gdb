/* Target-dependent code for the Atari Jaguar RISC processors
   (TOM GPU and JERRY DSP).

   Copyright (C) 2026 Free Software Foundation, Inc.

   This file is part of GDB.

   This program is free software; you can redistribute it and/or modify
   it under the terms of the GNU General Public License as published by
   the Free Software Foundation; either version 3 of the License, or
   (at your option) any later version.

   This program is distributed in the hope that it will be useful,
   but WITHOUT ANY WARRANTY; without even the implied warranty of
   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
   GNU General Public License for more details.

   You should have received a copy of the GNU General Public License
   along with this program.  If not, see <http://www.gnu.org/licenses/>.  */

/* Notes:

   - The cores are debugged through a stub running on the 68000, which
     halts a core by setting SINGLE_STEP in G_CTRL/D_CTRL.  There is no
     breakpoint instruction, so GDB does not patch code on hardware:
     breakpoints must be implemented by the stub (Z0/Z1 packets) and
     stepping is done in hardware.  The exception is the simulator,
     which stops at a reserved NOP encoding.

   - Register numbers are those of the target description: r0..r31 are
     the active bank, ar0..ar31 the other one.  Pseudo registers
     rN_b0/rN_b1 name the banks absolutely.

   - Frame unwinding uses DWARF CFI when present and otherwise a
     prologue analyzer for the ABI: r15 is a descending stack pointer,
     r14 the frame pointer and r29 holds the return address.  */

#include "extract-store-integer.h"
#include "arch-utils.h"
#include "dis-asm.h"
#include "dwarf2/frame.h"
#include "frame.h"
#include "frame-base.h"
#include "frame-unwind.h"
#include "gdbcore.h"
#include "gdbtypes.h"
#include "inferior.h"
#include "objfiles.h"
#include "osabi.h"
#include "regcache.h"
#include "symfile.h"
#include "reggroups.h"
#include "symtab.h"
#include "target.h"
#include "target-descriptions.h"
#include "trad-frame.h"
#include "value.h"
#include "cli/cli-cmds.h"
#include "command.h"

#include "opcode/jrisc.h"
#include "jrisc-tdep.h"

#include "features/jrisc-gpu.c"
#include "features/jrisc-dsp.c"

#include <algorithm>

/* Breakpoints.  The pattern below is a NOP with both register fields
   set, an encoding no tool generates.  The simulator stops when it
   executes one; on hardware it would do nothing, so it is only written
   to memory when the target is the simulator.  */

constexpr gdb_byte jrisc_break_insn[] = { 0xe7, 0xff };

typedef BP_MANIPULATION (jrisc_break_insn) jrisc_breakpoint;

/* Implement the "memory_insert_breakpoint" gdbarch method.  */

static int
jrisc_memory_insert_breakpoint (struct gdbarch *gdbarch,
				struct bp_target_info *bp_tgt)
{
  if (strcmp (target_shortname (), "sim") == 0)
    return default_memory_insert_breakpoint (gdbarch, bp_tgt);
  error (_("Jaguar RISC has no breakpoint instruction; the target must "
	   "implement breakpoints itself (Z0/Z1 packets)."));
}

/* Implement the "memory_remove_breakpoint" gdbarch method.  */

static int
jrisc_memory_remove_breakpoint (struct gdbarch *gdbarch,
				struct bp_target_info *bp_tgt)
{
  if (strcmp (target_shortname (), "sim") == 0)
    return default_memory_remove_breakpoint (gdbarch, bp_tgt);
  /* Nothing was ever written.  */
  return 0;
}

/* Bank pseudo registers.  */

static const char *
jrisc_pseudo_register_name (struct gdbarch *gdbarch, int regnum)
{
  static const char *const names[JRISC_NUM_BANK_PSEUDOS] =
  {
    "r0_b0", "r1_b0", "r2_b0", "r3_b0", "r4_b0", "r5_b0", "r6_b0", "r7_b0",
    "r8_b0", "r9_b0", "r10_b0", "r11_b0", "r12_b0", "r13_b0", "r14_b0",
    "r15_b0", "r16_b0", "r17_b0", "r18_b0", "r19_b0", "r20_b0", "r21_b0",
    "r22_b0", "r23_b0", "r24_b0", "r25_b0", "r26_b0", "r27_b0", "r28_b0",
    "r29_b0", "r30_b0", "r31_b0",
    "r0_b1", "r1_b1", "r2_b1", "r3_b1", "r4_b1", "r5_b1", "r6_b1", "r7_b1",
    "r8_b1", "r9_b1", "r10_b1", "r11_b1", "r12_b1", "r13_b1", "r14_b1",
    "r15_b1", "r16_b1", "r17_b1", "r18_b1", "r19_b1", "r20_b1", "r21_b1",
    "r22_b1", "r23_b1", "r24_b1", "r25_b1", "r26_b1", "r27_b1", "r28_b1",
    "r29_b1", "r30_b1", "r31_b1",
  };
  int idx = regnum - gdbarch_num_regs (gdbarch);

  gdb_assert (idx >= 0 && idx < JRISC_NUM_BANK_PSEUDOS);
  return names[idx];
}

static struct type *
jrisc_pseudo_register_type (struct gdbarch *gdbarch, int regnum)
{
  return builtin_type (gdbarch)->builtin_int32;
}

static int
jrisc_pseudo_register_reggroup_p (struct gdbarch *gdbarch, int regnum,
				  const struct reggroup *group)
{
  return group == all_reggroup;
}

/* Which bank is active?  Interrupt service (IMASK) always uses bank 0;
   otherwise REGPAGE selects it.  */

static int
jrisc_active_bank (ULONGEST flags)
{
  if ((flags & JRISC_FLAG_IMASK) != 0)
    return 0;
  return (flags & JRISC_FLAG_REGPAGE) != 0;
}

/* Map pseudo register REGNUM onto the raw register holding it.  */

static int
jrisc_bank_pseudo_to_raw (struct gdbarch *gdbarch,
			  const frame_info_ptr &next_frame, int regnum)
{
  int idx = regnum - gdbarch_num_regs (gdbarch);
  int bank = idx / 32;
  int reg = idx % 32;
  ULONGEST flags
    = frame_unwind_register_unsigned (next_frame, JRISC_FLAGS_REGNUM);

  if (bank == jrisc_active_bank (flags))
    return JRISC_R0_REGNUM + reg;
  return JRISC_AR0_REGNUM + reg;
}

static struct value *
jrisc_pseudo_register_read_value (struct gdbarch *gdbarch,
				  const frame_info_ptr &next_frame,
				  int regnum)
{
  return pseudo_from_raw_part (next_frame, regnum,
			       jrisc_bank_pseudo_to_raw (gdbarch, next_frame,
							 regnum), 0);
}

static void
jrisc_pseudo_register_write (struct gdbarch *gdbarch,
			     const frame_info_ptr &next_frame, int regnum,
			     gdb::array_view<const gdb_byte> buf)
{
  pseudo_to_raw_part (next_frame, buf,
		      jrisc_bank_pseudo_to_raw (gdbarch, next_frame, regnum),
		      0);
}

/* Implement the "dwarf2_reg_to_regnum" gdbarch method.  */

static int
jrisc_dwarf2_reg_to_regnum (struct gdbarch *gdbarch, int reg)
{
  if (reg >= JRISC_DWARF_R0 && reg <= JRISC_DWARF_FLAGS)
    return reg;
  return -1;
}

/* Implement the "frame_align" gdbarch method.  */

static CORE_ADDR
jrisc_frame_align (struct gdbarch *gdbarch, CORE_ADDR sp)
{
  return sp & ~(CORE_ADDR) 3;
}

/* Return values: up to 4 bytes in r0, up to 8 bytes in r0 (high word)
   and r1 (low word); anything larger in memory.  */

static enum return_value_convention
jrisc_return_value (struct gdbarch *gdbarch, struct value *function,
		    struct type *valtype, struct regcache *regcache,
		    gdb_byte *readbuf, const gdb_byte *writebuf)
{
  enum bfd_endian byte_order = gdbarch_byte_order (gdbarch);
  int len = valtype->length ();

  if (len > 8
      || valtype->code () == TYPE_CODE_STRUCT
      || valtype->code () == TYPE_CODE_UNION
      || valtype->code () == TYPE_CODE_ARRAY)
    return RETURN_VALUE_STRUCT_CONVENTION;

  if (readbuf != NULL)
    {
      ULONGEST tmp;

      regcache_cooked_read_unsigned (regcache, JRISC_RETVAL_REGNUM, &tmp);
      if (len <= 4)
	store_unsigned_integer (readbuf, len, byte_order, tmp);
      else
	{
	  store_unsigned_integer (readbuf, len - 4, byte_order, tmp);
	  regcache_cooked_read_unsigned (regcache, JRISC_RETVAL_REGNUM + 1,
					 &tmp);
	  store_unsigned_integer (readbuf + len - 4, 4, byte_order, tmp);
	}
    }

  if (writebuf != NULL)
    {
      if (len <= 4)
	regcache_cooked_write_unsigned
	  (regcache, JRISC_RETVAL_REGNUM,
	   extract_unsigned_integer (writebuf, len, byte_order));
      else
	{
	  regcache_cooked_write_unsigned
	    (regcache, JRISC_RETVAL_REGNUM,
	     extract_unsigned_integer (writebuf, len - 4, byte_order));
	  regcache_cooked_write_unsigned
	    (regcache, JRISC_RETVAL_REGNUM + 1,
	     extract_unsigned_integer (writebuf + len - 4, 4, byte_order));
	}
    }

  return RETURN_VALUE_REGISTER_CONVENTION;
}

/* Prologue analysis.

   The prologue is built from

	subq	#n,r15			; allocate n bytes (1..32)
	movei	#n,rT ; sub rT,r15	; allocate a larger frame
	store	rX,(r15)		; save rX at the current SP
	store	rX,(r15+n)		; save rX at SP + 4n
	move	r15,r14			; establish the frame pointer

   in any order.  */

struct jrisc_prologue
{
  /* Bytes allocated below the CFA so far.  */
  CORE_ADDR sp_offset = 0;

  /* Value of SP_OFFSET when r14 was set from r15, if it was.  */
  bool fp_set = false;
  CORE_ADDR fp_offset = 0;

  /* Offset below the CFA where each register was saved, or 0.  */
  CORE_ADDR saved[32] = {};
};

/* Scan from START up to (not including) LIMIT.  Returns the address of
   the first instruction that is not part of the prologue.  */

static CORE_ADDR
jrisc_analyze_prologue (struct gdbarch *gdbarch, CORE_ADDR start,
			CORE_ADDR limit, struct jrisc_prologue *p)
{
  enum bfd_endian byte_order = gdbarch_byte_order_for_code (gdbarch);
  int movei_reg = -1;
  ULONGEST movei_val = 0;
  CORE_ADDR pc;

  for (pc = start; pc < limit; )
    {
      ULONGEST insn;
      unsigned int op, r1, r2;

      try
	{
	  insn = read_code_unsigned_integer (pc, 2, byte_order);
	}
      catch (const gdb_exception_error &)
	{
	  break;
	}

      op = JRISC_OPCODE (insn);
      r1 = JRISC_REG1 (insn);
      r2 = JRISC_REG2 (insn);

      if (op == 6 /* subq */ && r2 == JRISC_SP_REGNUM)
	p->sp_offset += jrisc_decode_imm (r1, JRISC_IMM_1_32);
      else if (op == JRISC_OP_MOVEI && pc + 6 <= limit)
	{
	  ULONGEST lo = read_code_unsigned_integer (pc + 2, 2, byte_order);
	  ULONGEST hi = read_code_unsigned_integer (pc + 4, 2, byte_order);

	  movei_reg = r2;
	  movei_val = (hi << 16) | lo;
	  pc += 6;
	  continue;
	}
      else if (op == 4 /* sub */ && r2 == JRISC_SP_REGNUM
	       && (int) r1 == movei_reg)
	p->sp_offset += movei_val;
      else if (op == JRISC_OP_STORE && r1 == JRISC_SP_REGNUM
	       && r2 != JRISC_SP_REGNUM && p->sp_offset != 0)
	{
	  if (p->saved[r2] == 0)
	    p->saved[r2] = p->sp_offset;
	}
      else if (op == 50 /* store rX,(r15+n) */ && r2 != JRISC_SP_REGNUM)
	{
	  CORE_ADDR off = 4 * jrisc_decode_imm (r1, JRISC_IMM_IDX);

	  if (off >= p->sp_offset)
	    break;
	  if (p->saved[r2] == 0)
	    p->saved[r2] = p->sp_offset - off;
	}
      else if (op == JRISC_OP_MOVE && r1 == JRISC_SP_REGNUM
	       && r2 == JRISC_FP_REGNUM)
	{
	  p->fp_set = true;
	  p->fp_offset = p->sp_offset;
	}
      else
	break;

      movei_reg = -1;
      pc += 2;
    }

  return pc;
}

/* Implement the "skip_prologue" gdbarch method.  */

static CORE_ADDR
jrisc_skip_prologue (struct gdbarch *gdbarch, CORE_ADDR pc)
{
  CORE_ADDR func_addr, func_end;

  if (find_pc_partial_function (pc, NULL, &func_addr, &func_end))
    {
      CORE_ADDR post = skip_prologue_using_sal (gdbarch, func_addr);
      struct jrisc_prologue p;

      if (post != 0)
	return std::max (pc, post);

      return jrisc_analyze_prologue (gdbarch, func_addr, func_end, &p);
    }

  return pc;
}

/* The prologue unwinder.  */

struct jrisc_frame_cache
{
  CORE_ADDR func;		/* Function start, or 0.  */
  CORE_ADDR cfa;		/* SP on entry to the function.  */
  trad_frame_saved_reg *saved_regs;
};

static struct jrisc_frame_cache *
jrisc_frame_cache (const frame_info_ptr &this_frame, void **this_cache)
{
  struct gdbarch *gdbarch = get_frame_arch (this_frame);
  struct jrisc_frame_cache *cache;
  struct jrisc_prologue p;
  CORE_ADDR pc;
  int i;

  if (*this_cache != NULL)
    return (struct jrisc_frame_cache *) *this_cache;

  cache = frame_obstack_zalloc<struct jrisc_frame_cache> ();
  *this_cache = cache;
  cache->saved_regs = trad_frame_alloc_saved_regs (this_frame);

  pc = get_frame_address_in_block (this_frame);
  cache->func = get_frame_func (this_frame);

  /* A frame in an overlay that is not mapped has its PC at the load
     address, but the function's start may be given at the run
     address, where another overlay's code is now: analyze the code at
     the load address.  */
  if (cache->func != 0 && overlay_debugging)
    {
      struct obj_section *osect = find_pc_overlay (pc);

      if (osect != nullptr
	  && pc_in_unmapped_range (pc, osect)
	  && pc_in_mapped_range (cache->func, osect))
	cache->func = overlay_unmapped_address (cache->func, osect);
    }

  if (cache->func != 0)
    jrisc_analyze_prologue (gdbarch, cache->func, pc, &p);

  if (p.fp_set)
    cache->cfa = (get_frame_register_unsigned (this_frame, JRISC_FP_REGNUM)
		  + p.fp_offset);
  else
    cache->cfa = (get_frame_register_unsigned (this_frame, JRISC_SP_REGNUM)
		  + p.sp_offset);

  for (i = 0; i < 32; i++)
    if (p.saved[i] != 0)
      cache->saved_regs[JRISC_R0_REGNUM + i].set_addr (cache->cfa
							- p.saved[i]);

  /* The caller resumes at the return address held in r29.  */
  cache->saved_regs[JRISC_PC_REGNUM] = cache->saved_regs[JRISC_LR_REGNUM];
  cache->saved_regs[JRISC_SP_REGNUM].set_value (cache->cfa);

  return cache;
}

static void
jrisc_frame_this_id (const frame_info_ptr &this_frame, void **this_cache,
		     struct frame_id *this_id)
{
  struct jrisc_frame_cache *cache = jrisc_frame_cache (this_frame,
						       this_cache);

  /* Without a function we cannot know where the frame starts.  */
  if (cache->func == 0)
    return;

  *this_id = frame_id_build (cache->cfa, cache->func);
}

static struct value *
jrisc_frame_prev_register (const frame_info_ptr &this_frame,
			   void **this_cache, int regnum)
{
  struct jrisc_frame_cache *cache = jrisc_frame_cache (this_frame,
						       this_cache);

  return trad_frame_get_prev_register (this_frame, cache->saved_regs,
				       regnum);
}

static const struct frame_unwind_legacy jrisc_frame_unwind (
  "jrisc prologue",
  NORMAL_FRAME,
  FRAME_UNWIND_ARCH,
  default_frame_unwind_stop_reason,
  jrisc_frame_this_id,
  jrisc_frame_prev_register,
  NULL,
  default_frame_sniffer
);

/* Code overlays.  A function called through the linker's overlay
   manager from an overlay region returns to __ovly_return + 2, which
   pops the real return address and the caller's overlay (the address
   of its _ovly_table entry: vma, size, lma, mapped) from the main RAM
   stack (r27),
   reloads that overlay and returns.  Unwind such a frame by doing the
   same.  If the caller's overlay is not mapped at the moment, its PC is
   given as the corresponding load address, which is how GDB refers to
   code in unmapped overlays.  */

static bool
jrisc_ovly_return_p (CORE_ADDR pc)
{
  bound_minimal_symbol msym = lookup_minimal_symbol_by_pc (pc);
  static const char name[] = "__ovly_return";
  size_t len;

  if (msym.minsym == nullptr)
    return false;
  /* In a Jaguar program, with the prefix of the core's symbols:
     gpu___ovly_return, for example.  */
  len = strlen (msym.minsym->linkage_name ());
  return (len >= sizeof name - 1
	  && strcmp (msym.minsym->linkage_name () + len - (sizeof name - 1),
		     name) == 0
	  && pc == msym.value_address () + 2);
}

static int
jrisc_ovly_return_sniffer (const struct frame_unwind *self,
			   const frame_info_ptr &this_frame, void **this_cache)
{
  return jrisc_ovly_return_p (get_frame_pc (this_frame));
}

static void
jrisc_ovly_return_this_id (const frame_info_ptr &this_frame,
			   void **this_cache, struct frame_id *this_id)
{
  *this_id = frame_id_build (get_frame_register_unsigned (this_frame,
							 JRISC_SP_REGNUM),
			     get_frame_pc (this_frame));
}

static struct value *
jrisc_ovly_return_prev_register (const frame_info_ptr &this_frame,
				 void **this_cache, int regnum)
{
  struct gdbarch *gdbarch = get_frame_arch (this_frame);
  enum bfd_endian byte_order = gdbarch_byte_order (gdbarch);
  CORE_ADDR dram_sp
    = get_frame_register_unsigned (this_frame, JRISC_DRAM_SP_REGNUM);

  if (regnum == JRISC_PC_REGNUM)
    {
      CORE_ADDR pc = read_memory_unsigned_integer (dram_sp, 4, byte_order);
      CORE_ADDR entry = read_memory_unsigned_integer (dram_sp + 4, 4,
						      byte_order);

      if (entry != 0)
	{
	  gdb_byte buf[16];
	  CORE_ADDR vma, size, lma;

	  read_memory (entry, buf, sizeof (buf));
	  vma = extract_unsigned_integer (buf, 4, byte_order);
	  size = extract_unsigned_integer (buf + 4, 4, byte_order);
	  lma = extract_unsigned_integer (buf + 8, 4, byte_order);
	  if (extract_unsigned_integer (buf + 12, 4, byte_order) == 0
	      && pc >= vma && pc < vma + size)
	    pc = pc - vma + lma;
	}
      return frame_unwind_got_constant (this_frame, regnum, pc);
    }
  if (regnum == JRISC_DRAM_SP_REGNUM)
    return frame_unwind_got_constant (this_frame, regnum, dram_sp + 8);
  return frame_unwind_got_register (this_frame, regnum, regnum);
}

/* The PC of the caller of NEXT_FRAME.  A frame in an overlay that is
   not mapped is shown at the overlay's load address.  A direct call to
   it came from the same overlay (calls between overlays return through
   __ovly_return), so a return address in the overlay's run addresses
   is turned into a load address too.  */

static CORE_ADDR
jrisc_unwind_pc (struct gdbarch *gdbarch, const frame_info_ptr &next_frame)
{
  CORE_ADDR pc = frame_unwind_register_unsigned (next_frame,
						 JRISC_PC_REGNUM);

  if (overlay_debugging && get_frame_type (next_frame) == NORMAL_FRAME)
    {
      CORE_ADDR callee_pc = get_frame_pc (next_frame);
      struct obj_section *osect = find_pc_overlay (callee_pc);

      if (osect != nullptr
	  && pc_in_unmapped_range (callee_pc, osect)
	  && pc_in_mapped_range (pc, osect))
	pc = overlay_unmapped_address (pc, osect);
    }
  return pc;
}

static const struct frame_unwind_legacy jrisc_ovly_return_unwind (
  "jrisc overlay return",
  NORMAL_FRAME,
  FRAME_UNWIND_ARCH,
  default_frame_unwind_stop_reason,
  jrisc_ovly_return_this_id,
  jrisc_ovly_return_prev_register,
  NULL,
  jrisc_ovly_return_sniffer
);

static CORE_ADDR
jrisc_frame_base_address (const frame_info_ptr &this_frame, void **this_cache)
{
  return jrisc_frame_cache (this_frame, this_cache)->cfa;
}

static const struct frame_base jrisc_frame_base =
{
  &jrisc_frame_unwind,
  jrisc_frame_base_address,
  jrisc_frame_base_address,
  jrisc_frame_base_address
};

/* DWARF CFI: the return address is r29 and the CFA is the caller's SP.  */

static void
jrisc_dwarf2_frame_init_reg (struct gdbarch *gdbarch, int regnum,
			     struct dwarf2_frame_state_reg *reg,
			     const frame_info_ptr &this_frame)
{
  if (regnum == JRISC_PC_REGNUM)
    reg->how = DWARF2_FRAME_REG_RA;
  else if (regnum == JRISC_SP_REGNUM)
    reg->how = DWARF2_FRAME_REG_CFA;
}

/* Architecture initialization.  */

/* Jaguar programs: a 68000 program linked with GPU and DSP programs,
   whose symbols the linker has renamed with a prefix: "gpu_" or
   "dsp_", or the one given with --jaguar-prefix, which is set with
   "set jrisc jaguar-prefix".  */

static std::string jaguar_prefix;
static cmd_list_element *set_jrisc_list, *show_jrisc_list;

/* The prefix of the overlay manager's symbols: none in a program for
   one core, else that of the core's symbols.  */

static std::string
jrisc_overlay_symbol_prefix (struct gdbarch *gdbarch)
{
  jrisc_gdbarch_tdep *tdep = gdbarch_tdep<jrisc_gdbarch_tdep> (gdbarch);
  std::string prefix = (!jaguar_prefix.empty () ? jaguar_prefix
			: tdep->dsp ? "dsp_" : "gpu_");
  std::string image = "__" + prefix + "image_dest";

  /* A Jaguar program has the core's image.  */
  if (lookup_minimal_symbol (current_program_space, image.c_str ()).minsym
      == nullptr)
    return "";
  return prefix;
}

/* The linker's overlay manager keeps _ovly_table in the format of GDB's
   simple overlay manager.  Other sections loaded somewhere other than
   where they run, in a Jaguar program, are copied there before the
   core starts and stay there: the cores' images, and the data of a
   cartridge.  The other core's overlays, which are not in the table,
   are never mapped as far as this core is concerned.  */

static void
jrisc_overlay_update (struct obj_section *osect)
{
  std::string table
    = (gdbarch_overlay_symbol_prefix (current_inferior ()->arch ())
       + "_ovly_table");

  for (objfile &objfile : current_program_space->objfiles ())
    for (obj_section &sect : objfile.sections ())
      if (section_is_overlay (&sect))
	sect.ovly_mapped
	  = !startswith (bfd_section_name (sect.the_bfd_section),
			 ".jaguar.ovly.");
  if (lookup_minimal_symbol (current_program_space, table.c_str ()).minsym
      != nullptr)
    simple_overlay_update (nullptr);
}

static void
show_jaguar_prefix (struct ui_file *file, int from_tty,
		    struct cmd_list_element *c, const char *value)
{
  if (*value == '\0')
    gdb_printf (file, _("The prefix of the core's symbols in a Jaguar "
			"program is that of the architecture: "
			"\"gpu_\" or \"dsp_\".\n"));
  else
    gdb_printf (file, _("The prefix of the core's symbols in a Jaguar "
			"program is \"%s\".\n"), value);
}

static struct gdbarch *
jrisc_gdbarch_init (struct gdbarch_info info, struct gdbarch_list *arches)
{
  const struct target_desc *tdesc = info.target_desc;
  bool dsp = (info.bfd_arch_info != NULL
	      && info.bfd_arch_info->mach == bfd_mach_jrisc_dsp);
  const struct tdesc_feature *feature;
  bool valid_p = true;
  bool has_altbank;
  int i;

  if (!tdesc_has_registers (tdesc))
    tdesc = dsp ? tdesc_jrisc_dsp.get () : tdesc_jrisc_gpu.get ();

  feature = tdesc_find_feature (tdesc, "org.gnu.gdb.jrisc.core");
  if (feature == NULL)
    return NULL;

  tdesc_arch_data_up tdesc_data = tdesc_data_alloc ();

  for (i = 0; i < 32; i++)
    {
      char name[8];

      xsnprintf (name, sizeof (name), "r%d", i);
      valid_p &= tdesc_numbered_register (feature, tdesc_data.get (),
					  JRISC_R0_REGNUM + i, name);
    }
  valid_p &= tdesc_numbered_register (feature, tdesc_data.get (),
				      JRISC_PC_REGNUM, "pc");
  valid_p &= tdesc_numbered_register (feature, tdesc_data.get (),
				      JRISC_FLAGS_REGNUM, "flags");
  if (!valid_p)
    return NULL;

  /* The alternate bank is optional, but all or nothing.  */
  feature = tdesc_find_feature (tdesc, "org.gnu.gdb.jrisc.altbank");
  has_altbank = feature != NULL;
  if (has_altbank)
    {
      for (i = 0; i < 32; i++)
	{
	  char name[8];

	  xsnprintf (name, sizeof (name), "ar%d", i);
	  valid_p &= tdesc_numbered_register (feature, tdesc_data.get (),
					      JRISC_AR0_REGNUM + i, name);
	}
      if (!valid_p)
	return NULL;
    }

  /* Control registers are optional and individually so.  */
  feature = tdesc_find_feature (tdesc, dsp ? "org.gnu.gdb.jrisc.dsp"
				: "org.gnu.gdb.jrisc.gpu");
  if (feature != NULL)
    {
      static const char *const gpu_names[]
	= { "mtxc", "mtxa", "end", "ctrl", "remain", "divctrl", "hidata" };
      static const char *const dsp_names[]
	= { "mtxc", "mtxa", "end", "ctrl", "remain", "divctrl", "mod",
	    "machi" };
      const char *const *names = dsp ? dsp_names : gpu_names;
      int count = dsp ? ARRAY_SIZE (dsp_names) : ARRAY_SIZE (gpu_names);

      for (i = 0; i < count; i++)
	tdesc_numbered_register (feature, tdesc_data.get (),
				 JRISC_MTXC_REGNUM + i, names[i]);
    }

  /* Reuse an existing architecture if one matches.  */
  for (arches = gdbarch_list_lookup_by_info (arches, &info);
       arches != NULL;
       arches = gdbarch_list_lookup_by_info (arches->next, &info))
    {
      jrisc_gdbarch_tdep *tdep
	= gdbarch_tdep<jrisc_gdbarch_tdep> (arches->gdbarch);

      if (tdep->dsp == dsp && tdep->has_altbank == has_altbank)
	return arches->gdbarch;
    }

  gdbarch *gdbarch
    = gdbarch_alloc (&info, gdbarch_tdep_up (new jrisc_gdbarch_tdep));
  jrisc_gdbarch_tdep *tdep = gdbarch_tdep<jrisc_gdbarch_tdep> (gdbarch);
  tdep->dsp = dsp;
  tdep->has_altbank = has_altbank;

  /* Data types, per the provisional ABI.  */
  set_gdbarch_short_bit (gdbarch, 16);
  set_gdbarch_int_bit (gdbarch, 32);
  set_gdbarch_long_bit (gdbarch, 32);
  set_gdbarch_long_long_bit (gdbarch, 64);
  set_gdbarch_ptr_bit (gdbarch, 32);
  set_gdbarch_addr_bit (gdbarch, 32);

  /* Registers.  */
  set_gdbarch_num_regs (gdbarch, JRISC_NUM_REGS);
  set_gdbarch_sp_regnum (gdbarch, JRISC_SP_REGNUM);
  set_gdbarch_pc_regnum (gdbarch, JRISC_PC_REGNUM);
  set_gdbarch_dwarf2_reg_to_regnum (gdbarch, jrisc_dwarf2_reg_to_regnum);
  if (has_altbank)
    {
      set_gdbarch_num_pseudo_regs (gdbarch, JRISC_NUM_BANK_PSEUDOS);
      set_gdbarch_pseudo_register_read_value
	(gdbarch, jrisc_pseudo_register_read_value);
      set_gdbarch_pseudo_register_write (gdbarch,
					 jrisc_pseudo_register_write);
    }
  tdesc_use_registers (gdbarch, tdesc, std::move (tdesc_data));
  if (has_altbank)
    {
      set_tdesc_pseudo_register_name (gdbarch, jrisc_pseudo_register_name);
      set_tdesc_pseudo_register_type (gdbarch, jrisc_pseudo_register_type);
      set_tdesc_pseudo_register_reggroup_p
	(gdbarch, jrisc_pseudo_register_reggroup_p);
    }

  /* Code.  */
  set_gdbarch_max_insn_length (gdbarch, 6);
  set_gdbarch_breakpoint_kind_from_pc (gdbarch,
				       jrisc_breakpoint::kind_from_pc);
  set_gdbarch_sw_breakpoint_from_kind (gdbarch,
				       jrisc_breakpoint::bp_from_kind);
  set_gdbarch_memory_insert_breakpoint (gdbarch,
					jrisc_memory_insert_breakpoint);
  set_gdbarch_memory_remove_breakpoint (gdbarch,
					jrisc_memory_remove_breakpoint);
  set_gdbarch_skip_prologue (gdbarch, jrisc_skip_prologue);

  /* Overlays, also in Jaguar programs.  */
  set_gdbarch_overlay_update (gdbarch, jrisc_overlay_update);
  set_gdbarch_overlay_symbol_prefix (gdbarch, jrisc_overlay_symbol_prefix);
  set_gdbarch_unwind_pc (gdbarch, jrisc_unwind_pc);

  /* Stack and frames.  */
  set_gdbarch_inner_than (gdbarch, core_addr_lessthan);
  set_gdbarch_frame_align (gdbarch, jrisc_frame_align);
  set_gdbarch_return_value (gdbarch, jrisc_return_value);

  gdbarch_init_osabi (info, gdbarch);

  dwarf2_frame_set_init_reg (gdbarch, jrisc_dwarf2_frame_init_reg);
  frame_unwind_append_unwinder (gdbarch, &jrisc_ovly_return_unwind);
  dwarf2_append_unwinders (gdbarch);
  frame_unwind_append_unwinder (gdbarch, &jrisc_frame_unwind);
  frame_base_set_default (gdbarch, &jrisc_frame_base);

  return gdbarch;
}

INIT_GDB_FILE (jrisc_tdep)
{
  gdbarch_register (bfd_arch_jrisc, jrisc_gdbarch_init);

  initialize_tdesc_jrisc_gpu ();
  initialize_tdesc_jrisc_dsp ();

  add_setshow_prefix_cmd ("jrisc", no_class,
			  _("Jaguar RISC specific commands."),
			  _("Jaguar RISC specific commands."),
			  &set_jrisc_list, &show_jrisc_list,
			  &setlist, &showlist);
  add_setshow_string_noescape_cmd ("jaguar-prefix", class_support,
				   &jaguar_prefix, _("\
Set the prefix of the core's symbols in a Jaguar program."), _("\
Show the prefix of the core's symbols in a Jaguar program."), _("\
In a Jaguar program, the linker renames the GPU's and DSP's global\n\
symbols with a prefix: \"gpu_\" or \"dsp_\" (the default, chosen by the\n\
architecture), or the one given to its --jaguar-prefix option.  GDB\n\
finds the overlay manager's symbols with it."),
				   nullptr, show_jaguar_prefix,
				   &set_jrisc_list, &show_jrisc_list);
}
