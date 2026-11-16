/* Atari Jaguar RISC (TOM GPU / JERRY DSP) ELF support for BFD.
   Copyright (C) 2026 Free Software Foundation, Inc.

   This file is part of BFD, the Binary File Descriptor library.

   This program is free software; you can redistribute it and/or modify
   it under the terms of the GNU General Public License as published by
   the Free Software Foundation; either version 3 of the License, or
   (at your option) any later version.

   This program is distributed in the hope that it will be useful,
   but WITHOUT ANY WARRANTY; without even the implied warranty of
   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
   GNU General Public License for more details.

   You should have received a copy of the GNU General Public License
   along with this program; if not, write to the Free Software Foundation,
   Inc., 51 Franklin Street - Fifth Floor, Boston, MA 02110-1301, USA.  */

#ifndef _ELF_JRISC_H
#define _ELF_JRISC_H

#include "elf/reloc-macros.h"

/* Relocation types.  */
START_RELOC_NUMBERS (elf_jrisc_reloc_type)
  RELOC_NUMBER (R_JRISC_NONE, 0)
  /* Plain big-endian data.  */
  RELOC_NUMBER (R_JRISC_32, 1)
  RELOC_NUMBER (R_JRISC_16, 2)
  RELOC_NUMBER (R_JRISC_8, 3)
  RELOC_NUMBER (R_JRISC_32_PCREL, 4)
  /* 32-bit immediate of MOVEI, stored low 16-bit word first.  */
  RELOC_NUMBER (R_JRISC_MOVEI32, 5)
  /* JR: signed 5-bit word displacement from PC+2 in bits 9:5.  */
  RELOC_NUMBER (R_JRISC_JR, 6)
  /* Unsigned 5-bit immediate (0..31) in bits 9:5 (MOVEQ, BTST, ...).  */
  RELOC_NUMBER (R_JRISC_IMM5, 7)
  /* Marks a "movei #sym,r28 ; jump cc,(r28)" sequence that the linker
     may shrink back to "jr cc,sym".  */
  RELOC_NUMBER (R_JRISC_RELAX, 8)
  /* Alignment requirement (addend = log2 alignment) that linker
     relaxation must preserve.  */
  RELOC_NUMBER (R_JRISC_ALIGN, 9)
  /* Symbol differences that linker relaxation must adjust.  */
  RELOC_NUMBER (R_JRISC_DIFF8, 10)
  RELOC_NUMBER (R_JRISC_DIFF16, 11)
  RELOC_NUMBER (R_JRISC_DIFF32, 12)
END_RELOC_NUMBERS (R_JRISC_max)

/* e_flags: which core the object was assembled for.  */
#define EF_JRISC_MACH_MASK	0x0000000f
#define EF_JRISC_MACH_GPU	0x00000001	/* TOM.  */
#define EF_JRISC_MACH_DSP	0x00000002	/* JERRY.  */

#endif /* _ELF_JRISC_H */
