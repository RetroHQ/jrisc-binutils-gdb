/* Atari Jaguar RISC specific support for 32-bit ELF: code overlays.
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

/* The TOM and JERRY RISC cores run code from their small local RAM.
   Larger programs are linked as overlays: output sections whose run
   addresses (VMAs) overlap form an overlay region, and each of them is
   an overlay, loaded into the region from its load address (LMA) by an
   overlay manager that the linker adds to the program.  Calls into an
   overlay go through a stub that calls the manager.  The stubs go in
   the output section .ovl.stubs if the linker script has one, which
   the default scripts put in main RAM (the cores can execute code
   there if every jump is long aligned, which the stubs are); otherwise
   they are in local RAM, those for calls from an overlay at its end.  */

/* What the linker emulation provides.  */

struct jrisc_elf_params
{
  /* Add the linker-created input section S to the output section named
     OUTPUT_NAME, creating it if need be.  */
  void (*place_section) (asection *s, const char *output_name);

  /* Whether the linker script has an output section named NAME.  */
  bool (*have_output_section) (const char *name);

  /* Whether the program is to be written as a 68000 object
     (--jaguar-object).  The linker then records, in the section
     JRISC_JAGUAR_FIXUP_SECTION, the main-RAM addresses it puts in the
     overlay manager and tables, and makes the relocations it emits
     for calls through overlay stubs point at the stubs.  */
  bool jaguar_object;
};

/* Entries of three big-endian longs: the address of a main-RAM address
   that the linker wrote, its kind (JRISC_JAGUAR_FIXUP_MOVEI for the
   constant of a MOVEI, JRISC_JAGUAR_FIXUP_32 for a long) and an address
   in the same section as the target, for when the target is not.  */
#define JRISC_JAGUAR_FIXUP_SECTION ".jaguar.fixup"
#define JRISC_JAGUAR_FIXUP_MOVEI 1
#define JRISC_JAGUAR_FIXUP_32 2

/* Writing a core's program as a 68000 object.  */
struct jrisc_jaguar_object_params
{
  /* Put before the names of the program's global symbols; NULL for
     "gpu_" or "dsp_", from the core.  */
  const char *prefix;

  /* The core's local RAM.  */
  bfd_vma local_start, local_end;

  /* The size of the r27 stack, which becomes a section of the object;
     __dram_stack is its end.  */
  bfd_vma dram_stack_size;
};

/* Read IN_NAME, a final link of a core's program made with
   jaguar_object set (and so with its relocations emitted), and write it
   to OUT_NAME as a relocatable 68000 ELF object: the program in local
   RAM as one section to be copied there, its main-RAM parts and debug
   information as sections that can go anywhere, and its global symbols
   prefixed.  Returns false, having reported the error, if that fails.  */
extern bool jrisc_elf_write_jaguar_object
  (const char *in_name, const char *out_name,
   const struct jrisc_jaguar_object_params *params);

/* Whether INFO is a link that overlay support can be used with.  */
extern bool jrisc_elf_overlay_link_p (struct bfd_link_info *info);

extern void jrisc_elf_setup (struct bfd_link_info *info,
			     struct jrisc_elf_params *params);

/* Find the overlays, from the output section addresses.  Returns 0 on
   error, 1 if there are none and 2 if there are some.  */
extern int jrisc_elf_find_overlays (struct bfd_link_info *info);

/* Whether output section OSEC is an overlay.  */
extern bool jrisc_elf_overlay_section_p (struct bfd_link_info *info,
					 asection *osec);

/* Once overlays have been found: work out which stubs are needed, then
   create and place the sections holding the stubs, the overlay manager
   and the overlay tables.  */
extern bool jrisc_elf_size_overlay_support (struct bfd_link_info *info);

/* Automatic overlays.  */

struct jrisc_auto_overlay_params
{
  /* The core's local RAM.  */
  bfd_vma local_start, local_end;
  /* How many overlay regions to make (0 means 1).  */
  unsigned int num_regions;
  /* Local RAM to leave unused, at its top, and how much of that is
     for the r15 stack.  */
  bfd_vma reserved_space;
  bfd_vma local_stack_size;
  /* The entry symbol, whose section stays resident.  */
  const char *entry;
};

/* If the program's code and local data do not fit in local RAM, put
   code in overlays and write a linker script for them to SCRIPT, to be
   used in a second link.  Call it after a preliminary sizing of the
   sections.  Returns 0 on error, 1 if no overlays are needed (or they
   cannot be used with this link) and 2 if the script was written.  */
extern int jrisc_elf_auto_overlay (struct bfd_link_info *info,
				   const struct jrisc_auto_overlay_params *,
				   FILE *script);
