/* Atari Jaguar RISC (TOM GPU / JERRY DSP) specific support for 32-bit ELF.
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
#include "elf-bfd.h"
#include "elf/jrisc.h"
#include "opcode/jrisc.h"
#include "elf32-jrisc.h"
#include "libiberty.h"
#include "hashtab.h"

static bfd_reloc_status_type jrisc_elf_reloc
  (bfd *, arelent *, asymbol *, void *, asection *, bfd *, char **);
static bfd_reloc_status_type jrisc_elf_ignore_reloc
  (bfd *, arelent *, asymbol *, void *, asection *, bfd *, char **);

static reloc_howto_type jrisc_elf_howto_table[] =
{
  HOWTO (R_JRISC_NONE, 0, 0, 0, false, 0, complain_overflow_dont,
	 bfd_elf_generic_reloc, "R_JRISC_NONE", false, 0, 0, false),

  HOWTO (R_JRISC_32, 0, 4, 32, false, 0, complain_overflow_bitfield,
	 bfd_elf_generic_reloc, "R_JRISC_32", false, 0, 0xffffffff, false),

  HOWTO (R_JRISC_16, 0, 2, 16, false, 0, complain_overflow_bitfield,
	 bfd_elf_generic_reloc, "R_JRISC_16", false, 0, 0xffff, false),

  HOWTO (R_JRISC_8, 0, 1, 8, false, 0, complain_overflow_bitfield,
	 bfd_elf_generic_reloc, "R_JRISC_8", false, 0, 0xff, false),

  HOWTO (R_JRISC_32_PCREL, 0, 4, 32, true, 0, complain_overflow_signed,
	 bfd_elf_generic_reloc, "R_JRISC_32_PCREL", false, 0, 0xffffffff,
	 true),

  /* The two halves of the MOVEI immediate are swapped.  */
  HOWTO (R_JRISC_MOVEI32, 0, 4, 32, false, 0, complain_overflow_dont,
	 jrisc_elf_reloc, "R_JRISC_MOVEI32", false, 0, 0xffffffff, false),

  /* S + A - (P + 2), in words, in bits 9:5.  */
  HOWTO (R_JRISC_JR, 1, 2, 5, true, 5, complain_overflow_signed,
	 jrisc_elf_reloc, "R_JRISC_JR", false, 0, 0x03e0, true),

  HOWTO (R_JRISC_IMM5, 0, 2, 5, false, 5, complain_overflow_unsigned,
	 bfd_elf_generic_reloc, "R_JRISC_IMM5", false, 0, 0x03e0, false),

  HOWTO (R_JRISC_RELAX, 0, 0, 0, false, 0, complain_overflow_dont,
	 jrisc_elf_ignore_reloc, "R_JRISC_RELAX", false, 0, 0, false),

  HOWTO (R_JRISC_ALIGN, 0, 0, 0, false, 0, complain_overflow_dont,
	 jrisc_elf_ignore_reloc, "R_JRISC_ALIGN", false, 0, 0, false),

  /* The DIFF relocs carry the assembly-time difference in the section
     contents; the linker only adjusts it when relaxing.  */
  HOWTO (R_JRISC_DIFF8, 0, 1, 8, false, 0, complain_overflow_dont,
	 jrisc_elf_ignore_reloc, "R_JRISC_DIFF8", false, 0, 0xff, false),

  HOWTO (R_JRISC_DIFF16, 0, 2, 16, false, 0, complain_overflow_dont,
	 jrisc_elf_ignore_reloc, "R_JRISC_DIFF16", false, 0, 0xffff, false),

  HOWTO (R_JRISC_DIFF32, 0, 4, 32, false, 0, complain_overflow_dont,
	 jrisc_elf_ignore_reloc, "R_JRISC_DIFF32", false, 0, 0xffffffff,
	 false),
};

struct jrisc_reloc_map
{
  bfd_reloc_code_real_type bfd_reloc_val;
  unsigned int jrisc_reloc_val;
};

static const struct jrisc_reloc_map jrisc_reloc_map[] =
{
  { BFD_RELOC_NONE,		R_JRISC_NONE },
  { BFD_RELOC_32,		R_JRISC_32 },
  { BFD_RELOC_16,		R_JRISC_16 },
  { BFD_RELOC_8,		R_JRISC_8 },
  { BFD_RELOC_32_PCREL,		R_JRISC_32_PCREL },
  { BFD_RELOC_JRISC_MOVEI32,	R_JRISC_MOVEI32 },
  { BFD_RELOC_JRISC_JR,		R_JRISC_JR },
  { BFD_RELOC_JRISC_IMM5,	R_JRISC_IMM5 },
  { BFD_RELOC_JRISC_RELAX,	R_JRISC_RELAX },
  { BFD_RELOC_JRISC_ALIGN,	R_JRISC_ALIGN },
  { BFD_RELOC_JRISC_DIFF8,	R_JRISC_DIFF8 },
  { BFD_RELOC_JRISC_DIFF16,	R_JRISC_DIFF16 },
  { BFD_RELOC_JRISC_DIFF32,	R_JRISC_DIFF32 },
};

static reloc_howto_type *
jrisc_reloc_type_lookup (bfd *abfd ATTRIBUTE_UNUSED,
			 bfd_reloc_code_real_type code)
{
  unsigned int i;

  for (i = 0; i < sizeof (jrisc_reloc_map) / sizeof (jrisc_reloc_map[0]); i++)
    if (jrisc_reloc_map[i].bfd_reloc_val == code)
      return &jrisc_elf_howto_table[jrisc_reloc_map[i].jrisc_reloc_val];

  return NULL;
}

static reloc_howto_type *
jrisc_reloc_name_lookup (bfd *abfd ATTRIBUTE_UNUSED, const char *r_name)
{
  unsigned int i;

  for (i = 0; i < sizeof (jrisc_elf_howto_table) / sizeof (jrisc_elf_howto_table[0]); i++)
    if (jrisc_elf_howto_table[i].name != NULL
	&& strcasecmp (jrisc_elf_howto_table[i].name, r_name) == 0)
      return &jrisc_elf_howto_table[i];

  return NULL;
}

static bool
jrisc_info_to_howto_rela (bfd *abfd, arelent *cache_ptr,
			  Elf_Internal_Rela *dst)
{
  unsigned int r_type = ELF32_R_TYPE (dst->r_info);

  if (r_type >= (unsigned int) R_JRISC_max)
    {
      /* xgettext:c-format */
      _bfd_error_handler (_("%pB: unsupported relocation type %#x"),
			  abfd, r_type);
      bfd_set_error (bfd_error_bad_value);
      return false;
    }

  cache_ptr->howto = &jrisc_elf_howto_table[r_type];
  return true;
}

/* Store VALUE into the instruction stream at DATA for relocation TYPE.
   ADDRESS is the run-time address of DATA.  */

static bfd_reloc_status_type
jrisc_apply_reloc (bfd *abfd, unsigned int type, bfd_byte *data,
		   bfd_vma address, bfd_vma value)
{
  switch (type)
    {
    case R_JRISC_MOVEI32:
      bfd_put_16 (abfd, value & 0xffff, data);
      bfd_put_16 (abfd, (value >> 16) & 0xffff, data + 2);
      return bfd_reloc_ok;

    case R_JRISC_JR:
      {
	bfd_signed_vma disp = (bfd_signed_vma) (value - (address + 2));
	unsigned int insn;

	if ((disp & 1) != 0)
	  return bfd_reloc_dangerous;
	disp >>= 1;
	if (disp < -16 || disp > 15)
	  return bfd_reloc_overflow;
	insn = bfd_get_16 (abfd, data);
	insn = (insn & ~0x03e0) | ((disp & 0x1f) << 5);
	bfd_put_16 (abfd, insn, data);
	return bfd_reloc_ok;
      }

    default:
      abort ();
    }
}

/* Special function for MOVEI32 and JR when relocating outside the ELF
   linker (e.g. bfd_perform_relocation).  */

static bfd_reloc_status_type
jrisc_elf_reloc (bfd *abfd, arelent *reloc_entry, asymbol *symbol,
		 void *data, asection *input_section, bfd *output_bfd,
		 char **error_message ATTRIBUTE_UNUSED)
{
  bfd_vma value, address;
  bfd_size_type octets;

  if (output_bfd != NULL)
    return bfd_elf_generic_reloc (abfd, reloc_entry, symbol, data,
				  input_section, output_bfd, error_message);

  octets = reloc_entry->address * bfd_octets_per_byte (abfd, input_section);
  if (!bfd_reloc_offset_in_range (reloc_entry->howto, abfd, input_section,
				  octets))
    return bfd_reloc_outofrange;

  if (bfd_is_und_section (symbol->section) && (symbol->flags & BSF_WEAK) == 0)
    return bfd_reloc_undefined;

  value = (symbol->value + symbol->section->output_section->vma
	   + symbol->section->output_offset + reloc_entry->addend);
  address = (input_section->output_section->vma
	     + input_section->output_offset + reloc_entry->address);

  return jrisc_apply_reloc (abfd, reloc_entry->howto->type,
			    (bfd_byte *) data + octets, address, value);
}

static bfd_reloc_status_type
jrisc_elf_ignore_reloc (bfd *abfd ATTRIBUTE_UNUSED,
			arelent *reloc_entry,
			asymbol *symbol ATTRIBUTE_UNUSED,
			void *data ATTRIBUTE_UNUSED,
			asection *input_section,
			bfd *output_bfd,
			char **error_message ATTRIBUTE_UNUSED)
{
  if (output_bfd != NULL)
    reloc_entry->address += input_section->output_offset;
  return bfd_reloc_ok;
}

static bool jrisc_jaguar_object_link_p (struct bfd_link_info *);
static int jrisc_ovl_redirect (struct bfd_link_info *, bfd *, asection *,
			       bfd_byte *, const Elf_Internal_Rela *,
			       bfd_vma *);

static int
jrisc_elf_relocate_section (bfd *output_bfd,
			    struct bfd_link_info *info,
			    bfd *input_bfd,
			    asection *input_section,
			    bfd_byte *contents,
			    Elf_Internal_Rela *relocs,
			    Elf_Internal_Sym *local_syms,
			    asection **local_sections)
{
  Elf_Internal_Shdr *symtab_hdr = &elf_tdata (input_bfd)->symtab_hdr;
  struct elf_link_hash_entry **sym_hashes = elf_sym_hashes (input_bfd);
  Elf_Internal_Rela *rel;
  Elf_Internal_Rela *relend = relocs + input_section->reloc_count;

  for (rel = relocs; rel < relend; rel++)
    {
      reloc_howto_type *howto;
      unsigned long r_symndx;
      Elf_Internal_Sym *sym = NULL;
      asection *sec = NULL;
      struct elf_link_hash_entry *h = NULL;
      bfd_vma relocation, addend;
      bfd_reloc_status_type r;
      const char *name;
      unsigned int r_type;

      r_type = ELF32_R_TYPE (rel->r_info);
      r_symndx = ELF32_R_SYM (rel->r_info);
      if (r_type >= (unsigned int) R_JRISC_max)
	{
	  bfd_set_error (bfd_error_bad_value);
	  return false;
	}
      howto = jrisc_elf_howto_table + r_type;

      if (r_symndx < symtab_hdr->sh_info)
	{
	  sym = local_syms + r_symndx;
	  sec = local_sections[r_symndx];
	  relocation = _bfd_elf_rela_local_sym (output_bfd, sym, &sec, rel);

	  name = bfd_elf_string_from_elf_section
	    (input_bfd, symtab_hdr->sh_link, sym->st_name);
	  name = name == NULL || *name == 0 ? bfd_section_name (sec) : name;
	}
      else
	{
	  bool unresolved_reloc, warned, ignored;

	  RELOC_FOR_GLOBAL_SYMBOL (info, input_bfd, input_section, rel,
				   r_symndx, symtab_hdr, sym_hashes,
				   h, sec, relocation,
				   unresolved_reloc, warned, ignored);

	  name = h->root.root.string;

	  /* With --jaguar-object, the 68000 program or the other core
	     defines undefined symbols, and only a long or a MOVEI can
	     refer to them.  */
	  if ((h->root.type == bfd_link_hash_undefined
	       || h->root.type == bfd_link_hash_undefweak)
	      && !bfd_link_relocatable (info)
	      && jrisc_jaguar_object_link_p (info)
	      && r_type != R_JRISC_NONE
	      && r_type != R_JRISC_32
	      && r_type != R_JRISC_MOVEI32
	      && r_type != R_JRISC_RELAX
	      && r_type != R_JRISC_ALIGN)
	    {
	      _bfd_error_handler
		/* xgettext:c-format */
		(_("%pB(%pA+%#" PRIx64 "): %s relocation against `%s' "
		   "cannot be kept in a 68000 object: the target is not in "
		   "local RAM"),
		 input_bfd, input_section, (uint64_t) rel->r_offset,
		 howto->name, name);
	      bfd_set_error (bfd_error_bad_value);
	      return false;
	    }
	}

      if (sec != NULL && discarded_section (sec))
	RELOC_AGAINST_DISCARDED_SECTION (info, input_bfd, input_section,
					 rel, 1, relend, R_JRISC_NONE,
					 howto, 0, contents);

      if (bfd_link_relocatable (info))
	continue;

      /* References that must go through an overlay stub.  */
      addend = rel->r_addend;
      switch (jrisc_ovl_redirect (info, input_bfd, input_section, contents,
				  rel, &relocation))
	{
	case -1:
	  return false;
	case 1:
	  addend = 0;
	  /* An emitted relocation must say where the reference now
	     leads: to the stub's address, with no symbol.  */
	  if (info->emitrelocations)
	    {
	      rel->r_info = ELF32_R_INFO (0, r_type);
	      rel->r_addend = relocation;
	    }
	  break;
	default:
	  break;
	}

      switch (r_type)
	{
	case R_JRISC_NONE:
	case R_JRISC_RELAX:
	case R_JRISC_ALIGN:
	case R_JRISC_DIFF8:
	case R_JRISC_DIFF16:
	case R_JRISC_DIFF32:
	  r = bfd_reloc_ok;
	  break;

	case R_JRISC_MOVEI32:
	case R_JRISC_JR:
	  if (!bfd_reloc_offset_in_range (howto, input_bfd, input_section,
					  rel->r_offset))
	    {
	      r = bfd_reloc_outofrange;
	      break;
	    }
	  r = jrisc_apply_reloc (input_bfd, r_type,
				 contents + rel->r_offset,
				 (input_section->output_section->vma
				  + input_section->output_offset
				  + rel->r_offset),
				 relocation + addend);
	  break;

	default:
	  r = _bfd_final_link_relocate (howto, input_bfd, input_section,
					contents, rel->r_offset,
					relocation, addend);
	  break;
	}

      if (r != bfd_reloc_ok)
	{
	  const char *msg = NULL;

	  switch (r)
	    {
	    case bfd_reloc_overflow:
	      (*info->callbacks->reloc_overflow)
		(info, (h ? &h->root : NULL), name, howto->name,
		 (bfd_vma) 0, input_bfd, input_section, rel->r_offset);
	      break;

	    case bfd_reloc_undefined:
	      (*info->callbacks->undefined_symbol)
		(info, name, input_bfd, input_section, rel->r_offset, true);
	      break;

	    case bfd_reloc_outofrange:
	      msg = _("internal error: out of range error");
	      break;

	    case bfd_reloc_dangerous:
	      msg = _("jr target is not 16-bit aligned");
	      break;

	    default:
	      msg = _("internal error: unknown error");
	      break;
	    }

	  if (msg)
	    (*info->callbacks->warning) (info, msg, name, input_bfd,
					 input_section, rel->r_offset);
	}
    }

  return true;
}

/* Machine selection via e_flags.  */

static bool
jrisc_elf_object_p (bfd *abfd)
{
  unsigned long mach;

  switch (elf_elfheader (abfd)->e_flags & EF_JRISC_MACH_MASK)
    {
    case EF_JRISC_MACH_DSP:
      mach = bfd_mach_jrisc_dsp;
      break;
    default:
      mach = bfd_mach_jrisc_gpu;
      break;
    }

  return bfd_default_set_arch_mach (abfd, bfd_arch_jrisc, mach);
}

static bool
jrisc_elf_final_write_processing (bfd *abfd)
{
  unsigned long val;

  switch (bfd_get_mach (abfd))
    {
    case bfd_mach_jrisc_dsp:
      val = EF_JRISC_MACH_DSP;
      break;
    default:
      val = EF_JRISC_MACH_GPU;
      break;
    }

  elf_elfheader (abfd)->e_flags &= ~EF_JRISC_MACH_MASK;
  elf_elfheader (abfd)->e_flags |= val;
  return _bfd_elf_final_write_processing (abfd);
}

static bool
jrisc_elf_merge_private_bfd_data (bfd *ibfd, struct bfd_link_info *info)
{
  bfd *obfd = info->output_bfd;
  flagword in_flags, out_flags;

  if (bfd_get_flavour (ibfd) != bfd_target_elf_flavour
      || bfd_get_flavour (obfd) != bfd_target_elf_flavour)
    return true;

  in_flags = elf_elfheader (ibfd)->e_flags;
  out_flags = elf_elfheader (obfd)->e_flags;

  if (!elf_flags_init (obfd))
    {
      elf_flags_init (obfd) = true;
      elf_elfheader (obfd)->e_flags = in_flags;
      return bfd_set_arch_mach (obfd, bfd_get_arch (ibfd),
				bfd_get_mach (ibfd));
    }

  if ((in_flags & EF_JRISC_MACH_MASK) != (out_flags & EF_JRISC_MACH_MASK))
    {
      _bfd_error_handler
	/* xgettext:c-format */
	(_("%pB: cannot link %s code with %s code"), ibfd,
	 (in_flags & EF_JRISC_MACH_MASK) == EF_JRISC_MACH_DSP
	 ? "JERRY (DSP)" : "TOM (GPU)",
	 (out_flags & EF_JRISC_MACH_MASK) == EF_JRISC_MACH_DSP
	 ? "JERRY (DSP)" : "TOM (GPU)");
      bfd_set_error (bfd_error_bad_value);
      return false;
    }

  return true;
}

static bool
jrisc_elf_print_private_bfd_data (bfd *abfd, void *ptr)
{
  FILE *file = (FILE *) ptr;
  flagword flags;

  BFD_ASSERT (abfd != NULL && ptr != NULL);
  _bfd_elf_print_private_bfd_data (abfd, ptr);

  flags = elf_elfheader (abfd)->e_flags;
  fprintf (file, _("private flags = 0x%lx:"), (unsigned long) flags);
  switch (flags & EF_JRISC_MACH_MASK)
    {
    case EF_JRISC_MACH_GPU:
      fprintf (file, " [TOM (GPU)]");
      break;
    case EF_JRISC_MACH_DSP:
      fprintf (file, " [JERRY (DSP)]");
      break;
    default:
      fprintf (file, " [unknown core]");
      break;
    }
  fputc ('\n', file);
  return true;
}

/* Linker relaxation.

   With -mrelax the assembler expands a "jr cc,sym" whose target it
   cannot prove to be in range into

	movei	#sym,r28	; R_JRISC_RELAX + R_JRISC_MOVEI32
	jump	cc,(r28)

   and here such sequences are turned back into a single "jr" when the
   target is in the same output section and close enough, deleting 6
   bytes.

   Deleting bytes is only safe if every address after the deletion
   moves back by exactly the same amount; then no distance can grow and
   no "jr" already in range can be pushed out of range.  Alignment
   padding would absorb part of the shift, so a sequence is left alone
   when anything after it in the output section needs more than 2-byte
   alignment: an R_JRISC_ALIGN reloc (emitted by gas for .align in code
   under -mrelax) or an input section aligned to more than 2 bytes.  */

#define JRISC_RELAX_DELETE	6

static Elf_Internal_Sym *
jrisc_local_syms (bfd *abfd)
{
  Elf_Internal_Shdr *symtab_hdr = &elf_tdata (abfd)->symtab_hdr;

  if (symtab_hdr->sh_info == 0)
    return NULL;
  if (symtab_hdr->contents == NULL)
    symtab_hdr->contents
      = (unsigned char *) bfd_elf_get_elf_syms (abfd, symtab_hdr,
						symtab_hdr->sh_info, 0,
						NULL, NULL, NULL);
  return (Elf_Internal_Sym *) symtab_hdr->contents;
}

static bfd_byte *
jrisc_section_contents (bfd *abfd, asection *sec)
{
  bfd_byte *contents = elf_section_data (sec)->this_hdr.contents;

  if (contents == NULL)
    {
      if (!bfd_malloc_and_get_section (abfd, sec, &contents))
	return NULL;
      elf_section_data (sec)->this_hdr.contents = contents;
    }
  return contents;
}

/* Does SEC have an R_JRISC_ALIGN at or after OFFSET that deleting
   JRISC_RELAX_DELETE bytes would break?  */

static bool
jrisc_has_align_after (bfd *abfd, asection *sec, bfd_vma offset)
{
  Elf_Internal_Rela *irel, *irelend;

  if (sec->reloc_count == 0 || (sec->flags & SEC_RELOC) == 0)
    return false;

  irel = elf_section_data (sec)->relocs;
  if (irel == NULL)
    irel = _bfd_elf_link_read_relocs (abfd, sec, NULL, NULL, true);
  if (irel == NULL)
    return true;

  for (irelend = irel + sec->reloc_count; irel < irelend; irel++)
    if (ELF32_R_TYPE (irel->r_info) == R_JRISC_ALIGN
	&& irel->r_offset >= offset
	&& (irel->r_addend >= 31
	    || (JRISC_RELAX_DELETE % ((bfd_vma) 1 << irel->r_addend)) != 0))
      return true;

  return false;
}

/* Is it safe to delete bytes at OFFSET in SEC (see above)?  */

static bool
jrisc_relax_shift_is_uniform (struct bfd_link_info *info, bfd *abfd,
			      asection *sec, bfd_vma offset)
{
  asection *osec = sec->output_section;
  bfd *ibfd;

  if (jrisc_has_align_after (abfd, sec, offset))
    return false;

  for (ibfd = info->input_bfds; ibfd != NULL; ibfd = ibfd->link.next)
    {
      asection *s;

      for (s = ibfd->sections; s != NULL; s = s->next)
	{
	  if (s == sec
	      || s->output_section != osec
	      || s->output_offset < sec->output_offset
	      || (s->output_offset == sec->output_offset && s->size == 0))
	    continue;
	  if (s->alignment_power > 1)
	    return false;
	  if (bfd_get_flavour (ibfd) != bfd_target_elf_flavour
	      || elf_elfheader (ibfd)->e_machine != EM_JRISC)
	    return false;
	  if (jrisc_has_align_after (ibfd, s, 0))
	    return false;
	}
    }

  return true;
}

/* Fix up every reloc in ABFD whose symbol (+ addend) lies in SEC, for
   COUNT bytes deleted at ADDR.  */

static bfd_vma
jrisc_relax_newpos (bfd_vma off, bfd_vma addr, int count, bfd_vma size)
{
  if (off >= addr + count && off <= size)
    return off - count;
  return off;
}

static bool
jrisc_relax_adjust_relocs (bfd *abfd, asection *sec, bfd_vma addr,
			   int count, bfd_vma size)
{
  Elf_Internal_Shdr *symtab_hdr = &elf_tdata (abfd)->symtab_hdr;
  Elf_Internal_Sym *isymbuf = jrisc_local_syms (abfd);
  unsigned int sec_shndx = _bfd_elf_section_from_bfd_section (abfd, sec);
  asection *isec;

  for (isec = abfd->sections; isec != NULL; isec = isec->next)
    {
      Elf_Internal_Rela *irel, *irelend;

      if (isec->reloc_count == 0 || (isec->flags & SEC_RELOC) == 0)
	continue;

      irel = elf_section_data (isec)->relocs;
      if (irel == NULL)
	irel = _bfd_elf_link_read_relocs (abfd, isec, NULL, NULL, true);
      if (irel == NULL)
	return false;

      for (irelend = irel + isec->reloc_count; irel < irelend; irel++)
	{
	  unsigned long r_symndx = ELF32_R_SYM (irel->r_info);
	  unsigned int r_type = ELF32_R_TYPE (irel->r_info);
	  bfd_vma symval, target, new_symval, new_target;

	  if (r_type == R_JRISC_NONE || r_type == R_JRISC_ALIGN)
	    continue;

	  if (r_symndx < symtab_hdr->sh_info)
	    {
	      Elf_Internal_Sym *isym;

	      if (isymbuf == NULL)
		return false;
	      isym = isymbuf + r_symndx;
	      if (isym->st_shndx != sec_shndx)
		continue;
	      symval = isym->st_value;
	    }
	  else
	    {
	      struct elf_link_hash_entry *h;

	      h = elf_sym_hashes (abfd)[r_symndx - symtab_hdr->sh_info];
	      while (h->root.type == bfd_link_hash_indirect
		     || h->root.type == bfd_link_hash_warning)
		h = (struct elf_link_hash_entry *) h->root.u.i.link;
	      if ((h->root.type != bfd_link_hash_defined
		   && h->root.type != bfd_link_hash_defweak)
		  || h->root.u.def.section != sec)
		continue;
	      symval = h->root.u.def.value;
	    }

	  /* Symbols are moved separately; keep (symbol + addend) pointing
	     at the same byte.  */
	  target = symval + irel->r_addend;
	  new_symval = jrisc_relax_newpos (symval, addr, count, size);
	  new_target = jrisc_relax_newpos (target, addr, count, size);
	  irel->r_addend = new_target - new_symval;

	  if (r_type == R_JRISC_DIFF8
	      || r_type == R_JRISC_DIFF16
	      || r_type == R_JRISC_DIFF32)
	    {
	      /* The contents hold TARGET - OTHER; move both ends.  */
	      bfd_byte *contents = jrisc_section_contents (abfd, isec);
	      bfd_byte *where;
	      bfd_signed_vma diff;
	      bfd_vma other;

	      if (contents == NULL)
		return false;
	      where = contents + irel->r_offset;

	      if (r_type == R_JRISC_DIFF8)
		diff = (signed char) bfd_get_8 (abfd, where);
	      else if (r_type == R_JRISC_DIFF16)
		diff = bfd_get_signed_16 (abfd, where);
	      else
		diff = bfd_get_signed_32 (abfd, where);

	      other = target - diff;
	      diff = new_target - jrisc_relax_newpos (other, addr, count, size);

	      if (r_type == R_JRISC_DIFF8)
		bfd_put_8 (abfd, diff, where);
	      else if (r_type == R_JRISC_DIFF16)
		bfd_put_16 (abfd, diff, where);
	      else
		bfd_put_32 (abfd, diff, where);
	    }
	}
    }

  return true;
}

/* Delete COUNT bytes at ADDR in SEC, which must be safe to shrink.  */

static bool
jrisc_relax_delete_bytes (struct bfd_link_info *link_info, bfd *abfd,
			  asection *sec, bfd_vma addr, int count)
{
  Elf_Internal_Shdr *symtab_hdr = &elf_tdata (abfd)->symtab_hdr;
  unsigned int sec_shndx = _bfd_elf_section_from_bfd_section (abfd, sec);
  bfd_byte *contents = elf_section_data (sec)->this_hdr.contents;
  bfd_vma size = sec->size;
  Elf_Internal_Rela *irel, *irelend;
  Elf_Internal_Sym *isym, *isymend;
  struct elf_link_hash_entry **sym_hashes, **end_hashes, **start_hashes;

  /* Reloc addends and diffs are computed from the old symbol values,
     so do them first.  */
  if (!jrisc_relax_adjust_relocs (abfd, sec, addr, count, size))
    return false;

  memmove (contents + addr, contents + addr + count,
	   (size_t) (size - addr - count));
  sec->size -= count;

  irel = elf_section_data (sec)->relocs;
  irelend = irel + sec->reloc_count;
  for (; irel < irelend; irel++)
    if (irel->r_offset >= addr + count)
      irel->r_offset -= count;

  /* Local symbols.  */
  isym = (Elf_Internal_Sym *) symtab_hdr->contents;
  if (isym != NULL)
    for (isymend = isym + symtab_hdr->sh_info; isym < isymend; isym++)
      if (isym->st_shndx == sec_shndx)
	{
	  bfd_vma start = isym->st_value;
	  bfd_vma end = start + isym->st_size;

	  isym->st_value = jrisc_relax_newpos (start, addr, count, size);
	  if (isym->st_size != 0)
	    isym->st_size = (jrisc_relax_newpos (end, addr, count, size)
			     - isym->st_value);
	}

  /* Global symbols.  */
  sym_hashes = start_hashes = elf_sym_hashes (abfd);
  end_hashes = sym_hashes + (symtab_hdr->sh_size / sizeof (Elf32_External_Sym)
			     - symtab_hdr->sh_info);
  for (; sym_hashes < end_hashes; sym_hashes++)
    {
      struct elf_link_hash_entry *h = *sym_hashes;

      /* With --wrap the same entry can appear twice.  */
      if (link_info->wrap_hash != NULL)
	{
	  struct elf_link_hash_entry **p;

	  for (p = start_hashes; p < sym_hashes; p++)
	    if (*p == h)
	      break;
	  if (p < sym_hashes)
	    continue;
	}

      if ((h->root.type == bfd_link_hash_defined
	   || h->root.type == bfd_link_hash_defweak)
	  && h->root.u.def.section == sec)
	{
	  bfd_vma start = h->root.u.def.value;
	  bfd_vma end = start + h->size;

	  h->root.u.def.value = jrisc_relax_newpos (start, addr, count, size);
	  if (h->size != 0)
	    h->size = (jrisc_relax_newpos (end, addr, count, size)
		       - h->root.u.def.value);
	}
    }

  return true;
}

/* Find the output address that the MOVEI32 reloc IREL points at, if its
   symbol is defined in the output section OSEC.  */

static bool
jrisc_relax_target (bfd *abfd, Elf_Internal_Rela *irel, asection *osec,
		    bfd_vma *value)
{
  Elf_Internal_Shdr *symtab_hdr = &elf_tdata (abfd)->symtab_hdr;
  unsigned long r_symndx = ELF32_R_SYM (irel->r_info);
  asection *sym_sec;
  bfd_vma symval;

  if (r_symndx < symtab_hdr->sh_info)
    {
      Elf_Internal_Sym *isym = jrisc_local_syms (abfd);

      if (isym == NULL)
	return false;
      isym += r_symndx;
      if (ELF_ST_TYPE (isym->st_info) == STT_GNU_IFUNC)
	return false;
      sym_sec = bfd_section_from_elf_index (abfd, isym->st_shndx);
      symval = isym->st_value;
    }
  else
    {
      struct elf_link_hash_entry *h;

      h = elf_sym_hashes (abfd)[r_symndx - symtab_hdr->sh_info];
      while (h->root.type == bfd_link_hash_indirect
	     || h->root.type == bfd_link_hash_warning)
	h = (struct elf_link_hash_entry *) h->root.u.i.link;
      if (h->root.type != bfd_link_hash_defined)
	return false;
      sym_sec = h->root.u.def.section;
      symval = h->root.u.def.value;
    }

  if (sym_sec == NULL
      || sym_sec->output_section != osec
      || discarded_section (sym_sec))
    return false;

  *value = (sym_sec->output_section->vma + sym_sec->output_offset
	    + symval + irel->r_addend);
  return true;
}

static bool
jrisc_elf_relax_section (bfd *abfd, asection *sec,
			 struct bfd_link_info *link_info, bool *again)
{
  Elf_Internal_Rela *internal_relocs, *irel, *irelend;
  bfd_byte *contents;

  *again = false;

  if (bfd_link_relocatable (link_info)
      || sec->reloc_count == 0
      || (sec->flags & SEC_RELOC) == 0
      || (sec->flags & SEC_HAS_CONTENTS) == 0
      || (sec->flags & SEC_CODE) == 0
      || sec->output_section == NULL)
    return true;

  /* Everything we touch stays cached so that elf_link_input_bfd sees
     the modified copies.  */
  internal_relocs = _bfd_elf_link_read_relocs (abfd, sec, NULL, NULL, true);
  if (internal_relocs == NULL)
    return false;
  elf_section_data (sec)->relocs = internal_relocs;

  contents = jrisc_section_contents (abfd, sec);
  if (contents == NULL)
    return false;
  if (elf_tdata (abfd)->symtab_hdr.sh_info != 0
      && jrisc_local_syms (abfd) == NULL)
    return false;

  irelend = internal_relocs + sec->reloc_count;
  for (irel = internal_relocs; irel < irelend; irel++)
    {
      Elf_Internal_Rela *imovei;
      bfd_vma addr = irel->r_offset;
      bfd_vma pc, target;
      bfd_signed_vma disp;
      unsigned int jump;

      if (ELF32_R_TYPE (irel->r_info) != R_JRISC_RELAX)
	continue;
      if (addr + 8 > sec->size
	  || bfd_get_16 (abfd, contents + addr)
	     != JRISC_INSN (JRISC_OP_MOVEI, 0, JRISC_ASM_TEMP_REGNUM))
	continue;
      jump = bfd_get_16 (abfd, contents + addr + 6);
      if (JRISC_OPCODE (jump) != JRISC_OP_JUMP
	  || JRISC_REG1 (jump) != JRISC_ASM_TEMP_REGNUM)
	continue;

      for (imovei = internal_relocs; imovei < irelend; imovei++)
	if (imovei->r_offset == addr + 2
	    && ELF32_R_TYPE (imovei->r_info) == R_JRISC_MOVEI32)
	  break;
      if (imovei == irelend
	  || !jrisc_relax_target (abfd, imovei, sec->output_section, &target))
	continue;

      /* Where the target ends up once the bytes are gone.  */
      pc = sec->output_section->vma + sec->output_offset + addr;
      if (target > pc && target < pc + 8)
	continue;
      if (target >= pc + 8)
	target -= JRISC_RELAX_DELETE;

      disp = (bfd_signed_vma) target - (bfd_signed_vma) (pc + 2);
      if ((disp & 1) != 0 || disp < -32 || disp > 30)
	continue;

      if (!jrisc_relax_shift_is_uniform (link_info, abfd, sec, addr + 2))
	continue;

      /* Rewrite as "jr cc,target"; the delay slot instruction follows
	 either form.  */
      bfd_put_16 (abfd, JRISC_INSN (JRISC_OP_JR, 0, JRISC_REG2 (jump)),
		  contents + addr);
      imovei->r_offset = addr;
      imovei->r_info = ELF32_R_INFO (ELF32_R_SYM (imovei->r_info),
				     R_JRISC_JR);
      irel->r_info = ELF32_R_INFO (0, R_JRISC_NONE);

      if (!jrisc_relax_delete_bytes (link_info, abfd, sec, addr + 2,
				     JRISC_RELAX_DELETE))
	return false;

      *again = true;
    }

  return true;
}

/* Code overlays (see elf32-jrisc.h).

   The linker builds everything at run time needs:

   - the overlay manager, in the section .ovl.text, added to the
     resident .text;

   - the stubs: with an output section .ovl.stubs in the linker script
     (the default scripts put it in main RAM), one stub per function in
     a section .ovl.stubs added to it, long aligned, so that the jump in
     each stub is too, as it must be to work from main RAM.  Otherwise
     the stubs are in local RAM: those for calls from an overlay in a
     section .ovl.callstubs at the end of that overlay, and the rest
     after the manager in .ovl.text;

   - the overlay tables, in the section .ovl.data, added to .data:

	_novlys:	  number of overlays
	_ovly_table:	  per overlay: vma, size, lma, mapped (GDB's
			  "simple overlay manager" format)
	_ovly_region_of:  per overlay: address of its region descriptor
	_novly_regions:	  number of regions
	_ovly_regions:	  per region: start, end, current overlay (the
			  address of its _ovly_table entry, or 0)

   A stub is

	movei	#(N << 24) | target,r6
	movei	#__ovly_call,r7
	jump	t,(r7)
	nop

   where N is the overlay holding the target, counting from 1, or 0 if
   the target is resident.  __ovly_call loads overlay N into its region
   unless it is there already.  If the return address in r29 is in an
   overlay region, it pushes it and the overlay currently in that region
   on the main RAM stack (r27) and makes the callee return to
   __ovly_return, which pops them, reloads the caller's overlay and
   returns to the caller.  r0-r5, r14-r26 and the local RAM stack are
   left alone, so arguments and return values pass straight through.
   r30 and r31 belong to interrupt handlers and are never touched.

   Stubs are used for
   - calls into an overlay from outside it;
   - every other reference to the start of a function in an overlay
     (function pointers, which must work from anywhere);
   - calls from an overlay to a resident function that makes calls
     itself, and other references to such a function: it could load
     another overlay over its caller.

   A call is "movei #f,r28" followed by "jump cc,(r28)", or a "jr"; any
   other reference to a function is treated as taking its address.  */

#define JRISC_OVL_STUB_SIZE	16

/* The manager pushes its return records on the main RAM stack.  */
#define JRISC_DRAM_SP	JRISC_DRAM_SP_REGNUM

/* Condition codes used by the manager.  */
#define CC_T	0
#define CC_NE	1
#define CC_EQ	2
#define CC_CS	8

struct jrisc_ovl_region
{
  bfd_vma start, end;
};

/* A stub: the function it leads to (a global symbol, or local symbol
   SYMNDX of ABFD) and where it is.  FROM is the overlay whose calls it
   serves, counting from 1, with the stub at the end of that overlay;
   0 means a stub in main RAM (.ovl.stubs) or a resident one (after the
   manager in .ovl.text).  INDEX counts the stubs in the same place.

   A stub is 16 bytes, and stubs in main RAM are long aligned, so the
   jump in each is long aligned too, as it must be there.  */

struct jrisc_ovl_stub
{
  struct elf_link_hash_entry *h;
  bfd *abfd;
  unsigned long symndx;
  asection *sec;
  unsigned int from;
  unsigned int index;
};

/* Whether a section makes calls, cached.  */

struct jrisc_ovl_calls
{
  asection *sec;
  bool calls;
};

struct jrisc_link_hash_table
{
  struct elf_link_hash_table elf;

  struct jrisc_elf_params *params;

  /* The overlays, in address order, and the region each is in.  */
  unsigned int num_overlays;
  asection **ovl_sec;
  unsigned int *ovl_region;

  unsigned int num_regions;
  struct jrisc_ovl_region *region;

  htab_t stubs;
  /* Whether stubs go in main RAM, in DRAM_STUB_SEC, as the linker
     script has an output section .ovl.stubs for them.  */
  bool dram_stubs;
  asection *dram_stub_sec;
  /* Stubs in main RAM or resident ones, and per overlay the stubs at
     its end and the section holding them.  */
  unsigned int num_stubs;
  unsigned int *ovl_num_stubs;
  asection **ovl_stub_sec;
  htab_t calls_cache;

  asection *code_sec;
  asection *tab_sec;

  /* With --jaguar-object: the main-RAM addresses written by the linker
     (see JRISC_JAGUAR_FIXUP_SECTION).  */
  asection *fixup_sec;

  /* The output.  */
  bfd *obfd;
};

#define jrisc_hash_table(info)						\
  (is_elf_hash_table ((info)->hash)					\
   && elf_hash_table_id (elf_hash_table (info)) == JRISC_ELF_DATA	\
   ? (struct jrisc_link_hash_table *) (info)->hash : NULL)

/* Whether INFO is a link with --jaguar-object.  */

static bool
jrisc_jaguar_object_link_p (struct bfd_link_info *info)
{
  struct jrisc_link_hash_table *htab = jrisc_hash_table (info);

  return (htab != NULL && htab->params != NULL
	  && htab->params->jaguar_object);
}

static void
jrisc_elf_link_hash_table_free (bfd *obfd)
{
  struct jrisc_link_hash_table *htab
    = (struct jrisc_link_hash_table *) obfd->link.hash;

  free (htab->ovl_sec);
  free (htab->ovl_region);
  free (htab->region);
  free (htab->ovl_num_stubs);
  free (htab->ovl_stub_sec);
  if (htab->stubs != NULL)
    htab_delete (htab->stubs);
  if (htab->calls_cache != NULL)
    htab_delete (htab->calls_cache);
  _bfd_elf_link_hash_table_free (obfd);
}

static struct bfd_link_hash_table *
jrisc_elf_link_hash_table_create (bfd *abfd)
{
  struct jrisc_link_hash_table *htab;

  htab = bfd_zmalloc (sizeof (*htab));
  if (htab == NULL)
    return NULL;
  if (!_bfd_elf_link_hash_table_init (&htab->elf, abfd,
				      _bfd_elf_link_hash_newfunc,
				      sizeof (struct elf_link_hash_entry)))
    {
      free (htab);
      return NULL;
    }
  htab->elf.root.hash_table_free = jrisc_elf_link_hash_table_free;
  htab->obfd = abfd;
  return &htab->elf.root;
}

bool
jrisc_elf_overlay_link_p (struct bfd_link_info *info)
{
  return jrisc_hash_table (info) != NULL;
}

void
jrisc_elf_setup (struct bfd_link_info *info, struct jrisc_elf_params *params)
{
  struct jrisc_link_hash_table *htab = jrisc_hash_table (info);

  if (htab != NULL)
    htab->params = params;
}

static int
jrisc_ovl_sort_by_vma (const void *a, const void *b)
{
  const asection *s1 = *(const asection *const *) a;
  const asection *s2 = *(const asection *const *) b;

  if (s1->vma != s2->vma)
    return s1->vma < s2->vma ? -1 : 1;
  return s1->index < s2->index ? -1 : s1->index > s2->index;
}

/* Find the overlays.  Their layout is only checked once it is FINAL:
   the alignment and size of overlays are adjusted after the linker
   first finds them.  */

static int
jrisc_ovl_find (struct bfd_link_info *info, bool final)
{
  struct jrisc_link_hash_table *htab = jrisc_hash_table (info);
  asection **alloc_sec, *s;
  unsigned int i, j, k, n;

  if (htab == NULL)
    return 1;

  free (htab->ovl_sec);
  free (htab->ovl_region);
  free (htab->region);
  htab->ovl_sec = NULL;
  htab->ovl_region = NULL;
  htab->region = NULL;
  htab->num_overlays = 0;
  htab->num_regions = 0;

  n = info->output_bfd->section_count;
  if (n == 0)
    return 1;
  alloc_sec = bfd_malloc (n * sizeof (*alloc_sec));
  htab->ovl_sec = bfd_malloc (n * sizeof (*htab->ovl_sec));
  htab->ovl_region = bfd_malloc (n * sizeof (*htab->ovl_region));
  htab->region = bfd_malloc (n * sizeof (*htab->region));
  if (alloc_sec == NULL || htab->ovl_sec == NULL
      || htab->ovl_region == NULL || htab->region == NULL)
    {
      free (alloc_sec);
      return 0;
    }

  for (n = 0, s = info->output_bfd->sections; s != NULL; s = s->next)
    if ((s->flags & (SEC_ALLOC | SEC_LOAD)) == (SEC_ALLOC | SEC_LOAD)
	&& (s->flags & SEC_THREAD_LOCAL) == 0
	&& s->size != 0)
      alloc_sec[n++] = s;
  qsort (alloc_sec, n, sizeof (*alloc_sec), jrisc_ovl_sort_by_vma);

  /* Loaded sections whose run addresses overlap form a region, if none
     of them is loaded where it runs; anything else is a mistake that
     the linker reports elsewhere.  A section on its own that runs
     somewhere other than where it is loaded is not an overlay: that is
     how code is normally copied into local RAM.  */
  for (i = 0; i < n; i = j)
    {
      bfd_vma end = alloc_sec[i]->vma + alloc_sec[i]->size;

      for (j = i + 1; j < n && alloc_sec[j]->vma < end; j++)
	if (alloc_sec[j]->vma + alloc_sec[j]->size > end)
	  end = alloc_sec[j]->vma + alloc_sec[j]->size;

      if (j == i + 1)
	continue;
      for (k = i; k < j; k++)
	if (alloc_sec[k]->lma == alloc_sec[k]->vma)
	  break;
      if (k < j)
	continue;

      for (k = i; k < j; k++)
	{
	  htab->ovl_sec[htab->num_overlays] = alloc_sec[k];
	  htab->ovl_region[htab->num_overlays] = htab->num_regions;
	  htab->num_overlays++;
	}
      htab->region[htab->num_regions].start = alloc_sec[i]->vma;
      htab->region[htab->num_regions].end = end;
      htab->num_regions++;
    }
  free (alloc_sec);

  /* The manager copies whole longs from where an overlay is loaded,
     which must survive other overlays being loaded.  */
  for (i = 0; final && i < htab->num_overlays; i++)
    {
      s = htab->ovl_sec[i];
      if (((s->vma | s->lma) & 3) != 0)
	{
	  /* xgettext:c-format */
	  _bfd_error_handler (_("overlay section %pA is not 4-byte aligned"),
			      s);
	  bfd_set_error (bfd_error_bad_value);
	  return 0;
	}
      for (k = 0; k < htab->num_regions; k++)
	if (s->lma < htab->region[k].end
	    && s->lma + s->size > htab->region[k].start)
	  {
	    /* xgettext:c-format */
	    _bfd_error_handler (_("overlay section %pA is loaded at 0x%"
				  PRIx64 ", inside an overlay region"),
				s, (uint64_t) s->lma);
	    bfd_set_error (bfd_error_bad_value);
	    return 0;
	  }
    }

  return htab->num_overlays != 0 ? 2 : 1;
}

int
jrisc_elf_find_overlays (struct bfd_link_info *info)
{
  return jrisc_ovl_find (info, false);
}

/* The overlay number of output section OSEC, counting from 1, or 0 if
   it is not an overlay.  */

static unsigned int
jrisc_ovl_number (const struct jrisc_link_hash_table *htab, asection *osec)
{
  unsigned int i;

  for (i = 0; i < htab->num_overlays; i++)
    if (htab->ovl_sec[i] == osec)
      return i + 1;
  return 0;
}

bool
jrisc_elf_overlay_section_p (struct bfd_link_info *info, asection *osec)
{
  struct jrisc_link_hash_table *htab = jrisc_hash_table (info);

  return htab != NULL && jrisc_ovl_number (htab, osec) != 0;
}

static hashval_t
jrisc_ovl_stub_hash (const void *p)
{
  const struct jrisc_ovl_stub *e = p;

  return (htab_hash_pointer (e->h != NULL ? (void *) e->h : (void *) e->abfd)
	  ^ (hashval_t) e->symndx ^ ((hashval_t) e->from << 20));
}

static int
jrisc_ovl_stub_eq (const void *p1, const void *p2)
{
  const struct jrisc_ovl_stub *e1 = p1, *e2 = p2;

  return (e1->h == e2->h && e1->abfd == e2->abfd && e1->symndx == e2->symndx
	  && e1->from == e2->from);
}

static hashval_t
jrisc_ovl_calls_hash (const void *p)
{
  return htab_hash_pointer (((const struct jrisc_ovl_calls *) p)->sec);
}

static int
jrisc_ovl_calls_eq (const void *p1, const void *p2)
{
  return (((const struct jrisc_ovl_calls *) p1)->sec
	  == ((const struct jrisc_ovl_calls *) p2)->sec);
}

/* Is REL in SEC (whose contents are CONTENTS, or NULL if not read yet)
   part of a call?  */

static bool
jrisc_ovl_call_p (bfd *abfd, asection *sec, bfd_byte **contents,
		  const Elf_Internal_Rela *rel)
{
  bfd_vma off = rel->r_offset;
  unsigned int jump;

  if (ELF32_R_TYPE (rel->r_info) == R_JRISC_JR)
    return true;
  if (ELF32_R_TYPE (rel->r_info) != R_JRISC_MOVEI32
      || (sec->flags & SEC_CODE) == 0
      || off < 2
      || off + 6 > sec->size)
    return false;
  if (*contents == NULL)
    {
      *contents = jrisc_section_contents (abfd, sec);
      if (*contents == NULL)
	return false;
    }
  if (bfd_get_16 (abfd, *contents + off - 2)
      != JRISC_INSN (JRISC_OP_MOVEI, 0, JRISC_ASM_TEMP_REGNUM))
    return false;
  jump = bfd_get_16 (abfd, *contents + off + 4);
  return (JRISC_OPCODE (jump) == JRISC_OP_JUMP
	  && JRISC_REG1 (jump) == JRISC_ASM_TEMP_REGNUM);
}

/* If REL in IBFD refers to the start of a function, set up KEY to
   identify that function.  A call can lead to any symbol in code; for
   any other reference the symbol must be typed as a function, so that
   switch tables and the like are left alone.  */

static bool
jrisc_ovl_reloc_target (bfd *ibfd, const Elf_Internal_Rela *rel,
			bool is_call, struct jrisc_ovl_stub *key)
{
  Elf_Internal_Shdr *symtab_hdr = &elf_tdata (ibfd)->symtab_hdr;
  unsigned long r_symndx = ELF32_R_SYM (rel->r_info);
  asection *sec;

  memset (key, 0, sizeof (*key));
  if (r_symndx == STN_UNDEF)
    return false;

  if (r_symndx < symtab_hdr->sh_info)
    {
      Elf_Internal_Sym *locals = jrisc_local_syms (ibfd);
      Elf_Internal_Sym *isym;
      unsigned long i;
      int type;

      if (locals == NULL)
	return false;
      isym = locals + r_symndx;
      type = ELF_ST_TYPE (isym->st_info);
      if (type == STT_SECTION)
	{
	  /* Look for a symbol where the reloc points.  */
	  for (i = 1; i < symtab_hdr->sh_info; i++)
	    if (locals[i].st_shndx == isym->st_shndx
		&& locals[i].st_value == (bfd_vma) rel->r_addend
		&& (ELF_ST_TYPE (locals[i].st_info) == STT_FUNC
		    || (is_call
			&& ELF_ST_TYPE (locals[i].st_info) == STT_NOTYPE)))
	      break;
	  if (i == symtab_hdr->sh_info)
	    return false;
	  r_symndx = i;
	}
      else if (rel->r_addend != 0
	       || !(type == STT_FUNC || (is_call && type == STT_NOTYPE)))
	return false;

      sec = bfd_section_from_elf_index (ibfd, locals[r_symndx].st_shndx);
      key->abfd = ibfd;
      key->symndx = r_symndx;
    }
  else
    {
      struct elf_link_hash_entry *h;

      h = elf_sym_hashes (ibfd)[r_symndx - symtab_hdr->sh_info];
      while (h->root.type == bfd_link_hash_indirect
	     || h->root.type == bfd_link_hash_warning)
	h = (struct elf_link_hash_entry *) h->root.u.i.link;
      if ((h->root.type != bfd_link_hash_defined
	   && h->root.type != bfd_link_hash_defweak)
	  || rel->r_addend != 0
	  || !(h->type == STT_FUNC || (is_call && h->type == STT_NOTYPE)))
	return false;
      sec = h->root.u.def.section;
      key->h = h;
    }

  if (sec == NULL
      || sec->output_section == NULL
      || discarded_section (sec)
      || (sec->flags & SEC_CODE) == 0)
    return false;
  key->sec = sec;
  return true;
}

/* Does the resident code section SEC make calls or jump elsewhere?  If
   in doubt, say yes.  */

static bool
jrisc_ovl_section_calls_p (struct jrisc_link_hash_table *htab, asection *sec)
{
  struct jrisc_ovl_calls key, *e;
  void **slot;
  bfd_byte *contents;
  bfd_vma off;
  bool calls = false;

  if (sec == htab->code_sec)
    return false;

  key.sec = sec;
  slot = htab_find_slot (htab->calls_cache, &key, INSERT);
  if (slot == NULL)
    return true;
  if (*slot != NULL)
    return ((struct jrisc_ovl_calls *) *slot)->calls;

  /* A "jr" with a reloc could go anywhere.  */
  if ((sec->flags & SEC_RELOC) != 0 && sec->reloc_count != 0)
    {
      Elf_Internal_Rela *relocs, *rel;

      relocs = _bfd_elf_link_read_relocs (sec->owner, sec, NULL, NULL, true);
      if (relocs == NULL)
	calls = true;
      else
	for (rel = relocs; rel < relocs + sec->reloc_count; rel++)
	  if (ELF32_R_TYPE (rel->r_info) == R_JRISC_JR)
	    calls = true;
    }

  /* Calls set up a return address with "move pc,rn"; jumps through any
     register but r29 could be tail calls.  */
  if (!calls && (sec->flags & SEC_HAS_CONTENTS) != 0)
    {
      contents = jrisc_section_contents (sec->owner, sec);
      if (contents == NULL)
	calls = true;
      else
	for (off = 0; off + 2 <= sec->size; off += 2)
	  {
	    unsigned int insn = bfd_get_16 (sec->owner, contents + off);

	    if (JRISC_OPCODE (insn) == JRISC_OP_MOVE_PC
		|| (JRISC_OPCODE (insn) == JRISC_OP_JUMP
		    && JRISC_REG1 (insn) != JRISC_LR_REGNUM))
	      {
		calls = true;
		break;
	      }
	  }
    }

  e = bfd_malloc (sizeof (*e));
  if (e == NULL)
    return true;
  e->sec = sec;
  e->calls = calls;
  *slot = e;
  return calls;
}

/* Does REL in SEC of IBFD need a stub?  If so, set up KEY.  With stubs
   in main RAM, every function has one stub.  Otherwise a call from an
   overlay uses a stub at the end of that overlay, which is there
   whenever the call is made; anything else, including taking the
   address of a function (which must work from anywhere), uses a
   resident stub.  */

static bool
jrisc_ovl_needs_stub (struct jrisc_link_hash_table *htab, bfd *ibfd,
		      asection *sec, bfd_byte **contents,
		      const Elf_Internal_Rela *rel, struct jrisc_ovl_stub *key)
{
  unsigned int type = ELF32_R_TYPE (rel->r_info);
  unsigned int from, to;
  bool is_call;

  if (type != R_JRISC_MOVEI32 && type != R_JRISC_32 && type != R_JRISC_JR)
    return false;
  if ((sec->flags & SEC_ALLOC) == 0
      || (sec->flags & SEC_DEBUGGING) != 0
      || sec->output_section == NULL
      || startswith (sec->output_section->name, ".eh_frame")
      || sec == htab->code_sec
      || sec == htab->tab_sec)
    return false;

  is_call = jrisc_ovl_call_p (ibfd, sec, contents, rel);
  if (!jrisc_ovl_reloc_target (ibfd, rel, is_call, key))
    return false;

  from = jrisc_ovl_number (htab, sec->output_section);
  to = jrisc_ovl_number (htab, key->sec->output_section);
  key->from = is_call && !htab->dram_stubs ? from : 0;
  if (to != 0)
    return !(is_call && from == to);
  if (is_call && from == 0)
    return false;
  return jrisc_ovl_section_calls_p (htab, key->sec);
}

/* Symbols the linker defines for the overlay manager.  */

static bool
jrisc_ovl_define (struct jrisc_link_hash_table *htab, const char *name,
		  asection *sec, bfd_vma value, int type)
{
  struct elf_link_hash_entry *h;

  h = elf_link_hash_lookup (&htab->elf, name, true, false, false);
  if (h == NULL)
    return false;
  if ((h->root.type == bfd_link_hash_defined
       || h->root.type == bfd_link_hash_defweak)
      && h->root.u.def.section != sec)
    {
      /* xgettext:c-format */
      _bfd_error_handler (_("%s is defined by the linker for overlays "
			    "and must not be defined elsewhere"), name);
      bfd_set_error (bfd_error_bad_value);
      return false;
    }
  h->root.type = bfd_link_hash_defined;
  h->root.u.def.section = sec;
  h->root.u.def.value = value;
  h->type = type;
  h->def_regular = 1;
  h->ref_regular = 1;
  h->ref_regular_nonweak = 1;
  h->non_elf = 0;
  return true;
}

/* The overlay manager, assembled by hand.  It is built twice: first to
   find where the labels are and then for real.  */

enum
{
  OVL_L_SCAN, OVL_L_NEXT, OVL_L_PUSH, OVL_L_LOAD, OVL_L_GO,
  OVL_L_RETURN_SYM, OVL_L_RETURN,
  OVL_L_ENSURE, OVL_L_EVICT, OVL_L_COPY, OVL_L_LOOP, OVL_L_DONE,
  OVL_L_EVENT, OVL_L_MAX
};

/* The MOVEIs of the overlay manager that load main-RAM addresses.  */
#define OVL_NUM_FIXUPS 4

struct jrisc_ovl_asm
{
  bfd *abfd;
  bfd_byte *buf;		/* NULL when only sizing.  */
  unsigned int pos;
  unsigned int label[OVL_L_MAX];
  bool bad_branch;
  /* Where those MOVEIs keep their constant, and an address in the
     same section as the constant's target.  */
  unsigned int num_fixups;
  unsigned int fixup_pos[OVL_NUM_FIXUPS];
  bfd_vma fixup_anchor[OVL_NUM_FIXUPS];
};

static void
ovl_emit (struct jrisc_ovl_asm *a, unsigned int insn)
{
  if (a->buf != NULL)
    bfd_put_16 (a->abfd, insn & 0xffff, a->buf + a->pos);
  a->pos += 2;
}

#define OVL_I(a, op, r1, r2) ovl_emit (a, JRISC_INSN (op, r1, r2))

static void
ovl_movei (struct jrisc_ovl_asm *a, bfd_vma value, unsigned int reg)
{
  OVL_I (a, JRISC_OP_MOVEI, 0, reg);
  ovl_emit (a, value & 0xffff);
  ovl_emit (a, (value >> 16) & 0xffff);
}

/* A MOVEI of the main-RAM address VALUE, whose target is in the same
   section as ANCHOR.  */

static void
ovl_movei_dram (struct jrisc_ovl_asm *a, bfd_vma value, bfd_vma anchor,
		unsigned int reg)
{
  BFD_ASSERT (a->num_fixups < OVL_NUM_FIXUPS);
  if (a->num_fixups < OVL_NUM_FIXUPS)
    {
      a->fixup_pos[a->num_fixups] = a->pos + 2;
      a->fixup_anchor[a->num_fixups] = anchor;
      a->num_fixups++;
    }
  ovl_movei (a, value, reg);
}

static void
ovl_jr (struct jrisc_ovl_asm *a, unsigned int cc, int label)
{
  long disp = ((long) a->label[label] - (long) (a->pos + 2)) / 2;

  if (a->buf != NULL && (disp < -16 || disp > 15))
    a->bad_branch = true;
  OVL_I (a, JRISC_OP_JR, disp & 0x1f, cc);
}

#define OVL_LABEL(a, l) ((a)->label[l] = (a)->pos)

/* Opcodes not in opcode/jrisc.h.  */
#define OP_ADD	0
#define OP_ADDQ	2
#define OP_SUB	4
#define OP_SUBQ	6
#define OP_SHLQ	24	/* Field: 32 - count.  */
#define OP_SHRQ	25
#define OP_CMP	30
#define OP_CMPQ	31
#define OP_MOVEQ 35
#define OP_OR	10
#define OP_LOADW 40
#define OP_STOREW 46

/* Store DATA at main RAM address ADDR.  The DSP's long word stores to
   main RAM can write the wrong data (Atari's "Jaguar Hardware Bugs &
   Warnings", JDEV0002, GPU/DSP item 7); its bus is 16 bits wide, and
   its word stores do not fail: store the two halves with STOREW, the
   high half through SCRATCH, which is also used for ADDR + 2.  Changes
   the flags.  As GCC does with -mfix-dsp-stores.  */

static void
ovl_store_dram (struct jrisc_ovl_asm *a, bool dsp, unsigned int addr,
		unsigned int data, unsigned int scratch)
{
  if (!dsp)
    {
      OVL_I (a, JRISC_OP_STORE, addr, data);
      return;
    }
  OVL_I (a, JRISC_OP_MOVE, data, scratch);
  OVL_I (a, OP_SHRQ, 16, scratch);
  OVL_I (a, OP_STOREW, addr, scratch);
  OVL_I (a, JRISC_OP_MOVE, addr, scratch);
  OVL_I (a, OP_ADDQ, 2, scratch);
  OVL_I (a, OP_STOREW, scratch, data);
}

/* Emit the manager at address BASE.  TAB is the address of the tables,
   laid out as described above.  */

static void
jrisc_ovl_emit_manager (struct jrisc_ovl_asm *a, bfd_vma base,
			const struct jrisc_link_hash_table *htab, bfd_vma tab)
{
  unsigned int n = htab->num_overlays;
  bfd_vma ovly_table = tab + 4;
  bfd_vma region_of = ovly_table + 16 * n;
  bfd_vma regions = region_of + 4 * n + 4;
  const unsigned int nop = JRISC_NOP_INSN;
  bool dsp = bfd_get_mach (htab->obfd) == bfd_mach_jrisc_dsp;

  a->pos = 0;
  a->num_fixups = 0;

  /* __ovly_call: r6 = (N << 24) | target, r29 = return address.  */
  OVL_I (a, JRISC_OP_MOVE, 6, 7);
  OVL_I (a, OP_SHRQ, 24, 7);			/* r7 = N */
  OVL_I (a, OP_SHLQ, 32 - 8, 6);
  OVL_I (a, OP_SHRQ, 8, 6);			/* r6 = target */

  /* Is the caller in an overlay region?  */
  ovl_movei_dram (a, regions, regions, 8);
  ovl_movei (a, htab->num_regions, 9);
  OVL_LABEL (a, OVL_L_SCAN);
  OVL_I (a, JRISC_OP_LOAD, 8, 10);		/* start */
  OVL_I (a, JRISC_OP_MOVE, 8, 11);
  OVL_I (a, OP_ADDQ, 4, 11);
  OVL_I (a, JRISC_OP_LOAD, 11, 11);		/* end */
  OVL_I (a, OP_CMP, 10, 29);
  ovl_jr (a, CC_CS, OVL_L_NEXT);		/* r29 < start */
  ovl_emit (a, nop);
  OVL_I (a, OP_CMP, 11, 29);
  ovl_jr (a, CC_CS, OVL_L_PUSH);		/* r29 < end */
  ovl_emit (a, nop);
  OVL_LABEL (a, OVL_L_NEXT);
  OVL_I (a, OP_SUBQ, 1, 9);
  ovl_jr (a, CC_NE, OVL_L_SCAN);
  OVL_I (a, OP_ADDQ, 12, 8);
  if (dsp)
    {
      /* The DSP's push, below, is too long to JR over.  */
      ovl_movei (a, base + a->label[OVL_L_LOAD], 12);
      OVL_I (a, JRISC_OP_JUMP, 12, CC_T);
    }
  else
    ovl_jr (a, CC_T, OVL_L_LOAD);
  ovl_emit (a, nop);

  /* Push the return address and the caller's overlay, and return
     through __ovly_return.  */
  OVL_LABEL (a, OVL_L_PUSH);
  OVL_I (a, OP_ADDQ, 8, 8);
  OVL_I (a, JRISC_OP_LOAD, 8, 10);		/* region's current overlay */
  OVL_I (a, OP_SUBQ, 8, JRISC_DRAM_SP);
  ovl_store_dram (a, dsp, JRISC_DRAM_SP, 29, 12);
  OVL_I (a, JRISC_OP_MOVE, JRISC_DRAM_SP, 11);
  OVL_I (a, OP_ADDQ, 4, 11);
  ovl_store_dram (a, dsp, 11, 10, 12);
  ovl_movei (a, base + a->label[OVL_L_RETURN], 29);

  /* Load overlay N, if any.  */
  OVL_LABEL (a, OVL_L_LOAD);
  OVL_I (a, OP_CMPQ, 0, 7);
  ovl_jr (a, CC_EQ, OVL_L_GO);
  OVL_I (a, OP_SHLQ, 32 - 4, 7);
  ovl_movei_dram (a, ovly_table - 16, ovly_table, 8);
  OVL_I (a, OP_ADD, 8, 7);			/* r7 = &_ovly_table[N - 1] */
  OVL_I (a, JRISC_OP_MOVE_PC, 0, 13);
  ovl_movei (a, base + a->label[OVL_L_ENSURE], 12);
  OVL_I (a, JRISC_OP_JUMP, 12, CC_T);
  OVL_I (a, OP_ADDQ, 12, 13);
  OVL_LABEL (a, OVL_L_GO);
  OVL_I (a, JRISC_OP_JUMP, 6, CC_T);
  ovl_emit (a, nop);

  /* __ovly_return: pop the return address and the caller's overlay,
     and reload that.  r0 and r1 hold the return value.  Callees return
     to the instruction after the symbol: debuggers look up a return
     address less one, which must be in __ovly_return.  */
  OVL_LABEL (a, OVL_L_RETURN_SYM);
  ovl_emit (a, nop);
  OVL_LABEL (a, OVL_L_RETURN);
  OVL_I (a, JRISC_OP_LOAD, JRISC_DRAM_SP, 6);
  OVL_I (a, JRISC_OP_MOVE, JRISC_DRAM_SP, 7);
  OVL_I (a, OP_ADDQ, 4, 7);
  OVL_I (a, JRISC_OP_LOAD, 7, 7);
  OVL_I (a, OP_ADDQ, 8, JRISC_DRAM_SP);
  OVL_I (a, JRISC_OP_MOVE_PC, 0, 13);
  ovl_movei (a, base + a->label[OVL_L_ENSURE], 12);
  OVL_I (a, JRISC_OP_JUMP, 12, CC_T);
  OVL_I (a, OP_ADDQ, 12, 13);
  OVL_I (a, JRISC_OP_JUMP, 6, CC_T);
  ovl_emit (a, nop);

  /* Make sure the overlay whose _ovly_table entry is in r7 is loaded,
     and return to r13.  Uses r8-r12, and on the DSP a word of the
     stack.  */
  OVL_LABEL (a, OVL_L_ENSURE);
  ovl_movei_dram (a, ovly_table, ovly_table, 8);
  OVL_I (a, JRISC_OP_MOVE, 7, 9);
  OVL_I (a, OP_SUB, 8, 9);
  OVL_I (a, OP_SHRQ, 2, 9);
  ovl_movei_dram (a, region_of, region_of, 8);
  OVL_I (a, OP_ADD, 8, 9);
  OVL_I (a, JRISC_OP_LOAD, 9, 10);		/* region descriptor */
  OVL_I (a, OP_ADDQ, 8, 10);			/* r10 = &current */
  OVL_I (a, JRISC_OP_LOAD, 10, 11);
  OVL_I (a, OP_CMP, 7, 11);
  ovl_jr (a, CC_NE, OVL_L_EVICT);
  ovl_emit (a, nop);
  OVL_I (a, JRISC_OP_JUMP, 13, CC_T);		/* already there */
  ovl_emit (a, nop);
  OVL_LABEL (a, OVL_L_EVICT);
  OVL_I (a, OP_CMPQ, 0, 11);
  ovl_jr (a, CC_EQ, OVL_L_COPY);
  OVL_I (a, OP_MOVEQ, 0, 12);
  OVL_I (a, OP_ADDQ, 12, 11);
  ovl_store_dram (a, dsp, 11, 12, 9);		/* old overlay unmapped */
  OVL_LABEL (a, OVL_L_COPY);
  OVL_I (a, JRISC_OP_LOAD, 7, 8);		/* vma */
  OVL_I (a, JRISC_OP_MOVE, 7, 12);
  OVL_I (a, OP_ADDQ, 4, 12);
  OVL_I (a, JRISC_OP_LOAD, 12, 9);		/* size */
  OVL_I (a, OP_ADDQ, 4, 12);
  OVL_I (a, JRISC_OP_LOAD, 12, 11);		/* lma */
  OVL_I (a, OP_CMPQ, 0, 9);
  ovl_jr (a, CC_EQ, OVL_L_DONE);
  ovl_emit (a, nop);
  if (dsp)
    {
      /* The DSP is on the main bus 16 bits wide: read the overlay a
	 word at a time, each LOADW a bus cycle of its own, rather than
	 a long word, whose low half can come back wrong while the GPU
	 is busy on the bus.  r10 is needed after the loop: keep it on
	 the stack.  */
      OVL_I (a, OP_SUBQ, 4, JRISC_SP_REGNUM);
      OVL_I (a, JRISC_OP_STORE, JRISC_SP_REGNUM, 10);
      OVL_LABEL (a, OVL_L_LOOP);
      OVL_I (a, OP_LOADW, 11, 12);
      OVL_I (a, OP_ADDQ, 2, 11);
      OVL_I (a, OP_LOADW, 11, 10);
      OVL_I (a, OP_ADDQ, 2, 11);
      OVL_I (a, OP_SHLQ, 32 - 16, 12);
      OVL_I (a, OP_OR, 10, 12);
      OVL_I (a, OP_SUBQ, 4, 9);
      OVL_I (a, JRISC_OP_STORE, 8, 12);
      ovl_jr (a, CC_NE, OVL_L_LOOP);
      OVL_I (a, OP_ADDQ, 4, 8);
      OVL_I (a, JRISC_OP_LOAD, JRISC_SP_REGNUM, 10);
      OVL_I (a, OP_ADDQ, 4, JRISC_SP_REGNUM);
    }
  else
    {
      OVL_LABEL (a, OVL_L_LOOP);
      OVL_I (a, JRISC_OP_LOAD, 11, 12);
      OVL_I (a, OP_ADDQ, 4, 11);
      OVL_I (a, OP_SUBQ, 4, 9);
      OVL_I (a, JRISC_OP_STORE, 8, 12);
      ovl_jr (a, CC_NE, OVL_L_LOOP);
      OVL_I (a, OP_ADDQ, 4, 8);
    }
  OVL_LABEL (a, OVL_L_DONE);
  ovl_store_dram (a, dsp, 10, 7, 9);		/* current = this one */
  OVL_I (a, OP_MOVEQ, 1, 12);
  OVL_I (a, JRISC_OP_MOVE, 7, 11);
  OVL_I (a, OP_ADDQ, 12, 11);
  ovl_store_dram (a, dsp, 11, 12, 9);		/* mapped */
  /* _ovly_debug_event: GDB stops here to reread _ovly_table.  */
  OVL_LABEL (a, OVL_L_EVENT);
  ovl_emit (a, nop);
  OVL_I (a, JRISC_OP_JUMP, 13, CC_T);
  ovl_emit (a, nop);
}

static unsigned int
jrisc_ovl_manager_size (const struct jrisc_link_hash_table *htab)
{
  struct jrisc_ovl_asm a;

  memset (&a, 0, sizeof (a));
  jrisc_ovl_emit_manager (&a, 0, htab, 0);
  return a.pos;
}

static bfd_size_type
jrisc_ovl_tab_size (const struct jrisc_link_hash_table *htab)
{
  return 4 + 16 * htab->num_overlays + 4 * htab->num_overlays
	 + 4 + 12 * htab->num_regions;
}

bool
jrisc_elf_size_overlay_support (struct bfd_link_info *info)
{
  struct jrisc_link_hash_table *htab = jrisc_hash_table (info);
  bfd *ibfd, *owner = NULL;
  asection *sec;
  flagword flags;
  bfd_vma off;
  unsigned int i, total;

  if (htab == NULL || htab->num_overlays == 0)
    return true;

  htab->dram_stubs = htab->params->have_output_section (".ovl.stubs");
  free (htab->ovl_num_stubs);
  free (htab->ovl_stub_sec);
  htab->ovl_num_stubs = bfd_zmalloc (htab->num_overlays
				     * sizeof (*htab->ovl_num_stubs));
  htab->ovl_stub_sec = bfd_zmalloc (htab->num_overlays
				    * sizeof (*htab->ovl_stub_sec));
  if (htab->ovl_num_stubs == NULL || htab->ovl_stub_sec == NULL)
    return false;

  if (htab->stubs == NULL)
    htab->stubs = htab_try_create (64, jrisc_ovl_stub_hash,
				   jrisc_ovl_stub_eq, free);
  if (htab->calls_cache == NULL)
    htab->calls_cache = htab_try_create (64, jrisc_ovl_calls_hash,
					 jrisc_ovl_calls_eq, free);
  if (htab->stubs == NULL || htab->calls_cache == NULL)
    return false;

  for (ibfd = info->input_bfds; ibfd != NULL; ibfd = ibfd->link.next)
    {
      if (bfd_get_flavour (ibfd) != bfd_target_elf_flavour
	  || elf_object_id (ibfd) != JRISC_ELF_DATA)
	continue;
      if (owner == NULL)
	owner = ibfd;

      for (sec = ibfd->sections; sec != NULL; sec = sec->next)
	{
	  Elf_Internal_Rela *relocs, *rel;
	  bfd_byte *contents = NULL;

	  if ((sec->flags & SEC_RELOC) == 0
	      || sec->reloc_count == 0
	      || (sec->flags & SEC_ALLOC) == 0
	      || sec->output_section == NULL
	      || discarded_section (sec))
	    continue;

	  relocs = _bfd_elf_link_read_relocs (ibfd, sec, NULL, NULL,
					      info->keep_memory);
	  if (relocs == NULL)
	    return false;

	  for (rel = relocs; rel < relocs + sec->reloc_count; rel++)
	    {
	      struct jrisc_ovl_stub key, *e;
	      void **slot;

	      if (!jrisc_ovl_needs_stub (htab, ibfd, sec, &contents, rel,
					 &key))
		continue;
	      slot = htab_find_slot (htab->stubs, &key, INSERT);
	      if (slot == NULL)
		return false;
	      if (*slot != NULL)
		continue;
	      e = bfd_malloc (sizeof (*e));
	      if (e == NULL)
		return false;
	      *e = key;
	      if (key.from == 0)
		e->index = htab->num_stubs++;
	      else
		e->index = htab->ovl_num_stubs[key.from - 1]++;
	      *slot = e;
	    }

	  if (elf_section_data (sec)->relocs != relocs)
	    free (relocs);
	}
    }

  /* Nothing calls the manager.  */
  total = htab->num_stubs;
  for (i = 0; i < htab->num_overlays; i++)
    total += htab->ovl_num_stubs[i];
  if (owner == NULL || total == 0)
    return true;

  flags = (SEC_ALLOC | SEC_LOAD | SEC_CODE | SEC_READONLY
	   | SEC_HAS_CONTENTS | SEC_IN_MEMORY | SEC_KEEP);
  htab->code_sec = bfd_make_section_anyway_with_flags (owner, ".ovl.text",
						       flags);
  flags = (SEC_ALLOC | SEC_LOAD | SEC_DATA
	   | SEC_HAS_CONTENTS | SEC_IN_MEMORY | SEC_KEEP);
  htab->tab_sec = bfd_make_section_anyway_with_flags (owner, ".ovl.data",
						      flags);
  /* Code only needs 2-byte alignment, which leaves relaxation of the
     rest of .text possible.  */
  if (htab->code_sec == NULL
      || htab->tab_sec == NULL
      || !bfd_set_section_alignment (htab->code_sec, 1)
      || !bfd_set_section_alignment (htab->tab_sec, 2))
    return false;

  off = jrisc_ovl_manager_size (htab);
  htab->code_sec->size = off;
  if (!htab->dram_stubs)
    htab->code_sec->size += JRISC_OVL_STUB_SIZE * htab->num_stubs;
  htab->tab_sec->size = jrisc_ovl_tab_size (htab);

  htab->params->place_section (htab->code_sec, ".text");
  htab->params->place_section (htab->tab_sec, ".data");

  if (htab->params->jaguar_object)
    {
      /* The manager's MOVEIs, and per overlay its load address and its
	 region descriptor in the tables.  */
      sec = bfd_make_section_anyway_with_flags
	(owner, JRISC_JAGUAR_FIXUP_SECTION,
	 SEC_HAS_CONTENTS | SEC_IN_MEMORY | SEC_KEEP);
      if (sec == NULL || !bfd_set_section_alignment (sec, 2))
	return false;
      sec->size = 12 * (OVL_NUM_FIXUPS + 2 * htab->num_overlays);
      htab->fixup_sec = sec;
      htab->params->place_section (sec, JRISC_JAGUAR_FIXUP_SECTION);
    }

  flags = (SEC_ALLOC | SEC_LOAD | SEC_CODE | SEC_READONLY
	   | SEC_HAS_CONTENTS | SEC_IN_MEMORY | SEC_KEEP);
  if (htab->dram_stubs && htab->num_stubs != 0)
    {
      sec = bfd_make_section_anyway_with_flags (owner, ".ovl.stubs", flags);
      if (sec == NULL || !bfd_set_section_alignment (sec, 2))
	return false;
      sec->size = JRISC_OVL_STUB_SIZE * htab->num_stubs;
      htab->dram_stub_sec = sec;
      htab->params->place_section (sec, ".ovl.stubs");
    }

  /* The stubs for calls from an overlay go at its end.  */
  for (i = 0; i < htab->num_overlays; i++)
    if (htab->ovl_num_stubs[i] != 0)
      {
	sec = bfd_make_section_anyway_with_flags (owner, ".ovl.callstubs",
						  flags);
	if (sec == NULL || !bfd_set_section_alignment (sec, 1))
	  return false;
	sec->size = JRISC_OVL_STUB_SIZE * htab->ovl_num_stubs[i];
	htab->ovl_stub_sec[i] = sec;
	htab->params->place_section (sec, htab->ovl_sec[i]->name);
      }

  {
    struct jrisc_ovl_asm a;

    memset (&a, 0, sizeof (a));
    jrisc_ovl_emit_manager (&a, 0, htab, 0);
    if (!jrisc_ovl_define (htab, "__ovly_call", htab->code_sec, 0, STT_FUNC)
	|| !jrisc_ovl_define (htab, "__ovly_return", htab->code_sec,
			      a.label[OVL_L_RETURN_SYM], STT_FUNC)
	|| !jrisc_ovl_define (htab, "_ovly_debug_event", htab->code_sec,
			      a.label[OVL_L_EVENT], STT_FUNC))
      return false;
  }
  if (!jrisc_ovl_define (htab, "_novlys", htab->tab_sec, 0, STT_OBJECT)
      || !jrisc_ovl_define (htab, "_ovly_table", htab->tab_sec, 4,
			    STT_OBJECT)
      || !jrisc_ovl_define (htab, "_ovly_region_of", htab->tab_sec,
			    4 + 16 * htab->num_overlays, STT_OBJECT)
      || !jrisc_ovl_define (htab, "_novly_regions", htab->tab_sec,
			    4 + 20 * htab->num_overlays, STT_OBJECT)
      || !jrisc_ovl_define (htab, "_ovly_regions", htab->tab_sec,
			    8 + 20 * htab->num_overlays, STT_OBJECT))
    return false;

  return true;
}

/* The address a stub leads to.  */

static bfd_vma
jrisc_ovl_stub_target (const struct jrisc_ovl_stub *e)
{
  bfd_vma value;

  if (e->h != NULL)
    value = e->h->root.u.def.value;
  else
    value = jrisc_local_syms (e->abfd)[e->symndx].st_value;
  return value + e->sec->output_offset + e->sec->output_section->vma;
}

struct jrisc_ovl_build_info
{
  struct jrisc_link_hash_table *htab;
  bfd_vma stub_base;
  bool ok;
};

static int
jrisc_ovl_build_stub (void **slot, void *data)
{
  struct jrisc_ovl_stub *e = *slot;
  struct jrisc_ovl_build_info *bi = data;
  struct jrisc_link_hash_table *htab = bi->htab;
  struct jrisc_ovl_asm a;
  bfd_vma target = jrisc_ovl_stub_target (e);
  unsigned int n = jrisc_ovl_number (htab, e->sec->output_section);

  if (target > 0xffffff)
    {
      /* xgettext:c-format */
      _bfd_error_handler (_("overlay stub target 0x%" PRIx64
			    " is outside the 24-bit address space"),
			  (uint64_t) target);
      bi->ok = false;
      return 1;
    }

  memset (&a, 0, sizeof (a));
  a.abfd = htab->code_sec->owner;
  if (e->from == 0 && htab->dram_stub_sec != NULL)
    a.buf = htab->dram_stub_sec->contents;
  else if (e->from == 0)
    a.buf = htab->code_sec->contents + bi->stub_base;
  else
    a.buf = htab->ovl_stub_sec[e->from - 1]->contents;
  a.buf += e->index * JRISC_OVL_STUB_SIZE;
  ovl_movei (&a, ((bfd_vma) n << 24) | target, 6);
  ovl_movei (&a, htab->code_sec->output_section->vma
		 + htab->code_sec->output_offset, 7);
  OVL_I (&a, JRISC_OP_JUMP, 7, CC_T);
  ovl_emit (&a, JRISC_NOP_INSN);
  return 1;
}

/* Fill in the overlay manager, stubs and tables, once everything has
   its final address.  */

static bool
jrisc_ovl_build (struct bfd_link_info *info)
{
  struct jrisc_link_hash_table *htab = jrisc_hash_table (info);
  unsigned int num_overlays = htab->num_overlays;
  unsigned int num_regions = htab->num_regions;
  struct jrisc_ovl_build_info bi;
  struct jrisc_ovl_asm a;
  bfd *abfd = htab->tab_sec->owner;
  bfd_byte *p;
  bfd_vma base, tab, regions;
  unsigned int i;

  if (jrisc_ovl_find (info, true) == 0)
    return false;
  if (htab->num_overlays != num_overlays || htab->num_regions != num_regions)
    {
      _bfd_error_handler (_("the overlays changed during the link"));
      bfd_set_error (bfd_error_bad_value);
      return false;
    }

  htab->code_sec->contents = bfd_zalloc (abfd, htab->code_sec->size);
  htab->tab_sec->contents = bfd_zalloc (abfd, htab->tab_sec->size);
  if (htab->code_sec->contents == NULL || htab->tab_sec->contents == NULL)
    return false;
  htab->code_sec->alloced = 1;
  htab->tab_sec->alloced = 1;
  if (htab->dram_stub_sec != NULL)
    {
      asection *ssec = htab->dram_stub_sec;

      if (((ssec->output_section->vma + ssec->output_offset) & 3) != 0)
	{
	  _bfd_error_handler (_("the overlay stubs in main RAM are not "
				"long aligned"));
	  bfd_set_error (bfd_error_bad_value);
	  return false;
	}
      ssec->contents = bfd_zalloc (abfd, ssec->size);
      if (ssec->contents == NULL)
	return false;
      ssec->alloced = 1;
    }
  for (i = 0; i < num_overlays; i++)
    {
      asection *ssec = htab->ovl_stub_sec[i];

      if (ssec == NULL)
	continue;
      if (ssec->output_section != htab->ovl_sec[i])
	{
	  /* xgettext:c-format */
	  _bfd_error_handler (_("the stubs for overlay %pA are not in it"),
			      htab->ovl_sec[i]);
	  bfd_set_error (bfd_error_bad_value);
	  return false;
	}
      ssec->contents = bfd_zalloc (abfd, ssec->size);
      if (ssec->contents == NULL)
	return false;
      ssec->alloced = 1;
    }

  base = htab->code_sec->output_section->vma + htab->code_sec->output_offset;
  tab = htab->tab_sec->output_section->vma + htab->tab_sec->output_offset;

  /* Once to find the labels, once for real.  */
  memset (&a, 0, sizeof (a));
  a.abfd = abfd;
  jrisc_ovl_emit_manager (&a, base, htab, tab);
  a.buf = htab->code_sec->contents;
  jrisc_ovl_emit_manager (&a, base, htab, tab);
  if (a.bad_branch)
    {
      _bfd_error_handler (_("internal error: overlay manager branch out "
			    "of range"));
      bfd_set_error (bfd_error_bad_value);
      return false;
    }

  bi.htab = htab;
  bi.stub_base = a.pos;
  bi.ok = true;
  htab_traverse (htab->stubs, jrisc_ovl_build_stub, &bi);
  if (!bi.ok)
    return false;

  p = htab->tab_sec->contents;
  regions = tab + 8 + 20 * num_overlays;
  bfd_put_32 (abfd, num_overlays, p);
  p += 4;
  for (i = 0; i < num_overlays; i++, p += 16)
    {
      asection *s = htab->ovl_sec[i];

      bfd_put_32 (abfd, s->vma, p);
      bfd_put_32 (abfd, (s->size + 3) & ~(bfd_vma) 3, p + 4);
      bfd_put_32 (abfd, s->lma, p + 8);
      bfd_put_32 (abfd, 0, p + 12);
    }
  for (i = 0; i < num_overlays; i++, p += 4)
    bfd_put_32 (abfd, regions + 12 * htab->ovl_region[i], p);
  bfd_put_32 (abfd, num_regions, p);
  p += 4;
  for (i = 0; i < num_regions; i++, p += 12)
    {
      bfd_put_32 (abfd, htab->region[i].start, p);
      bfd_put_32 (abfd, htab->region[i].end, p + 4);
      bfd_put_32 (abfd, 0, p + 8);
    }

  if (htab->fixup_sec != NULL)
    {
      asection *fsec = htab->fixup_sec;

      if (a.num_fixups != OVL_NUM_FIXUPS)
	{
	  _bfd_error_handler (_("internal error: wrong number of overlay "
				"manager fixups"));
	  bfd_set_error (bfd_error_bad_value);
	  return false;
	}
      fsec->contents = bfd_zalloc (abfd, fsec->size);
      if (fsec->contents == NULL)
	return false;
      fsec->alloced = 1;
      p = fsec->contents;
      for (i = 0; i < OVL_NUM_FIXUPS; i++, p += 12)
	{
	  bfd_put_32 (abfd, base + a.fixup_pos[i], p);
	  bfd_put_32 (abfd, JRISC_JAGUAR_FIXUP_MOVEI, p + 4);
	  bfd_put_32 (abfd, a.fixup_anchor[i], p + 8);
	}
      for (i = 0; i < num_overlays; i++, p += 24)
	{
	  bfd_vma entry = tab + 4 + 16 * i;
	  bfd_vma region_of = tab + 4 + 16 * num_overlays + 4 * i;

	  bfd_put_32 (abfd, entry + 8, p);
	  bfd_put_32 (abfd, JRISC_JAGUAR_FIXUP_32, p + 4);
	  bfd_put_32 (abfd, htab->ovl_sec[i]->lma, p + 8);
	  bfd_put_32 (abfd, region_of, p + 12);
	  bfd_put_32 (abfd, JRISC_JAGUAR_FIXUP_32, p + 16);
	  bfd_put_32 (abfd, regions, p + 20);
	}
    }

  return true;
}

/* Where REL in SEC of IBFD should point instead of its symbol, if
   anywhere: returns 1 and sets *STUB if it goes through a stub, 0 if
   not, and -1 on error.  */

static int
jrisc_ovl_redirect (struct bfd_link_info *info, bfd *ibfd, asection *sec,
		    bfd_byte *contents, const Elf_Internal_Rela *rel,
		    bfd_vma *stub)
{
  struct jrisc_link_hash_table *htab = jrisc_hash_table (info);
  struct jrisc_ovl_stub key, *e;

  if (htab == NULL || htab->code_sec == NULL)
    return 0;
  if (!jrisc_ovl_needs_stub (htab, ibfd, sec, &contents, rel, &key))
    return 0;
  e = htab_find (htab->stubs, &key);
  if (e == NULL)
    {
      /* xgettext:c-format */
      _bfd_error_handler (_("%pB(%pA+%#" PRIx64 "): internal error: "
			    "no overlay stub"),
			  ibfd, sec, (uint64_t) rel->r_offset);
      bfd_set_error (bfd_error_bad_value);
      return -1;
    }
  if (e->from == 0 && htab->dram_stub_sec != NULL)
    *stub = (htab->dram_stub_sec->output_section->vma
	     + htab->dram_stub_sec->output_offset);
  else if (e->from == 0)
    *stub = (htab->code_sec->output_section->vma
	     + htab->code_sec->output_offset
	     + jrisc_ovl_manager_size (htab));
  else
    {
      asection *ssec = htab->ovl_stub_sec[e->from - 1];

      *stub = ssec->output_section->vma + ssec->output_offset;
    }
  *stub += e->index * JRISC_OVL_STUB_SIZE;
  return 1;
}

static bool
jrisc_elf_final_link (bfd *obfd, struct bfd_link_info *info)
{
  struct jrisc_link_hash_table *htab = jrisc_hash_table (info);

  if (htab != NULL && htab->code_sec != NULL
      && !bfd_link_relocatable (info)
      && !jrisc_ovl_build (info))
    return false;
  return _bfd_elf_final_link (obfd, info);
}

/* Automatic overlays.  When code and local data do not fit in local
   RAM, the code sections of .text (apart from .text.resident ones) are
   packed into overlays, and the linker is run again with a script that
   places them.  Sections are visited caller first, so that functions
   tend to share an overlay with what they call; GCC's "overlay (N)"
   attribute puts functions in section .text.overlay.N, and those that
   share an N get an overlay of their own.  */

/* A code section that can go in an overlay.  */

struct jrisc_auto_sec
{
  asection *sec;
  unsigned int group;
  unsigned int ovl;
  unsigned int *callees;
  unsigned int num_callees, max_callees;
  /* Calls that need a stub unless the target ends up in the same
     overlay: function FNS[i], in candidate TOS[i] (or -1 if resident,
     in which case the stub is always needed).  */
  unsigned int *fns;
  int *tos;
  unsigned int num_fns, max_fns;
  bool called, visited;
};

/* A reference to a function, as needs_stub would see it, between
   candidate sections FROM and TO (-1 if not a candidate).  */

struct jrisc_auto_ref
{
  int from, to;
  unsigned int fn;
  bool is_call;
  bool to_calls;
};

struct jrisc_auto_index
{
  asection *sec;
  unsigned int index;
};

struct jrisc_auto
{
  struct jrisc_auto_sec *secs;
  unsigned int num_secs, max_secs;
  htab_t index;
  struct jrisc_auto_ref *refs;
  unsigned int num_refs, max_refs;
  htab_t fns;
  unsigned int num_fns;
  unsigned int *order;
  unsigned int num_order;
  /* Per overlay, from 0: size of its code and region.  */
  bfd_size_type *ovl_size;
  unsigned int *ovl_region;
  unsigned int num_overlays;
  /* For counting distinct functions.  */
  unsigned int *fn_mark;
  unsigned int mark;
  /* The local RAM a stub takes: 0 if stubs are in main RAM.  */
  bfd_size_type stub_size;
};

static hashval_t
jrisc_auto_index_hash (const void *p)
{
  return htab_hash_pointer (((const struct jrisc_auto_index *) p)->sec);
}

static int
jrisc_auto_index_eq (const void *p1, const void *p2)
{
  return (((const struct jrisc_auto_index *) p1)->sec
	  == ((const struct jrisc_auto_index *) p2)->sec);
}

static int
jrisc_auto_lookup (struct jrisc_auto *au, asection *sec)
{
  struct jrisc_auto_index key, *e;

  key.sec = sec;
  e = htab_find (au->index, &key);
  return e != NULL ? (int) e->index : -1;
}

static void
jrisc_auto_free (struct jrisc_auto *au)
{
  unsigned int i;

  for (i = 0; i < au->num_secs; i++)
    {
      free (au->secs[i].callees);
      free (au->secs[i].fns);
      free (au->secs[i].tos);
    }
  free (au->secs);
  free (au->refs);
  free (au->fn_mark);
  free (au->order);
  free (au->ovl_size);
  free (au->ovl_region);
  if (au->index != NULL)
    htab_delete (au->index);
  if (au->fns != NULL)
    htab_delete (au->fns);
}

/* Whether SEC is the section NAME, or a section whose name starts with
   NAME and a dot.  */

static bool
jrisc_section_name_p (const asection *sec, const char *name)
{
  size_t len = strlen (name);

  return (strncmp (sec->name, name, len) == 0
	  && (sec->name[len] == '\0' || sec->name[len] == '.'));
}

/* Collect the candidate sections in TEXT.  ENTRY is a section to leave
   resident, or NULL.  */

static bool
jrisc_auto_collect (struct bfd_link_info *info, struct jrisc_auto *au,
		    asection *text, asection *entry)
{
  bfd *ibfd;
  asection *sec;

  for (ibfd = info->input_bfds; ibfd != NULL; ibfd = ibfd->link.next)
    {
      if (bfd_get_flavour (ibfd) != bfd_target_elf_flavour
	  || elf_object_id (ibfd) != JRISC_ELF_DATA)
	continue;
      for (sec = ibfd->sections; sec != NULL; sec = sec->next)
	{
	  struct jrisc_auto_sec *s;
	  struct jrisc_auto_index *e;
	  void **slot;

	  if (sec->output_section != text
	      || discarded_section (sec)
	      || (sec->flags & SEC_CODE) == 0
	      || sec->size == 0
	      || sec == entry
	      || jrisc_section_name_p (sec, ".text.resident"))
	    continue;

	  if (au->num_secs == au->max_secs)
	    {
	      au->max_secs = au->max_secs * 2 + 16;
	      au->secs = bfd_realloc_or_free (au->secs,
					      au->max_secs * sizeof (*s));
	      if (au->secs == NULL)
		return false;
	    }
	  s = &au->secs[au->num_secs];
	  memset (s, 0, sizeof (*s));
	  s->sec = sec;
	  if (startswith (sec->name, ".text.overlay."))
	    {
	      char *end;
	      unsigned long n = strtoul (sec->name + 14, &end, 10);

	      if (n > 0 && n < 256 && (*end == '\0' || *end == '.'))
		s->group = n;
	    }

	  e = bfd_malloc (sizeof (*e));
	  if (e == NULL)
	    return false;
	  e->sec = sec;
	  e->index = au->num_secs++;
	  slot = htab_find_slot (au->index, e, INSERT);
	  if (slot == NULL)
	    {
	      free (e);
	      return false;
	    }
	  *slot = e;
	}
    }
  return true;
}

static bool
jrisc_auto_add_callee (struct jrisc_auto_sec *s, unsigned int callee)
{
  unsigned int i;

  for (i = 0; i < s->num_callees; i++)
    if (s->callees[i] == callee)
      return true;
  if (s->num_callees == s->max_callees)
    {
      s->max_callees = s->max_callees * 2 + 4;
      s->callees = bfd_realloc_or_free (s->callees,
					s->max_callees * sizeof (unsigned int));
      if (s->callees == NULL)
	return false;
    }
  s->callees[s->num_callees++] = callee;
  return true;
}

/* Record that candidate S calls function FN in candidate TO (-1 if
   resident) through a stub, unless they end up in the same overlay.  */

static bool
jrisc_auto_add_stub_call (struct jrisc_auto_sec *s, unsigned int fn, int to)
{
  unsigned int i;

  for (i = 0; i < s->num_fns; i++)
    if (s->fns[i] == fn)
      return true;
  if (s->num_fns == s->max_fns)
    {
      s->max_fns = s->max_fns * 2 + 4;
      s->fns = bfd_realloc_or_free (s->fns, s->max_fns * sizeof (*s->fns));
      s->tos = bfd_realloc_or_free (s->tos, s->max_fns * sizeof (*s->tos));
      if (s->fns == NULL || s->tos == NULL)
	return false;
    }
  s->fns[s->num_fns] = fn;
  s->tos[s->num_fns] = to;
  s->num_fns++;
  return true;
}

/* Record every reference to a function, and the calls between
   candidates.  */

static bool
jrisc_auto_scan (struct bfd_link_info *info,
		 struct jrisc_link_hash_table *htab, struct jrisc_auto *au)
{
  bfd *ibfd;
  asection *sec;

  for (ibfd = info->input_bfds; ibfd != NULL; ibfd = ibfd->link.next)
    {
      if (bfd_get_flavour (ibfd) != bfd_target_elf_flavour
	  || elf_object_id (ibfd) != JRISC_ELF_DATA)
	continue;
      for (sec = ibfd->sections; sec != NULL; sec = sec->next)
	{
	  Elf_Internal_Rela *relocs, *rel;
	  bfd_byte *contents = NULL;
	  int from;

	  if ((sec->flags & SEC_RELOC) == 0
	      || sec->reloc_count == 0
	      || (sec->flags & SEC_ALLOC) == 0
	      || (sec->flags & SEC_DEBUGGING) != 0
	      || sec->output_section == NULL
	      || discarded_section (sec)
	      || startswith (sec->output_section->name, ".eh_frame"))
	    continue;

	  from = jrisc_auto_lookup (au, sec);
	  relocs = _bfd_elf_link_read_relocs (ibfd, sec, NULL, NULL,
					      info->keep_memory);
	  if (relocs == NULL)
	    return false;

	  for (rel = relocs; rel < relocs + sec->reloc_count; rel++)
	    {
	      unsigned int type = ELF32_R_TYPE (rel->r_info);
	      struct jrisc_ovl_stub key, *e;
	      struct jrisc_auto_ref *r;
	      void **slot;
	      bool is_call;
	      int to;

	      if (type != R_JRISC_MOVEI32 && type != R_JRISC_32
		  && type != R_JRISC_JR)
		continue;
	      is_call = jrisc_ovl_call_p (ibfd, sec, &contents, rel);
	      if (!jrisc_ovl_reloc_target (ibfd, rel, is_call, &key))
		continue;
	      to = jrisc_auto_lookup (au, key.sec);

	      if (is_call && from >= 0 && to >= 0 && from != to)
		{
		  if (!jrisc_auto_add_callee (&au->secs[from], to))
		    return false;
		  au->secs[to].called = true;
		}

	      slot = htab_find_slot (au->fns, &key, INSERT);
	      if (slot == NULL)
		return false;
	      if (*slot == NULL)
		{
		  e = bfd_malloc (sizeof (*e));
		  if (e == NULL)
		    return false;
		  *e = key;
		  e->index = au->num_fns++;
		  *slot = e;
		}
	      e = *slot;

	      if (au->num_refs == au->max_refs)
		{
		  au->max_refs = au->max_refs * 2 + 64;
		  au->refs = bfd_realloc_or_free (au->refs,
						  au->max_refs * sizeof (*r));
		  if (au->refs == NULL)
		    return false;
		}
	      r = &au->refs[au->num_refs++];
	      r->from = from;
	      r->to = to;
	      r->fn = e->index;
	      r->is_call = is_call;
	      r->to_calls = (to < 0
			     && !(is_call && from < 0)
			     && jrisc_ovl_section_calls_p (htab, key.sec));

	      /* A call from a candidate gets a stub in the caller's
		 overlay.  */
	      if (is_call && from >= 0
		  && (to >= 0 ? to != from : r->to_calls)
		  && !jrisc_auto_add_stub_call (&au->secs[from], e->index, to))
		return false;
	    }

	  if (elf_section_data (sec)->relocs != relocs)
	    free (relocs);
	}
    }
  return true;
}

/* Visit candidate I and then, depth first, what it calls.  */

static void
jrisc_auto_visit (struct jrisc_auto *au, unsigned int i)
{
  unsigned int j;

  if (au->secs[i].visited)
    return;
  au->secs[i].visited = true;
  au->order[au->num_order++] = i;
  for (j = 0; j < au->secs[i].num_callees; j++)
    jrisc_auto_visit (au, au->secs[i].callees[j]);
}

/* The size of candidate S when placed at OFFSET in an overlay.  */

static bfd_size_type
jrisc_auto_place (const struct jrisc_auto_sec *s, bfd_size_type offset)
{
  return align_power (offset, s->sec->alignment_power) + s->sec->size;
}

/* The size of overlay OVL (from 1), with the stubs at its end for the
   calls from its candidates to functions outside it.  */

static bfd_size_type
jrisc_auto_ovl_size (struct jrisc_auto *au, unsigned int ovl)
{
  unsigned int i, j, stubs = 0;

  if (++au->mark == 0)
    {
      memset (au->fn_mark, 0, au->num_fns * sizeof (*au->fn_mark));
      au->mark = 1;
    }
  for (i = 0; i < au->num_secs; i++)
    {
      const struct jrisc_auto_sec *s = &au->secs[i];

      if (s->ovl != ovl)
	continue;
      for (j = 0; j < s->num_fns; j++)
	if ((s->tos[j] < 0 || au->secs[s->tos[j]].ovl != ovl)
	    && au->fn_mark[s->fns[j]] != au->mark)
	  {
	    au->fn_mark[s->fns[j]] = au->mark;
	    stubs++;
	  }
    }
  return (((au->ovl_size[ovl - 1] + 1) & -(bfd_size_type) 2)
	  + au->stub_size * stubs);
}

/* Put candidate S in overlay OVL (from 1) if it fits in REGION_SIZE
   bytes with the stubs that then needs, or if FORCE.  Returns the
   overlay's size with S in it.  */

static bfd_size_type
jrisc_auto_add (struct jrisc_auto *au, struct jrisc_auto_sec *s,
		unsigned int ovl, bfd_size_type region_size, bool force,
		bool *fits)
{
  bfd_size_type old = au->ovl_size[ovl - 1], size;

  au->ovl_size[ovl - 1] = jrisc_auto_place (s, old);
  s->ovl = ovl;
  size = jrisc_auto_ovl_size (au, ovl);
  *fits = size <= region_size;
  if (!*fits && !force)
    {
      au->ovl_size[ovl - 1] = old;
      s->ovl = 0;
    }
  return size;
}

/* Start a new overlay.  */

static bool
jrisc_auto_new_overlay (struct jrisc_auto *au)
{
  unsigned int n = au->num_overlays + 1;

  au->ovl_size = bfd_realloc_or_free (au->ovl_size,
				      n * sizeof (*au->ovl_size));
  au->ovl_region = bfd_realloc_or_free (au->ovl_region,
					n * sizeof (*au->ovl_region));
  if (au->ovl_size == NULL || au->ovl_region == NULL)
    return false;
  au->ovl_size[n - 1] = 0;
  au->num_overlays = n;
  return true;
}

/* Put the candidates in overlays of at most REGION_SIZE bytes.  Returns
   0 on error, 1 if something is too big and 2 on success.  */

static int
jrisc_auto_pack (struct jrisc_auto *au, bfd_size_type region_size,
		 bool report)
{
  const struct jrisc_auto_sec *biggest = NULL;
  bfd_size_type biggest_size = 0;
  unsigned int i, k, g, too_big = 0;
  bool fits;
  int ret = 2;

  au->num_overlays = 0;
  for (i = 0; i < au->num_secs; i++)
    au->secs[i].ovl = 0;

  /* Each "overlay (N)" group first, in order of N.  */
  for (g = 1; g < 256; g++)
    {
      bool started = false, reported = false;

      for (k = 0; k < au->num_order; k++)
	{
	  struct jrisc_auto_sec *s = &au->secs[au->order[k]];
	  bfd_size_type end;

	  if (s->group != g)
	    continue;
	  if (!started)
	    {
	      if (!jrisc_auto_new_overlay (au))
		return 0;
	      started = true;
	    }
	  end = jrisc_auto_add (au, s, au->num_overlays, region_size, true,
				&fits);
	  if (!fits)
	    {
	      if (report && !reported)
		/* xgettext:c-format */
		_bfd_error_handler (_("functions with overlay (%u) need %"
				      PRIu64 " bytes or more, but the "
				      "overlay region has %" PRIu64),
				    g, (uint64_t) end,
				    (uint64_t) region_size);
	      reported = true;
	      ret = 1;
	    }
	}
    }

  /* The rest, filling each overlay before starting the next.  */
  k = au->num_overlays;
  for (i = 0; i < au->num_order; i++)
    {
      struct jrisc_auto_sec *s = &au->secs[au->order[i]];
      bfd_size_type end;

      if (s->group != 0)
	continue;
      if (au->num_overlays > k)
	{
	  jrisc_auto_add (au, s, au->num_overlays, region_size, false, &fits);
	  if (fits)
	    continue;
	}
      if (!jrisc_auto_new_overlay (au))
	return 0;
      end = jrisc_auto_add (au, s, au->num_overlays, region_size, true,
			    &fits);
      if (!fits)
	{
	  if (biggest == NULL || end > biggest_size)
	    {
	      biggest = s;
	      biggest_size = end;
	    }
	  too_big++;
	  ret = 1;
	}
    }

  if (report && biggest != NULL && au->stub_size == 0)
    {
      if (too_big > 1)
	/* xgettext:c-format */
	_bfd_error_handler (_("%u functions are larger than the overlay "
			      "region (%" PRIu64 " bytes), the largest "
			      "being %pA in %pB (%" PRIu64 " bytes)"),
			    too_big, (uint64_t) region_size, biggest->sec,
			    biggest->sec->owner,
			    (uint64_t) biggest->sec->size);
      else
	/* xgettext:c-format */
	_bfd_error_handler (_("%pA in %pB is %" PRIu64 " bytes, larger "
			      "than the overlay region (%" PRIu64
			      " bytes)"),
			    biggest->sec, biggest->sec->owner,
			    (uint64_t) biggest->sec->size,
			    (uint64_t) region_size);
    }
  else if (report && biggest != NULL)
    {
      if (too_big > 1)
	/* xgettext:c-format */
	_bfd_error_handler (_("%u functions are larger than the overlay "
			      "region (%" PRIu64 " bytes) with the stubs "
			      "for their calls, the largest being %pA in "
			      "%pB (%" PRIu64 " bytes, %" PRIu64 " with "
			      "stubs)"),
			    too_big, (uint64_t) region_size, biggest->sec,
			    biggest->sec->owner,
			    (uint64_t) biggest->sec->size,
			    (uint64_t) biggest_size);
      else
	/* xgettext:c-format */
	_bfd_error_handler (_("%pA in %pB is %" PRIu64 " bytes (%" PRIu64
			      " with the stubs for its calls), larger "
			      "than the overlay region (%" PRIu64
			      " bytes)"),
			    biggest->sec, biggest->sec->owner,
			    (uint64_t) biggest->sec->size,
			    (uint64_t) biggest_size,
			    (uint64_t) region_size);
    }
  return ret;
}

/* How many resident stubs the current overlays need: for calls from
   resident code and references other than calls.  The stubs for calls
   from an overlay are counted in its size.  */

static unsigned int
jrisc_auto_count_stubs (struct jrisc_auto *au)
{
  unsigned char *need;
  unsigned int i, count = 0;

  need = bfd_zmalloc (au->num_fns + 1);
  if (need == NULL)
    return au->num_fns;
  for (i = 0; i < au->num_refs; i++)
    {
      const struct jrisc_auto_ref *r = &au->refs[i];
      unsigned int from = r->from >= 0 ? au->secs[r->from].ovl : 0;
      bool stub;

      if (r->is_call && from != 0)
	stub = false;
      else if (r->to >= 0)
	stub = true;
      else if (r->is_call)
	stub = false;
      else
	stub = r->to_calls;
      if (stub && !need[r->fn])
	{
	  need[r->fn] = 1;
	  count++;
	}
    }
  free (need);
  return count;
}

/* Write the section list of overlay N (from 1) to SCRIPT.  */

static bool
jrisc_auto_write_overlay (FILE *script, struct jrisc_auto *au,
			  unsigned int n)
{
  unsigned int k;

  if (fprintf (script, "    .ovly%u\n    {\n", n) < 0)
    return false;
  for (k = 0; k < au->num_order; k++)
    {
      asection *sec = au->secs[au->order[k]].sec;
      bfd *abfd = sec->owner;
      const char *name = bfd_get_filename (abfd);
      const char *wild = "";

      if (au->secs[au->order[k]].ovl != n)
	continue;
      /* The objects that link-time optimization makes have temporary
	 names (/tmp/ccXXXXXX.ltrans0.ltrans.o), and the link with the
	 script makes them anew under other names: match them by what
	 follows the temporary part, which is the partition.  */
      if (abfd->lto_output && abfd->my_archive == NULL)
	{
	  const char *base = lbasename (name);
	  const char *dot = strchr (base, '.');

	  name = dot != NULL ? dot : base;
	  wild = "*";
	}
      if (fprintf (script, "      %s:%s%s (%s)\n",
		   (abfd->my_archive != NULL
		    ? bfd_get_filename (abfd->my_archive) : ""),
		   wild, name, sec->name) < 0)
	return false;
    }
  return fprintf (script, "    }\n") >= 0;
}

int
jrisc_elf_auto_overlay (struct bfd_link_info *info,
			const struct jrisc_auto_overlay_params *params,
			FILE *script)
{
  struct jrisc_link_hash_table *htab = jrisc_hash_table (info);
  struct jrisc_auto au;
  struct elf_link_hash_entry *h;
  asection *text, *osec, *entry = NULL;
  bfd_vma used_end, limit;
  bfd_size_type cand_size, fixed, space, region_size = 0;
  unsigned int i, num_regions, stubs, pass;
  int ret = 0;

  if (htab == NULL)
    return 1;

  /* Code must be linked to local RAM, with the default script's
     symbols there to place the overlays by.  */
  text = bfd_get_section_by_name (info->output_bfd, ".text");
  if (text == NULL
      || text->vma < params->local_start
      || text->vma >= params->local_end)
    return 1;

  used_end = params->local_start;
  for (osec = info->output_bfd->sections; osec != NULL; osec = osec->next)
    if ((osec->flags & SEC_ALLOC) != 0
	&& osec->vma >= params->local_start
	&& osec->vma < params->local_end
	&& osec->vma + osec->size > used_end)
      used_end = osec->vma + osec->size;
  if (params->local_stack_size + params->reserved_space
      > params->local_end - params->local_start)
    {
      _bfd_error_handler (_("--local-stack-size and --reserved-space "
			    "leave no local RAM"));
      bfd_set_error (bfd_error_bad_value);
      return 0;
    }
  limit = params->local_end - params->local_stack_size
	  - params->reserved_space;
  if (used_end <= limit)
    return 1;

  if (params->entry != NULL)
    {
      h = elf_link_hash_lookup (&htab->elf, params->entry,
				false, false, false);
      if (h != NULL
	  && (h->root.type == bfd_link_hash_defined
	      || h->root.type == bfd_link_hash_defweak))
	entry = h->root.u.def.section;
    }

  memset (&au, 0, sizeof (au));
  au.index = htab_try_create (64, jrisc_auto_index_hash,
			      jrisc_auto_index_eq, free);
  au.fns = htab_try_create (64, jrisc_ovl_stub_hash, jrisc_ovl_stub_eq,
			    free);
  if (htab->calls_cache == NULL)
    htab->calls_cache = htab_try_create (64, jrisc_ovl_calls_hash,
					 jrisc_ovl_calls_eq, free);
  if (au.index == NULL || au.fns == NULL || htab->calls_cache == NULL
      || !jrisc_auto_collect (info, &au, text, entry)
      || !jrisc_auto_scan (info, htab, &au))
    goto out;
  au.fn_mark = bfd_zmalloc ((au.num_fns + 1) * sizeof (*au.fn_mark));
  if (au.fn_mark == NULL)
    goto out;
  au.stub_size = (htab->params->have_output_section (".ovl.stubs")
		  ? 0 : JRISC_OVL_STUB_SIZE);

  if (au.num_secs == 0)
    {
      ret = 1;
      goto out;
    }

  /* Caller first: start from what no candidate calls (main, say, or
     functions called only from resident code), then anything left in
     a cycle.  */
  au.order = bfd_malloc (au.num_secs * sizeof (*au.order));
  if (au.order == NULL)
    goto out;
  for (i = 0; i < au.num_secs; i++)
    if (!au.secs[i].called)
      jrisc_auto_visit (&au, i);
  for (i = 0; i < au.num_secs; i++)
    jrisc_auto_visit (&au, i);

  /* What stays resident: everything in local RAM now, less the
     candidates (counting no padding between them, so this errs on the
     large side), plus the manager.  */
  cand_size = 0;
  for (i = 0; i < au.num_secs; i++)
    cand_size += au.secs[i].sec->size;
  fixed = (used_end - params->local_start) - cand_size
	  + jrisc_ovl_manager_size (htab) + 4;

  /* Stubs depend on the packing, and the space for the overlays on
     the stubs: start with none and go round until the packing needs
     no more stubs than were allowed for.  */
  num_regions = params->num_regions != 0 ? params->num_regions : 1;
  stubs = 0;
  for (pass = 0; ; pass++)
    {
      unsigned int need;
      int packed;

      space = 0;
      if (fixed + au.stub_size * stubs
	  < limit - params->local_start)
	space = (limit - params->local_start) - fixed
		- au.stub_size * stubs;
      region_size = (space / num_regions) & -(bfd_size_type) 4;

      packed = jrisc_auto_pack (&au, region_size, false);
      if (packed == 0)
	goto out;

      /* A region needs at least two overlays: with one it is not an
	 overlay region at all.  */
      if (packed == 2 && num_regions > 1
	  && au.num_overlays < 2 * num_regions)
	{
	  num_regions = au.num_overlays / 2 > 0 ? au.num_overlays / 2 : 1;
	  continue;
	}

      need = jrisc_auto_count_stubs (&au);
      if (packed == 1 || need <= stubs || pass >= 20)
	{
	  if (packed == 1 || need > stubs)
	    {
	      jrisc_auto_pack (&au, region_size, true);
	      if (au.stub_size == 0)
		_bfd_error_handler
		  /* xgettext:c-format */
		  (_("cannot fit the program in local RAM: %" PRIu64 " bytes "
		     "of resident code and local data and overlay regions "
		     "of %" PRIu64 " bytes; keep less code resident or less "
		     "data in local RAM, or use fewer --num-regions"),
		   (uint64_t) fixed, (uint64_t) region_size);
	      else
		_bfd_error_handler
		  /* xgettext:c-format */
		  (_("cannot fit the program in local RAM: %" PRIu64 " bytes "
		     "of resident code and local data, %u resident call "
		     "stubs and overlay regions of %" PRIu64 " bytes; keep "
		     "less code resident or less data in local RAM, or use "
		     "fewer --num-regions"),
		   (uint64_t) fixed, need, (uint64_t) region_size);
	      bfd_set_error (bfd_error_bad_value);
	      goto out;
	    }
	  break;
	}
      stubs = need;
    }

  /* Everything fitted in one overlay: split it, as a lone overlay is
     not one.  */
  if (au.num_overlays == 1)
    {
      unsigned int half = au.num_order / 2;

      if (au.num_order < 2 || !jrisc_auto_new_overlay (&au))
	{
	  ret = 1;
	  goto out;
	}
      for (i = half; i < au.num_order; i++)
	au.secs[au.order[i]].ovl = 2;
    }

  for (i = 0; i < au.num_overlays; i++)
    au.ovl_region[i] = i % num_regions;

  /* The overlays go after .bss, so that their load addresses follow
     on from the data in main RAM; their run addresses follow local
     data.  */
  if (fprintf (script,
	       "/* Overlays from ld --auto-overlay: %u overlays in %u "
	       "region%s of %" PRIu64 " bytes.  */\n\n"
	       "SECTIONS\n{\n",
	       au.num_overlays, num_regions, num_regions > 1 ? "s" : "",
	       (uint64_t) region_size) < 0)
    goto write_err;
  for (i = 0; i < num_regions; i++)
    {
      unsigned int n, last = 0;

      if (i == 0)
	{
	  if (fprintf (script,
		       "  OVERLAY __lbss_end : AT (__ovly_load_start)\n"
		       "  {\n") < 0)
	    goto write_err;
	}
      else
	{
	  for (n = 1; n <= au.num_overlays; n++)
	    if (au.ovl_region[n - 1] == i - 1)
	      last = n;
	  if (fprintf (script,
		       "  OVERLAY ALIGN (4) : AT (LOADADDR (.ovly%u) "
		       "+ SIZEOF (.ovly%u))\n  {\n", last, last) < 0)
	    goto write_err;
	}
      for (n = 1; n <= au.num_overlays; n++)
	if (au.ovl_region[n - 1] == i
	    && !jrisc_auto_write_overlay (script, &au, n))
	  goto write_err;
      if (fprintf (script, "  }\n") < 0)
	goto write_err;
    }
  if (fprintf (script,
	       "  ASSERT (. <= 0x%" PRIx64 ", \"the overlay regions do not "
	       "fit in local RAM\")\n"
	       "}\nINSERT AFTER .bss;\n",
	       (uint64_t) limit) < 0)
    goto write_err;

  ret = 2;
  goto out;

 write_err:
  bfd_set_error (bfd_error_system_call);
 out:
  jrisc_auto_free (&au);
  return ret;
}

/* Writing a core's program as a 68000 object (--jaguar-object).

   The program has been linked for its core as usual, with its
   relocations emitted.  Each part of it goes in a section of the
   object, named with the prefix of its symbols (PREFIX below, "gpu_"
   or "dsp_" by default):

	.jaguar.image.PREFIX	what is in local RAM and loaded there
				(resident code and local data), for the
				68000 to copy there
	.jaguar.ovly.PREFIX.N	overlay N, for the overlay manager to copy
	.jaguar.data.PREFIX	what is in main RAM and has contents: the
				overlay stubs, read-only data and data
	.jaguar.bss.PREFIX	what is in main RAM without contents
	.jaguar.stack.PREFIX	the r27 stack; __dram_stack is its end

   and debug sections are copied with the same names.  Addresses in
   local RAM are final: the image and the overlays run at the addresses
   __PREFIXimage_dest and __PREFIXovlyN_dest, which the Jaguar
   emulation of the linker gives them (with load addresses in the 68000
   program), defining __PREFIXimage_start and __PREFIXimage_end, and
   __PREFIXovlyN_load, the load address that the overlay table holds.  Every other address that
   the program holds gets a 68000 relocation: R_68K_32, or
   R_68K_32_SWAPPED (as rmac uses) for the constant of a MOVEI.  They
   are found from the emitted relocations, and from the linker's own
   record of the main-RAM addresses it wrote (JRISC_JAGUAR_FIXUP_SECTION).

   Global symbols are renamed with a prefix ("gpu_" or "dsp_"), so that
   both cores' runtimes can be linked together; undefined symbols, which
   the 68000 program or the other core define, keep their names.  */

enum jrisc_jag_kind
{
  JAG_FIXED,	/* Not copied: its addresses are final.  */
  JAG_IMAGE,
  JAG_DATA,
  JAG_BSS,
  JAG_OVLY,
  JAG_STACK,
  JAG_DEBUG,
  JAG_DROP	/* Not copied, and nothing may refer to it.  */
};

struct jrisc_jag_block
{
  asection *sec;
  /* For an overlay, the undefined symbol for its load address, which
     references to it use.  */
  asymbol *load_sym;
  bfd_vma start, end;
  unsigned int align;
  /* For an overlay, its number and where it runs.  */
  unsigned int num;
  bfd_vma dest;
  /* Whether it runs at the addresses it has in the program, in local
     RAM: the image and the overlays.  */
  bool fixed;
  bfd_byte *contents;
  arelent *relocs;
  unsigned int num_relocs, max_relocs;
};

struct jrisc_jag
{
  const struct jrisc_jaguar_object_params *params;
  bfd *ibfd, *obfd;
  asymbol **isyms;
  long num_isyms;
  /* For each input symbol, the output symbol for it, if any.  */
  asymbol **omap;
  /* Blocks: JAG_IMAGE to JAG_STACK, except JAG_OVLY.  */
  struct jrisc_jag_block block[JAG_DEBUG];
  /* Blocks of one input section each, for the overlays and debug
     sections; NSEC of them, by section index.  */
  struct jrisc_jag_block *per;
  unsigned int nsec;
  /* For each input section, its kind and, if it is copied, its
     block.  */
  enum jrisc_jag_kind *kind;
  struct jrisc_jag_block **sec_block;
  reloc_howto_type *howto_32, *howto_pc32, *howto_32_swapped;
};

static bfd_vma
jrisc_jag_swap (bfd_vma x)
{
  x &= 0xffffffff;
  return ((x & 0xffff) << 16) | (x >> 16);
}

/* The address of input section SEC, as its block counts it.  */

static bfd_vma
jrisc_jag_addr (struct jrisc_jag *jag, asection *sec)
{
  return jag->kind[sec->index] == JAG_OVLY ? sec->lma : sec->vma;
}

/* The symbol that relocations against block B use: its section's, or
   for an overlay the symbol for its load address.  */

static asymbol **
jrisc_jag_block_sym (struct jrisc_jag_block *b)
{
  return b->load_sym != NULL ? &b->load_sym : &b->sec->symbol;
}

static bool
jrisc_jag_add_reloc (struct jrisc_jag_block *b, bfd_vma offset,
		     reloc_howto_type *howto, asymbol **sym, bfd_vma addend)
{
  arelent *r;

  if (b->num_relocs == b->max_relocs)
    {
      unsigned int max = b->max_relocs * 2 + 16;
      arelent *n = bfd_realloc (b->relocs, max * sizeof (*n));

      if (n == NULL)
	return false;
      b->relocs = n;
      b->max_relocs = max;
    }
  if (((*sym)->flags & BSF_SECTION_SYM) != 0)
    (*sym)->flags |= BSF_SECTION_SYM_USED;
  r = b->relocs + b->num_relocs++;
  r->sym_ptr_ptr = sym;
  r->address = offset;
  r->addend = addend;
  r->howto = howto;
  return true;
}

/* The main-RAM block holding address V, if any.  */

static struct jrisc_jag_block *
jrisc_jag_find_block (struct jrisc_jag *jag, bfd_vma v)
{
  static const enum jrisc_jag_kind kinds[] = { JAG_DATA, JAG_BSS };
  unsigned int i;

  for (i = 0; i < ARRAY_SIZE (kinds); i++)
    {
      struct jrisc_jag_block *b = &jag->block[kinds[i]];

      if (b->sec != NULL && v >= b->start && v < b->end)
	return b;
    }
  /* An overlay, by its load address.  */
  for (i = 0; i < jag->nsec; i++)
    {
      struct jrisc_jag_block *b = &jag->per[i];

      if (b->load_sym != NULL && v >= b->start && v < b->end)
	return b;
    }
  return NULL;
}

/* Where relocation R leads.  Sets *VALUE to its target's address in the
   core's program.  Returns NULL if that is final, or the block holding
   the target, or the dummy block EXTERNAL for an undefined symbol, and
   sets *SYM and *ADDEND for a relocation against it.  */

static struct jrisc_jag_block *
jrisc_jag_target (struct jrisc_jag *jag, arelent *r,
		  struct jrisc_jag_block *external, bfd_vma *value,
		  asymbol ***sym, bfd_vma *addend)
{
  asymbol *ts = *r->sym_ptr_ptr;
  asection *s2 = ts->section;
  struct jrisc_jag_block *b;

  *value = ts->value + r->addend;
  if (!bfd_is_abs_section (s2) && !bfd_is_und_section (s2))
    *value += s2->vma;

  if (bfd_is_und_section (s2))
    {
      long idx = r->sym_ptr_ptr - jag->isyms;

      if (idx < 0 || idx >= jag->num_isyms || jag->omap[idx] == NULL)
	return NULL;
      *sym = jag->omap + idx;
      *addend = r->addend;
      return external;
    }

  if (bfd_is_abs_section (s2))
    {
      /* The linker's references through overlay stubs, which have no
	 symbol.  */
      if ((ts->flags & BSF_SECTION_SYM) != 0)
	b = jrisc_jag_find_block (jag, *value);
      else if (strcmp (bfd_asymbol_name (ts), "__dram_stack") == 0)
	{
	  b = &jag->block[JAG_STACK];
	  *value = b->end - b->start + r->addend + b->start;
	}
      else
	b = NULL;
    }
  else
    switch (jag->kind[s2->index])
      {
      case JAG_DATA:
      case JAG_BSS:
      case JAG_DEBUG:
	b = jag->sec_block[s2->index];
	break;
      default:
	b = NULL;
	break;
      }

  /* A part that is empty, and so not in the object, does not move
     anything, so an address in it stays as it is: the start and end
     of an empty .bss, for example.  */
  if (b == NULL || b->sec == NULL)
    return NULL;
  *sym = jrisc_jag_block_sym (b);
  *addend = *value - b->start;
  return b;
}

/* Convert relocation R, at OFFSET in block B (from input section ISEC),
   to a 68000 one.  */

static bool
jrisc_jag_convert (struct jrisc_jag *jag, asection *isec, arelent *r,
		   struct jrisc_jag_block *b, bfd_vma offset)
{
  struct jrisc_jag_block external, *tb;
  asymbol **sym = NULL;
  bfd_vma value, addend = 0;
  unsigned int type = r->howto->type;
  bool site_moves;

  switch (type)
    {
    case R_JRISC_NONE:
    case R_JRISC_RELAX:
    case R_JRISC_ALIGN:
    case R_JRISC_DIFF8:
    case R_JRISC_DIFF16:
    case R_JRISC_DIFF32:
      return true;
    default:
      break;
    }

  memset (&external, 0, sizeof (external));
  tb = jrisc_jag_target (jag, r, &external, &value, &sym, &addend);
  if (tb == NULL)
    {
      if (bfd_is_und_section ((*r->sym_ptr_ptr)->section))
	goto bad;
      /* Final, so already right, except for a difference from a part
	 that moves.  */
      if (!r->howto->pc_relative)
	return true;
    }

  site_moves = !b->fixed;
  switch (type)
    {
    case R_JRISC_32:
      return jrisc_jag_add_reloc (b, offset, jag->howto_32, sym, addend);

    case R_JRISC_MOVEI32:
      return jrisc_jag_add_reloc (b, offset, jag->howto_32_swapped, sym,
				  jrisc_jag_swap (addend));

    case R_JRISC_32_PCREL:
      if (tb == b)
	return true;
      if (!site_moves)
	{
	  if (tb == NULL)
	    return true;
	  goto bad;
	}
      if (tb == NULL)
	{
	  sym = &bfd_abs_section_ptr->symbol;
	  addend = value;
	}
      return jrisc_jag_add_reloc (b, offset, jag->howto_pc32, sym, addend);

    default:
      if (tb == NULL)
	return true;
      break;
    }

 bad:
  /* xgettext:c-format */
  _bfd_error_handler (_("%pB(%pA+%#" PRIx64 "): %s relocation against `%s' "
			"cannot be kept in a 68000 object: the target is "
			"not in local RAM"),
		      jag->ibfd, isec, (uint64_t) r->address, r->howto->name,
		      bfd_asymbol_name (*r->sym_ptr_ptr));
  bfd_set_error (bfd_error_bad_value);
  return false;
}

/* Convert the main-RAM addresses that the linker wrote, listed in
   FSEC.  */

static bool
jrisc_jag_fixups (struct jrisc_jag *jag, asection *fsec)
{
  bfd_byte *contents, *p;
  bool ok = false;

  if (!bfd_malloc_and_get_section (jag->ibfd, fsec, &contents))
    return false;

  for (p = contents; p + 12 <= contents + fsec->size; p += 12)
    {
      bfd_vma site = bfd_get_32 (jag->ibfd, p);
      unsigned int kind = bfd_get_32 (jag->ibfd, p + 4);
      bfd_vma anchor = bfd_get_32 (jag->ibfd, p + 8);
      struct jrisc_jag_block *b = NULL, *tb;
      bfd_vma offset = 0, value;
      asection *s;

      for (s = jag->ibfd->sections; s != NULL; s = s->next)
	if ((s->flags & SEC_ALLOC) != 0
	    && site >= s->vma && site + 4 <= s->vma + s->size
	    && (jag->kind[s->index] == JAG_IMAGE
		|| jag->kind[s->index] == JAG_DATA))
	  {
	    b = jag->sec_block[s->index];
	    offset = site - b->start;
	    break;
	  }
      tb = jrisc_jag_find_block (jag, anchor);
      if (b == NULL || tb == NULL
	  || (kind != JRISC_JAGUAR_FIXUP_MOVEI
	      && kind != JRISC_JAGUAR_FIXUP_32))
	{
	  _bfd_error_handler (_("%pB: bad %s entry for %#" PRIx64),
			      jag->ibfd, JRISC_JAGUAR_FIXUP_SECTION,
			      (uint64_t) site);
	  bfd_set_error (bfd_error_bad_value);
	  goto out;
	}
      value = bfd_get_32 (jag->obfd, b->contents + offset);
      if (kind == JRISC_JAGUAR_FIXUP_MOVEI)
	value = jrisc_jag_swap (value);
      if (!jrisc_jag_add_reloc (b, offset,
				(kind == JRISC_JAGUAR_FIXUP_MOVEI
				 ? jag->howto_32_swapped : jag->howto_32),
				jrisc_jag_block_sym (tb),
				(kind == JRISC_JAGUAR_FIXUP_MOVEI
				 ? jrisc_jag_swap (value - tb->start)
				 : value - tb->start)))
	goto out;
    }
  ok = true;

 out:
  free (contents);
  return ok;
}

/* Give output symbol OS the ELF size and other fields of input
   symbol IS.  */

static void
jrisc_jag_copy_elf_sym (asymbol *os, asymbol *is)
{
  elf_symbol_type *ies = elf_symbol_from (is);
  elf_symbol_type *oes = elf_symbol_from (os);

  if (ies != NULL && oes != NULL)
    {
      oes->internal_elf_sym.st_size = ies->internal_elf_sym.st_size;
      oes->internal_elf_sym.st_other = ies->internal_elf_sym.st_other;
    }
}

/* Make an output symbol called NAME (copied) in SEC with VALUE.  */

static asymbol *
jrisc_jag_new_sym (struct jrisc_jag *jag, const char *name, asection *sec,
		   bfd_vma value, flagword flags)
{
  asymbol *sym = bfd_make_empty_symbol (jag->obfd);
  size_t len = strlen (name) + 1;
  char *copy = bfd_alloc (jag->obfd, len);

  if (sym == NULL || copy == NULL)
    return NULL;
  memcpy (copy, name, len);
  sym->name = copy;
  sym->section = sec;
  sym->value = value;
  sym->flags = flags;
  return sym;
}

bool
jrisc_elf_write_jaguar_object (const char *in_name, const char *out_name,
			       const struct jrisc_jaguar_object_params *params)
{
  static const char *const names[] =
    { NULL, "image", "data", "bss", "ovly", "stack" };
  static const flagword sec_flags[] =
    {
      0,
      SEC_ALLOC | SEC_LOAD | SEC_HAS_CONTENTS | SEC_CODE,
      SEC_ALLOC | SEC_LOAD | SEC_HAS_CONTENTS | SEC_DATA,
      SEC_ALLOC,
      SEC_ALLOC | SEC_LOAD | SEC_HAS_CONTENTS | SEC_READONLY | SEC_CODE,
      SEC_ALLOC
    };
  struct jrisc_jag jag;
  struct jrisc_jag_block *per = NULL;
  const char *prefix;
  asymbol **osyms = NULL;
  long num_osyms = 0;
  unsigned int nsec = 0, i;
  asection *s, *fixup_sec = NULL;
  bool ok = false;
  long n;

  memset (&jag, 0, sizeof (jag));
  jag.params = params;

  /* Open the program as what the linker wrote, not trying other
     targets: the linker's plugin target, which is among them, is no
     longer usable once the output has been written.  */
  jag.ibfd = bfd_openr (in_name, "elf32-jrisc");
  if (jag.ibfd == NULL)
    goto bfd_err;
  if (!bfd_check_format (jag.ibfd, bfd_object)
      || bfd_get_arch (jag.ibfd) != bfd_arch_jrisc)
    {
      _bfd_error_handler (_("%s: not a Jaguar RISC program"), in_name);
      bfd_set_error (bfd_error_wrong_format);
      goto out;
    }
  prefix = params->prefix != NULL ? params->prefix
	   : bfd_get_mach (jag.ibfd) == bfd_mach_jrisc_dsp ? "dsp_" : "gpu_";

  n = bfd_get_symtab_upper_bound (jag.ibfd);
  if (n < 0)
    goto bfd_err;
  jag.isyms = bfd_malloc (n);
  if (jag.isyms == NULL)
    goto out;
  jag.num_isyms = bfd_canonicalize_symtab (jag.ibfd, jag.isyms);
  if (jag.num_isyms < 0)
    goto bfd_err;

  /* Sort the sections into blocks.  */
  nsec = bfd_count_sections (jag.ibfd);
  jag.kind = bfd_zmalloc (nsec * sizeof (*jag.kind));
  jag.sec_block = bfd_zmalloc (nsec * sizeof (*jag.sec_block));
  per = bfd_zmalloc (nsec * sizeof (*per));
  if (nsec != 0 && (jag.kind == NULL || jag.sec_block == NULL
		    || per == NULL))
    goto out;
  jag.per = per;
  jag.nsec = nsec;
  for (i = 0; i < ARRAY_SIZE (jag.block); i++)
    jag.block[i].start = (bfd_vma) -1;
  jag.block[JAG_IMAGE].fixed = true;
  for (s = jag.ibfd->sections; s != NULL; s = s->next)
    {
      enum jrisc_jag_kind k;
      bfd_vma addr;
      struct jrisc_jag_block *b;

      if (strcmp (s->name, JRISC_JAGUAR_FIXUP_SECTION) == 0)
	{
	  fixup_sec = s;
	  k = JAG_DROP;
	}
      else if ((s->flags & SEC_ALLOC) == 0)
	k = ((s->flags & SEC_HAS_CONTENTS) != 0
	     && startswith (s->name, ".debug_") ? JAG_DEBUG : JAG_DROP);
      else if (s->vma >= params->local_start && s->vma < params->local_end)
	{
	  if (s->lma != s->vma)
	    k = JAG_OVLY;
	  else if ((s->flags & SEC_LOAD) != 0
		   && (s->flags & SEC_HAS_CONTENTS) != 0)
	    k = JAG_IMAGE;
	  else
	    k = JAG_FIXED;
	}
      else if (s->lma != s->vma)
	{
	  _bfd_error_handler (_("%pB: section %pA is loaded somewhere other "
				"than where it runs, outside local RAM"),
			      jag.ibfd, s);
	  bfd_set_error (bfd_error_bad_value);
	  goto out;
	}
      else if ((s->flags & SEC_LOAD) != 0
	       && (s->flags & SEC_HAS_CONTENTS) != 0)
	k = JAG_DATA;
      else
	k = JAG_BSS;

      jag.kind[s->index] = k;
      if (k == JAG_DEBUG || k == JAG_OVLY)
	{
	  b = &per[s->index];
	  b->start = k == JAG_OVLY ? s->lma : 0;
	  b->end = b->start + s->size;
	  b->align = s->alignment_power;
	  b->fixed = k == JAG_OVLY;
	  b->dest = s->vma;
	}
      else if (k >= JAG_IMAGE && k <= JAG_OVLY)
	{
	  b = &jag.block[k];
	  addr = jrisc_jag_addr (&jag, s);
	  if (addr < b->start)
	    b->start = addr;
	  if (addr + s->size > b->end || b->end == 0)
	    b->end = addr + s->size;
	  if (s->alignment_power > b->align)
	    b->align = s->alignment_power;
	}
      else
	b = NULL;
      jag.sec_block[s->index] = b;
    }
  jag.block[JAG_STACK].start = 0;
  jag.block[JAG_STACK].end = params->dram_stack_size;
  jag.block[JAG_STACK].align = 2;

  /* The object.  */
  jag.obfd = bfd_openw (out_name, "elf32-m68k");
  if (jag.obfd == NULL)
    {
      if (bfd_get_error () == bfd_error_invalid_target)
	_bfd_error_handler (_("cannot write a 68000 object: this linker "
			      "was built without m68k support"));
      goto bfd_err;
    }
  if (!bfd_set_format (jag.obfd, bfd_object)
      || !bfd_set_arch_mach (jag.obfd, bfd_arch_m68k, bfd_mach_m68000))
    goto bfd_err;
  jag.howto_32 = bfd_reloc_name_lookup (jag.obfd, "R_68K_32");
  jag.howto_pc32 = bfd_reloc_name_lookup (jag.obfd, "R_68K_PC32");
  jag.howto_32_swapped = bfd_reloc_name_lookup (jag.obfd,
						"R_68K_32_SWAPPED");
  if (jag.howto_32 == NULL || jag.howto_pc32 == NULL
      || jag.howto_32_swapped == NULL)
    {
      bfd_set_error (bfd_error_bad_value);
      goto bfd_err;
    }

  for (i = JAG_IMAGE; i <= JAG_STACK; i++)
    {
      struct jrisc_jag_block *b = &jag.block[i];
      char *name;

      if (i == JAG_OVLY
	  || b->start == (bfd_vma) -1
	  || (b->end == b->start && i != JAG_STACK))
	{
	  b->start = b->end = 0;
	  continue;
	}
      name = bfd_alloc (jag.obfd, strlen (prefix) + strlen (names[i]) + 10);
      if (name == NULL)
	goto out;
      sprintf (name, ".jaguar.%s.%s", names[i], prefix);
      b->sec = bfd_make_section_anyway_with_flags (jag.obfd, name,
						   sec_flags[i]);
      if (b->sec == NULL
	  || !bfd_set_section_size (b->sec, b->end - b->start)
	  || !bfd_set_section_alignment (b->sec, b->align < 2 ? 2 : b->align))
	goto bfd_err;
      if ((sec_flags[i] & SEC_HAS_CONTENTS) != 0)
	{
	  b->contents = bfd_zmalloc (b->end - b->start);
	  if (b->contents == NULL)
	    goto out;
	}
    }
  {
    unsigned int num_ovly = 0;

    for (s = jag.ibfd->sections; s != NULL; s = s->next)
      if (jag.kind[s->index] == JAG_DEBUG
	  || (jag.kind[s->index] == JAG_OVLY && s->size != 0))
	{
	  struct jrisc_jag_block *b = &per[s->index];
	  const char *name = s->name;
	  flagword flags = SEC_HAS_CONTENTS | SEC_READONLY | SEC_DEBUGGING;

	  if (jag.kind[s->index] == JAG_OVLY)
	    {
	      char *sname, *lname;

	      b->num = num_ovly++;
	      sname = bfd_alloc (jag.obfd, strlen (prefix) + 30);
	      lname = bfd_alloc (jag.obfd, strlen (prefix) + 30);
	      if (sname == NULL || lname == NULL)
		goto out;
	      sprintf (sname, ".jaguar.ovly.%s.%u", prefix, b->num);
	      sprintf (lname, "__%sovly%u_load", prefix, b->num);
	      name = sname;
	      flags = sec_flags[JAG_OVLY];
	      b->load_sym = jrisc_jag_new_sym (&jag, lname,
					       bfd_und_section_ptr, 0, 0);
	      if (b->load_sym == NULL)
		goto out;
	    }
	  b->sec = bfd_make_section_anyway_with_flags (jag.obfd, name, flags);
	  if (b->sec == NULL
	      || !bfd_set_section_size (b->sec, s->size)
	      || !bfd_set_section_alignment (b->sec, s->alignment_power))
	    goto bfd_err;
	  if (!bfd_malloc_and_get_section (jag.ibfd, s, &b->contents))
	    goto bfd_err;
	}
  }

  /* The contents of the blocks.  */
  for (s = jag.ibfd->sections; s != NULL; s = s->next)
    {
      struct jrisc_jag_block *b = jag.sec_block[s->index];
      enum jrisc_jag_kind k = jag.kind[s->index];

      if (b != NULL && k != JAG_DEBUG && k != JAG_OVLY
	  && b->contents != NULL && s->size != 0
	  && !bfd_get_section_contents (jag.ibfd, s,
					b->contents + (jrisc_jag_addr (&jag, s)
						       - b->start),
					0, s->size))
	goto bfd_err;
    }

  /* The symbols.  */
  jag.omap = bfd_zmalloc ((jag.num_isyms + 1) * sizeof (*jag.omap));
  osyms = bfd_malloc ((2 * jag.num_isyms + ARRAY_SIZE (jag.block)
		       + 3 * nsec + 6)
		     * sizeof (*osyms));
  if (jag.omap == NULL || osyms == NULL)
    goto out;
  for (n = 0; n < jag.num_isyms; n++)
    {
      asymbol *is = jag.isyms[n], *os;
      asection *isec = is->section, *osec;
      flagword flags = is->flags;
      bfd_vma value = is->value;
      const char *name = bfd_asymbol_name (is);
      char *pname = NULL;

      if ((flags & BSF_SECTION_SYM) != 0)
	continue;
      if (bfd_is_und_section (isec))
	{
	  osec = bfd_und_section_ptr;
	  flags &= BSF_WEAK;
	}
      else if (bfd_is_com_section (isec))
	{
	  _bfd_error_handler (_("%pB: common symbol `%s' in a linked "
				"program"), jag.ibfd, name);
	  bfd_set_error (bfd_error_bad_value);
	  goto out;
	}
      else
	{
	  struct jrisc_jag_block *b = NULL;

	  if (bfd_is_abs_section (isec))
	    {
	      if (strcmp (name, "__dram_stack") == 0)
		{
		  b = &jag.block[JAG_STACK];
		  value = b->end;
		}
	    }
	  else
	    {
	      value += isec->vma;
	      switch (jag.kind[isec->index])
		{
		case JAG_DROP:
		  continue;
		case JAG_OVLY:
		  /* The overlay's block counts its load address; its symbols
		     keep their offsets in it, and so their run addresses
		     once the 68000 link has placed it.  */
		  value -= isec->vma - isec->lma;
		  /* Fall through.  */
		case JAG_IMAGE:
		case JAG_DATA:
		case JAG_BSS:
		case JAG_DEBUG:
		  b = jag.sec_block[isec->index];
		  break;
		default:
		  break;
		}
	    }
	  if (b != NULL)
	    {
	      osec = b->sec;
	      value -= b->start;
	    }
	  else
	    osec = bfd_abs_section_ptr;
	  flags &= (BSF_LOCAL | BSF_GLOBAL | BSF_WEAK | BSF_FUNCTION
		    | BSF_OBJECT | BSF_FILE);
	  if ((flags & (BSF_GLOBAL | BSF_WEAK)) != 0)
	    name = pname = concat (prefix, name, (const char *) NULL);
	}

      os = jrisc_jag_new_sym (&jag, name, osec, value, flags);
      if (os == NULL)
	{
	  free (pname);
	  goto out;
	}
      jrisc_jag_copy_elf_sym (os, is);
      jag.omap[n] = os;
      osyms[num_osyms++] = os;

      /* A renamed symbol keeps its name as a local symbol too, for
	 debuggers: GDB matches the debug information's names with
	 them, to find which overlay a function is in.  */
      if (pname != NULL)
	{
	  asymbol *alias
	    = jrisc_jag_new_sym (&jag, bfd_asymbol_name (is), osec, value,
				 ((flags & ~(BSF_GLOBAL | BSF_WEAK))
				  | BSF_LOCAL));

	  free (pname);
	  if (alias == NULL)
	    goto out;
	  jrisc_jag_copy_elf_sym (alias, is);
	  osyms[num_osyms++] = alias;
	}
    }

  /* Where the 68000 finds the program for the core, and where its
     overlay stubs are in main RAM (for a simulator, which allows
     executing code there).  */
  {
    struct jrisc_jag_block *b = &jag.block[JAG_IMAGE];
    struct jrisc_jag_block *d = &jag.block[JAG_DATA];
    asection *stubs = bfd_get_section_by_name (jag.ibfd, ".ovl.stubs");
    bfd_vma stubs_start = 0;

    if (stubs != NULL && stubs->size != 0
	&& jag.kind[stubs->index] == JAG_DATA && d->sec != NULL)
      stubs_start = jrisc_jag_addr (&jag, stubs) - d->start;
    else
      stubs = NULL;
    struct
    {
      const char *suffix;
      asection *sec;
      bfd_vma value;
    } gen[] =
      {
	{ "image_dest", b->sec != NULL ? bfd_abs_section_ptr : NULL,
	  b->start },
	{ "entry", bfd_abs_section_ptr, bfd_get_start_address (jag.ibfd) },
	{ "stubs_start", stubs != NULL ? d->sec : NULL, stubs_start },
	{ "stubs_end", stubs != NULL ? d->sec : NULL,
	  stubs != NULL ? stubs_start + stubs->size : 0 }
      };

    for (i = 0; i < ARRAY_SIZE (gen); i++)
      {
	char *name;
	asymbol *os;

	if (gen[i].sec == NULL)
	  continue;
	name = concat ("__", prefix, gen[i].suffix, (const char *) NULL);
	os = jrisc_jag_new_sym (&jag, name, gen[i].sec, gen[i].value,
				BSF_GLOBAL);
	free (name);
	if (os == NULL)
	  goto out;
	osyms[num_osyms++] = os;
      }

    /* Where each overlay runs, and its load address, which the 68000
       link defines.  */
    for (i = 0; i < nsec; i++)
      if (per[i].load_sym != NULL)
	{
	  char *name = bfd_malloc (strlen (prefix) + 30);
	  asymbol *os;

	  if (name == NULL)
	    goto out;
	  sprintf (name, "__%sovly%u_dest", prefix, per[i].num);
	  os = jrisc_jag_new_sym (&jag, name, bfd_abs_section_ptr,
				  per[i].dest, BSF_GLOBAL);
	  free (name);
	  if (os == NULL)
	    goto out;
	  osyms[num_osyms++] = os;
	  osyms[num_osyms++] = per[i].load_sym;
	}
  }

  /* Relocations refer to the sections by their symbols, which must be
     in the symbol table.  */
  for (i = 0; i < ARRAY_SIZE (jag.block) + nsec; i++)
    {
      struct jrisc_jag_block *b = (i < ARRAY_SIZE (jag.block) ? &jag.block[i]
				   : &per[i - ARRAY_SIZE (jag.block)]);

      if (b->sec != NULL)
	osyms[num_osyms++] = b->sec->symbol;
    }
  osyms[num_osyms] = NULL;

  /* The relocations.  */
  for (s = jag.ibfd->sections; s != NULL; s = s->next)
    {
      struct jrisc_jag_block *b = jag.sec_block[s->index];
      arelent **relpp;
      long relsize, count, j;
      bfd_vma base;

      if (b == NULL || (s->flags & SEC_RELOC) == 0)
	continue;
      relsize = bfd_get_reloc_upper_bound (jag.ibfd, s);
      if (relsize < 0)
	goto bfd_err;
      relpp = bfd_malloc (relsize);
      if (relpp == NULL)
	goto out;
      count = bfd_canonicalize_reloc (jag.ibfd, s, relpp, jag.isyms);
      if (count < 0)
	{
	  free (relpp);
	  goto bfd_err;
	}
      base = jrisc_jag_addr (&jag, s) - b->start;
      for (j = 0; j < count; j++)
	if (!jrisc_jag_convert (&jag, s, relpp[j], b,
				base + relpp[j]->address))
	  {
	    free (relpp);
	    goto out;
	  }
      free (relpp);
    }
  if (fixup_sec != NULL && !jrisc_jag_fixups (&jag, fixup_sec))
    goto out;

  if (!bfd_set_symtab (jag.obfd, osyms, num_osyms))
    goto bfd_err;

  /* Write the sections.  */
  for (i = 0; i < ARRAY_SIZE (jag.block) + nsec; i++)
    {
      struct jrisc_jag_block *b = (i < ARRAY_SIZE (jag.block) ? &jag.block[i]
				   : &per[i - ARRAY_SIZE (jag.block)]);
      arelent **relpp;
      unsigned int j;

      if (b->sec == NULL)
	continue;
      if (b->num_relocs != 0)
	{
	  relpp = bfd_alloc (jag.obfd, b->num_relocs * sizeof (*relpp));
	  if (relpp == NULL)
	    goto out;
	  for (j = 0; j < b->num_relocs; j++)
	    relpp[j] = &b->relocs[j];
	  if (!bfd_set_section_flags (b->sec, b->sec->flags | SEC_RELOC)
	      || !bfd_finalize_section_relocs (jag.obfd, b->sec, relpp,
					       b->num_relocs))
	    goto bfd_err;
	}
    }
  for (i = 0; i < ARRAY_SIZE (jag.block) + nsec; i++)
    {
      struct jrisc_jag_block *b = (i < ARRAY_SIZE (jag.block) ? &jag.block[i]
				   : &per[i - ARRAY_SIZE (jag.block)]);

      if (b->sec != NULL && b->contents != NULL
	  && !bfd_set_section_contents (jag.obfd, b->sec, b->contents, 0,
					bfd_section_size (b->sec)))
	goto bfd_err;
    }

  if (!bfd_close (jag.obfd))
    {
      jag.obfd = NULL;
      goto bfd_err;
    }
  jag.obfd = NULL;
  ok = true;
  goto out;

 bfd_err:
  _bfd_error_handler (_("cannot write %s as a 68000 object: %s"),
		      in_name, bfd_errmsg (bfd_get_error ()));

 out:
  /* The relocations point into the blocks, so they stay until the
     object is closed.  */
  if (jag.obfd != NULL)
    bfd_close_all_done (jag.obfd);
  for (i = 0; i < ARRAY_SIZE (jag.block); i++)
    {
      free (jag.block[i].contents);
      free (jag.block[i].relocs);
    }
  if (per != NULL)
    for (i = 0; i < nsec; i++)
      {
	free (per[i].contents);
	free (per[i].relocs);
      }
  free (per);
  free (jag.kind);
  free (jag.sec_block);
  free (jag.omap);
  free (osyms);
  free (jag.isyms);
  if (jag.ibfd != NULL)
    bfd_close (jag.ibfd);
  return ok;
}

#define ELF_ARCH		bfd_arch_jrisc
#define ELF_MACHINE_CODE	EM_JRISC
#define ELF_MAXPAGESIZE		0x1
#define ELF_TARGET_ID		JRISC_ELF_DATA

#define TARGET_BIG_SYM		jrisc_elf32_vec
#define TARGET_BIG_NAME		"elf32-jrisc"

#define elf_info_to_howto_rel			NULL
#define elf_info_to_howto			jrisc_info_to_howto_rela
#define elf_backend_relocate_section		jrisc_elf_relocate_section
#define elf_backend_object_p			jrisc_elf_object_p
#define elf_backend_final_write_processing	jrisc_elf_final_write_processing

#define elf_backend_can_gc_sections		1
#define elf_backend_rela_normal			1

#define bfd_elf32_bfd_reloc_type_lookup		jrisc_reloc_type_lookup
#define bfd_elf32_bfd_reloc_name_lookup		jrisc_reloc_name_lookup
#define bfd_elf32_bfd_merge_private_bfd_data	jrisc_elf_merge_private_bfd_data
#define bfd_elf32_bfd_print_private_bfd_data	jrisc_elf_print_private_bfd_data
#define bfd_elf32_bfd_relax_section		jrisc_elf_relax_section
#define bfd_elf32_bfd_link_hash_table_create	jrisc_elf_link_hash_table_create
#define bfd_elf32_bfd_final_link		jrisc_elf_final_link

#include "elf32-target.h"
