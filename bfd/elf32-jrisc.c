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
      bfd_vma relocation;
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
	}

      if (sec != NULL && discarded_section (sec))
	RELOC_AGAINST_DISCARDED_SECTION (info, input_bfd, input_section,
					 rel, 1, relend, R_JRISC_NONE,
					 howto, 0, contents);

      if (bfd_link_relocatable (info))
	continue;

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
				 relocation + rel->r_addend);
	  break;

	default:
	  r = _bfd_final_link_relocate (howto, input_bfd, input_section,
					contents, rel->r_offset,
					relocation, rel->r_addend);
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

#define ELF_ARCH		bfd_arch_jrisc
#define ELF_MACHINE_CODE	EM_JRISC
#define ELF_MAXPAGESIZE		0x1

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

#include "elf32-target.h"
