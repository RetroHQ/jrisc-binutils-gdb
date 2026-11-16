/* tc-jrisc.h -- Header file for tc-jrisc.c (Atari Jaguar TOM/JERRY RISC).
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

   You should have received a copy of the GNU General Public License along
   with GAS; see the file COPYING.  If not, write to the Free Software
   Foundation, 51 Franklin Street - Fifth Floor, Boston, MA 02110-1301, USA.  */

#define TC_JRISC 1
#define TARGET_BYTES_BIG_ENDIAN 1
#define WORKING_DOT_WORD

#define TARGET_FORMAT	"elf32-jrisc"
#define TARGET_ARCH	bfd_arch_jrisc

/* MADMAC-style numbers: %1010 binary; $1F hexadecimal is enabled at
   run time via literal_prefix_dollar_hex.  */
#define LITERAL_PREFIXPERCENT_BIN

#define md_undefined_symbol(NAME)	0
#define md_operand(X)
#define md_section_align(SEG, SIZE)	(SIZE)

/* JR displacements are relative to the following instruction.  */
#define MD_PCREL_FROM_SECTION(FIX, SEC) jrisc_pcrel_from_section (FIX, SEC)
extern long jrisc_pcrel_from_section (struct fix *, segT);

/* -mrelax: "jr" grows into "movei #target,r28 ; jump cc,(r28)".  */
#define TC_GENERIC_RELAX_TABLE md_relax_table
extern const struct relax_type md_relax_table[];

/* Code alignment is padded with NOPs; with -mrelax it is also recorded
   with an R_JRISC_ALIGN reloc so that the linker preserves it.  */
#define HANDLE_ALIGN(SEC, FRAGP) jrisc_handle_align (FRAGP)
extern void jrisc_handle_align (struct frag *);
#define MAX_MEM_FOR_RS_ALIGN_CODE(P2ALIGN, MAX) (1 + 2)

/* Linker relaxation support, as in the FT32 and AVR ports.  */
#define TC_FORCE_RELOCATION(FIX) jrisc_force_relocation (FIX)
#define TC_FORCE_RELOCATION_SUB_SAME(FIX, SEG) \
  (! SEG_NORMAL (SEG) || jrisc_force_relocation (FIX))
extern int jrisc_force_relocation (struct fix *);

/* Always run fixup_segment: TC_FORCE_RELOCATION decides which fixups
   become relocations, and md_apply_fix turns differences into DIFF
   relocs.  */
#define TC_LINKRELAX_FIXUP(SEG) 0

#define TC_VALIDATE_FIX_SUB(FIX, SEG) jrisc_validate_fix_sub (FIX)
extern int jrisc_validate_fix_sub (struct fix *);

#define md_allow_local_subtract(L, R, S) jrisc_allow_local_subtract (L, R, S)
extern bool jrisc_allow_local_subtract (expressionS *, expressionS *, segT);

/* Hazard tracking must not look across these.  */
#define md_flush_pending_output() jrisc_flush_pending_output ()
extern void jrisc_flush_pending_output (void);

/* DWARF.  */
#define DWARF2_LINE_MIN_INSN_LENGTH	2
#define TARGET_USE_CFIPOP		1
#define DWARF2_DEFAULT_RETURN_COLUMN	29	/* r29, the link register.  */
#define DWARF2_CIE_DATA_ALIGNMENT	(-4)
#define tc_cfi_frame_initial_instructions jrisc_cfi_frame_initial_instructions
extern void jrisc_cfi_frame_initial_instructions (void);
#define tc_regname_to_dw2regnum jrisc_regname_to_dw2regnum
extern int jrisc_regname_to_dw2regnum (char *);
