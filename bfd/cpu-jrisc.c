/* BFD support for the Atari Jaguar RISC processors (TOM GPU, JERRY DSP).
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

#include "sysdep.h"
#include "bfd.h"
#include "libbfd.h"

/* TOM and JERRY code cannot be mixed in one link.  Machine 0 ("jrisc")
   means the core is not yet known and is compatible with either.  */

static const bfd_arch_info_type *
jrisc_compatible (const bfd_arch_info_type *a, const bfd_arch_info_type *b)
{
  if (a->arch != b->arch)
    return NULL;
  if (a->mach == b->mach || b->mach == 0)
    return a;
  if (a->mach == 0)
    return b;
  return NULL;
}

#define N(NUMBER, PRINT, DEFAULT, NEXT)			\
  {							\
    32,		/* Bits in a word.  */			\
    32,		/* Bits in an address.  */		\
    8,		/* Bits in a byte.  */			\
    bfd_arch_jrisc,					\
    NUMBER,						\
    "jrisc",						\
    PRINT,						\
    1,		/* Section alignment power.  */		\
    DEFAULT,						\
    jrisc_compatible,					\
    bfd_default_scan,					\
    bfd_arch_default_fill,				\
    NEXT,						\
    0 /* Maximum offset of a reloc from the start of an insn.  */ \
  }

/* "jrisc" leaves the core unspecified (tools then assume TOM);
   "jrisc:gpu" and "jrisc:dsp" name a core.  */

static const bfd_arch_info_type arch_info_struct[] =
{
  N (bfd_mach_jrisc_gpu, "jrisc:gpu", false, &arch_info_struct[1]),
  N (bfd_mach_jrisc_dsp, "jrisc:dsp", false, NULL)
};

const bfd_arch_info_type bfd_jrisc_arch =
  N (0, "jrisc", true, arch_info_struct);
