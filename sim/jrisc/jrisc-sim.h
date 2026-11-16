/* Simulator for the Atari Jaguar RISC processors.

   Copyright (C) 2026 Free Software Foundation, Inc.

   This file is part of simulators.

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

#ifndef JRISC_SIM_H
#define JRISC_SIM_H

#include <stdint.h>

/* Register numbers, as used by GDB (see gdb/jrisc-tdep.h).  */
enum
{
  JRISC_SIM_R0 = 0,		/* r0..r31 of the active bank.  */
  JRISC_SIM_AR0 = 32,		/* ar0..ar31: the other bank.  */
  JRISC_SIM_PC = 64,
  JRISC_SIM_FLAGS = 65,
  JRISC_SIM_MTXC = 66,
  JRISC_SIM_MTXA,
  JRISC_SIM_END,
  JRISC_SIM_CTRL,
  JRISC_SIM_REMAIN,
  JRISC_SIM_DIVCTRL,
  JRISC_SIM_HIDATA,		/* GPU HIDATA, DSP MOD.  */
  JRISC_SIM_MACHI,		/* DSP only.  */
  JRISC_SIM_NUM_REGS
};

struct jrisc_cpu_state
{
  /* The two register banks; R points at the active one (selected by
     REGPAGE in FLAGS) and ALT at the other.  */
  uint32_t bank[2][32];
  uint32_t *r;
  uint32_t *alt;

  uint32_t pc;
  int z, n, c;
  uint32_t flags_hi;		/* FLAGS bits other than Z, C and N.  */

  uint32_t mtxc, mtxa, end, ctrl;
  uint32_t remain, divctrl;
  uint32_t hidata;		/* GPU HIDATA; the DSP's MOD register.  */
  int64_t acc;			/* Multiply accumulator (40 bits on the DSP).  */

  int dsp;			/* Simulating JERRY rather than TOM.  */

  /* A taken JUMP/JR: after the delay slot instruction, go to
     BRANCH_TARGET.  BRANCH_PENDING counts down the instructions.  */
  int branch_pending;
  uint32_t branch_target;

  uint64_t insn_count;
};

#define JRISC_SIM_CPU(cpu) ((struct jrisc_cpu_state *) CPU_ARCH_DATA (cpu))

#endif /* JRISC_SIM_H */
