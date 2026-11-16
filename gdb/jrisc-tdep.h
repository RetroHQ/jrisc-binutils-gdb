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

#ifndef GDB_JRISC_TDEP_H
#define GDB_JRISC_TDEP_H

#include "gdbarch.h"
#include "opcode/jrisc.h"

/* Raw register numbers.  These match the DWARF numbering and the
   regnum attributes in features/jrisc-*.xml.  */
enum
{
  JRISC_R0_REGNUM = 0,		/* r0..r31 of the active bank.  */
  JRISC_R14_REGNUM = 14,
  JRISC_R15_REGNUM = 15,
  /* JRISC_LR_REGNUM (r29), JRISC_FP_REGNUM (r30) and JRISC_SP_REGNUM
     (r31) come from opcode/jrisc.h.  */
  JRISC_AR0_REGNUM = 32,	/* ar0..ar31: the other bank.  */
  JRISC_PC_REGNUM = 64,
  JRISC_FLAGS_REGNUM = 65,
  /* Control registers; which ones exist depends on the core.  */
  JRISC_MTXC_REGNUM = 66,
  JRISC_MTXA_REGNUM,
  JRISC_END_REGNUM,
  JRISC_CTRL_REGNUM,
  JRISC_REMAIN_REGNUM,
  JRISC_DIVCTRL_REGNUM,
  JRISC_HIDATA_REGNUM,		/* GPU.  */
  JRISC_MOD_REGNUM = JRISC_HIDATA_REGNUM,	/* DSP.  */
  JRISC_MACHI_REGNUM,		/* DSP.  */
  JRISC_NUM_REGS
};

/* Bits of the FLAGS register.  */
#define JRISC_FLAG_IMASK	(1u << 3)
#define JRISC_FLAG_REGPAGE	(1u << 14)

/* Pseudo registers r0_b0..r31_b0 and r0_b1..r31_b1 name the two banks
   absolutely; they exist when the target reports the alternate bank.  */
#define JRISC_NUM_BANK_PSEUDOS	64

struct jrisc_gdbarch_tdep : gdbarch_tdep_base
{
  /* TOM (false) or JERRY (true).  */
  bool dsp = false;

  /* Does the target supply ar0..ar31?  */
  bool has_altbank = false;
};

#endif /* GDB_JRISC_TDEP_H */
