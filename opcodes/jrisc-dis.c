/* Disassemble Atari Jaguar RISC (TOM GPU / JERRY DSP) instructions.
   Copyright (C) 2026 Free Software Foundation, Inc.

   This file is part of the GNU opcodes library.

   This library is free software; you can redistribute it and/or modify
   it under the terms of the GNU General Public License as published by
   the Free Software Foundation; either version 3, or (at your option)
   any later version.

   It is distributed in the hope that it will be useful, but WITHOUT
   ANY WARRANTY; without even the implied warranty of MERCHANTABILITY
   or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public
   License for more details.

   You should have received a copy of the GNU General Public License
   along with this file; see the file COPYING.  If not, write to the
   Free Software Foundation, 51 Franklin Street - Fifth Floor, Boston,
   MA 02110-1301, USA.  */

#include "sysdep.h"
#include <stdio.h>
#include "disassemble.h"
#include "opcode/jrisc.h"

/* Output follows MADMAC syntax so that the disassembly can be fed back
   to the assembler.  */

static int
read_word (bfd_vma addr, unsigned int *word, disassemble_info *info)
{
  bfd_byte buf[2];
  int status = info->read_memory_func (addr, buf, 2, info);

  if (status != 0)
    {
      info->memory_error_func (status, addr, info);
      return -1;
    }
  *word = (buf[0] << 8) | buf[1];
  return 0;
}

static void
print_reg (disassemble_info *info, unsigned int r)
{
  info->fprintf_styled_func (info->stream, dis_style_register, "r%u", r);
}

static void
print_text (disassemble_info *info, const char *s)
{
  info->fprintf_styled_func (info->stream, dis_style_text, "%s", s);
}

static void
print_cond (disassemble_info *info, unsigned int cc)
{
  const char *name = jrisc_cond_name (cc);

  if (name != NULL)
    info->fprintf_styled_func (info->stream, dis_style_sub_mnemonic,
			       "%s", name);
  else
    info->fprintf_styled_func (info->stream, dis_style_immediate,
			       "%u", cc);
}

int
print_insn_jrisc (bfd_vma addr, disassemble_info *info)
{
  unsigned int insn, r1, r2, mach;
  const struct jrisc_opcode *op;

  info->bytes_per_chunk = 2;
  info->display_endian = BFD_ENDIAN_BIG;
  info->insn_info_valid = 1;
  info->branch_delay_insns = 0;
  info->data_size = 0;
  info->insn_type = dis_nonbranch;
  info->target = 0;
  info->target2 = 0;

  if (read_word (addr, &insn, info) != 0)
    return -1;

  mach = info->mach == bfd_mach_jrisc_dsp ? JRISC_DSP : JRISC_GPU;
  op = jrisc_decode (insn, mach);
  if (op == NULL)
    {
      info->insn_type = dis_noninsn;
      info->fprintf_styled_func (info->stream, dis_style_assembler_directive,
				 ".word");
      print_text (info, "\t");
      info->fprintf_styled_func (info->stream, dis_style_immediate,
				 "0x%04x", insn);
      return 2;
    }

  r1 = JRISC_REG1 (insn);
  r2 = JRISC_REG2 (insn);

  info->fprintf_styled_func (info->stream, dis_style_mnemonic,
			     "%s", op->name);
  if (op->format != JRISC_FMT_NONE)
    print_text (info, "\t");

  switch (op->format)
    {
    case JRISC_FMT_NONE:
      break;

    case JRISC_FMT_RD:
      print_reg (info, r2);
      break;

    case JRISC_FMT_RS_RD:
      print_reg (info, r1);
      print_text (info, ",");
      print_reg (info, r2);
      break;

    case JRISC_FMT_IMM_RD:
      info->fprintf_styled_func (info->stream, dis_style_immediate, "#%d",
				 jrisc_decode_imm (r1, op->imm));
      print_text (info, ",");
      print_reg (info, r2);
      break;

    case JRISC_FMT_MOVEI:
      {
	unsigned int lo, hi;
	bfd_vma value;

	if (read_word (addr + 2, &lo, info) != 0
	    || read_word (addr + 4, &hi, info) != 0)
	  return -1;
	value = ((bfd_vma) hi << 16) | lo;
	info->fprintf_styled_func (info->stream, dis_style_immediate,
				   "#$%lx", (unsigned long) value);
	print_text (info, ",");
	print_reg (info, r2);
	/* The value is frequently an address; let objdump show it.  */
	info->target = value;
	info->insn_type = dis_dref;
	info->data_size = 4;
	return 6;
      }

    case JRISC_FMT_PC_RD:
      info->fprintf_styled_func (info->stream, dis_style_register, "pc");
      print_text (info, ",");
      print_reg (info, r2);
      break;

    case JRISC_FMT_LOAD:
      print_text (info, "(");
      print_reg (info, r1);
      print_text (info, "),");
      print_reg (info, r2);
      info->insn_type = dis_dref;
      break;

    case JRISC_FMT_LOAD_IDX_IMM:
      print_text (info, "(");
      print_reg (info, op->reg1);
      print_text (info, "+");
      info->fprintf_styled_func (info->stream, dis_style_address_offset,
				 "%d", jrisc_decode_imm (r1, op->imm));
      print_text (info, "),");
      print_reg (info, r2);
      info->insn_type = dis_dref;
      break;

    case JRISC_FMT_LOAD_IDX_REG:
      print_text (info, "(");
      print_reg (info, op->reg1);
      print_text (info, "+");
      print_reg (info, r1);
      print_text (info, "),");
      print_reg (info, r2);
      info->insn_type = dis_dref;
      break;

    case JRISC_FMT_STORE:
      print_reg (info, r2);
      print_text (info, ",(");
      print_reg (info, r1);
      print_text (info, ")");
      info->insn_type = dis_dref;
      break;

    case JRISC_FMT_STORE_IDX_IMM:
      print_reg (info, r2);
      print_text (info, ",(");
      print_reg (info, op->reg1);
      print_text (info, "+");
      info->fprintf_styled_func (info->stream, dis_style_address_offset,
				 "%d", jrisc_decode_imm (r1, op->imm));
      print_text (info, ")");
      info->insn_type = dis_dref;
      break;

    case JRISC_FMT_STORE_IDX_REG:
      print_reg (info, r2);
      print_text (info, ",(");
      print_reg (info, op->reg1);
      print_text (info, "+");
      print_reg (info, r1);
      print_text (info, ")");
      info->insn_type = dis_dref;
      break;

    case JRISC_FMT_JUMP:
      print_cond (info, r2);
      print_text (info, ",(");
      print_reg (info, r1);
      print_text (info, ")");
      info->branch_delay_insns = 1;
      info->insn_type = r2 == 0 ? dis_branch : dis_condbranch;
      break;

    case JRISC_FMT_JR:
      {
	int disp = jrisc_decode_imm (r1, JRISC_IMM_S5);

	print_cond (info, r2);
	print_text (info, ",");
	info->target = addr + 2 + disp * 2;
	info->print_address_func (info->target, info);
	info->branch_delay_insns = 1;
	info->insn_type = r2 == 0 ? dis_branch : dis_condbranch;
      }
      break;

    default:
      abort ();
    }

  return 2;
}
