# This shell script emits a C file. -*- C -*-
#   Copyright (C) 2026 Free Software Foundation, Inc.
#
# This file is part of the GNU Binutils.
#
# This program is free software; you can redistribute it and/or modify
# it under the terms of the GNU General Public License as published by
# the Free Software Foundation; either version 3 of the License, or
# (at your option) any later version.
#
# This program is distributed in the hope that it will be useful,
# but WITHOUT ANY WARRANTY; without even the implied warranty of
# MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
# GNU General Public License for more details.
#
# You should have received a copy of the GNU General Public License
# along with this program; if not, write to the Free Software
# Foundation, Inc., 51 Franklin Street - Fifth Floor, Boston,
# MA 02110-1301, USA.

# Atari Jaguar programs: the m68k ELF emulation, which also places the
# GPU and DSP programs' images and overlays (see scripttempl/jaguar.sc).

source_em ${srcdir}/emultempl/m68kelf.em

fragment <<EOF

/* The GPU and DSP programs, written as 68000 objects by jrisc-elf-ld
   --jaguar-object, have their image (.jaguar.image.PREFIX) and
   overlays (.jaguar.ovly.PREFIX.N), which run in the core's local RAM
   at __PREFIXimage_dest and __PREFIXovlyN_dest.  Give each its own
   output section that runs there and is loaded in the space that the
   linker script leaves for them, from __jag_cores_load, and define
   __PREFIXimage_start, __PREFIXimage_end and __PREFIXovlyN_load, the
   load addresses.  The output then describes the program as it runs,
   for GDB, and objcopy -O binary still gives its file.  */

struct jaguar_core_sec
{
  asection *sec;
  const char *prefix;	/* Malloced.  */
  bool image;
  const char *num;	/* For an overlay, in SEC's name.  */
};

/* Find the value of the absolute symbol NAME, defined by a core's
   object.  */

static bool
jaguar_abs_symbol (const char *name, bfd_vma *value)
{
  struct bfd_link_hash_entry *h
    = bfd_link_hash_lookup (link_info.hash, name, false, false, true);

  if (h == NULL
      || (h->type != bfd_link_hash_defined
	  && h->type != bfd_link_hash_defweak))
    return false;
  *value = h->u.def.value;
  if (!bfd_is_abs_section (h->u.def.section))
    *value += h->u.def.section->vma;
  return true;
}

/* Append to the text TEXT, with formatting.  */

static void ATTRIBUTE_PRINTF (2, 3)
jaguar_append (char **text, const char *fmt, ...)
{
  va_list ap;
  char *more, *both;

  va_start (ap, fmt);
  more = xvasprintf (fmt, ap);
  va_end (ap);
  both = concat (*text != NULL ? *text : "", more, (const char *) NULL);
  free (*text);
  free (more);
  *text = both;
}

static void
jaguar_place_cores (void)
{
  struct jaguar_core_sec *secs = NULL;
  size_t num = 0, max = 0, i, j;
  bfd *abfd;
  bfd_vma offset = 0;
  char *text = NULL;
  struct bfd_link_hash_entry *h;
  int pass;

  /* The images first, then the overlays.  */
  for (pass = 0; pass < 2; pass++)
    for (abfd = link_info.input_bfds; abfd != NULL; abfd = abfd->link.next)
      {
	asection *sec;

	for (sec = abfd->sections; sec != NULL; sec = sec->next)
	  {
	    const char *name = bfd_section_name (sec);
	    struct jaguar_core_sec *c;

	    if (pass == 0 ? !startswith (name, ".jaguar.image.")
		: !startswith (name, ".jaguar.ovly."))
	      continue;
	    if (num == max)
	      {
		max = max * 2 + 8;
		secs = xrealloc (secs, max * sizeof (*secs));
	      }
	    c = &secs[num++];
	    c->sec = sec;
	    c->image = pass == 0;
	    if (c->image)
	      {
		c->prefix = xstrdup (name + sizeof ".jaguar.image." - 1);
		c->num = NULL;
	      }
	    else
	      {
		const char *p = name + sizeof ".jaguar.ovly." - 1;
		const char *dot = strrchr (p, '.');

		if (dot == NULL || dot == p)
		  fatal (_("%P: %pB: bad section name %s\n"), abfd, name);
		c->prefix = xstrndup (p, dot - p);
		c->num = dot + 1;
	      }
	  }
      }

  for (i = 0; i < num; i++)
    {
      struct jaguar_core_sec *c = &secs[i];
      const char *name = bfd_section_name (c->sec);
      char *dest_name, *q;
      bfd_vma dest;
      unsigned int align;

      for (j = 0; j < i; j++)
	if (strcmp (bfd_section_name (secs[j].sec), name) == 0)
	  fatal (_("%P: %pB and %pB both have the program with the symbol "
		   "prefix %s: link one of them with a different "
		   "--jaguar-prefix\n"),
		 secs[j].sec->owner, c->sec->owner, c->prefix);

      dest_name = (c->image
		   ? concat ("__", c->prefix, "image_dest", (const char *) NULL)
		   : concat ("__", c->prefix, "ovly", c->num, "_dest",
			     (const char *) NULL));
      if (!jaguar_abs_symbol (dest_name, &dest))
	fatal (_("%P: %pB: section %s has no %s\n"),
	       c->sec->owner, name, dest_name);
      free (dest_name);

      align = c->sec->alignment_power < 2 ? 2 : c->sec->alignment_power;
      offset = (offset + ((bfd_vma) 1 << align) - 1) & -((bfd_vma) 1 << align);

      /* Names are quoted, so that any prefix will do; a quote in one
	 would end it.  */
      for (q = (char *) c->prefix; *q != '\0'; q++)
	if (*q == '"')
	  fatal (_("%P: %pB: bad section name %s\n"), c->sec->owner, name);

      jaguar_append (&text,
		     "  \"%s\" 0x%" PRIx64 " : AT (__jag_cores_load + 0x%"
		     PRIx64 ") { KEEP (*(\"%s\")) }\n",
		     name, (uint64_t) dest, (uint64_t) offset, name);
      if (c->image)
	jaguar_append (&text,
		       "  \"__%simage_start\" = LOADADDR (\"%s\");\n"
		       "  \"__%simage_end\" = LOADADDR (\"%s\") + SIZEOF (\"%s\");\n",
		       c->prefix, name, c->prefix, name, name);
      else
	jaguar_append (&text,
		       "  \"__%sovly%s_load\" = LOADADDR (\"%s\");\n",
		       c->prefix, c->num, name);
      offset += c->sec->size;
    }

  /* The space for them, which the linker script leaves.  */
  h = bfd_link_hash_lookup (link_info.hash, "__jag_cores_size",
			    true, false, true);
  if (h == NULL)
    fatal (_("%P: cannot define __jag_cores_size: %E\n"));
  h->type = bfd_link_hash_defined;
  h->u.def.value = (offset + 3) & -(bfd_vma) 4;
  h->u.def.section = bfd_abs_section_ptr;

  if (text != NULL)
    {
      char *script = concat ("SECTIONS\n{\n", text, "}\n",
			     (const char *) NULL);

      /* The parser keeps pointers into the script.  */
      lex_string = script;
      lex_redirect (script, "the GPU and DSP programs", 1);
      parser_input = input_script;
      yyparse ();
      lex_string = NULL;
      free (text);
    }

  for (i = 0; i < num; i++)
    free ((char *) secs[i].prefix);
  free (secs);
}

static void
jaguar_after_open (void)
{
  /* The GPU and DSP programs' overlay stubs run from .data, so the
     program has a writable, executable segment by design.  */
  if (!link_info.user_warn_rwx_segments)
    link_info.no_warn_rwx_segments = 1;
  m68k_elf_after_open ();
  if (!bfd_link_relocatable (&link_info))
    jaguar_place_cores ();
}

EOF

LDEMUL_AFTER_OPEN=jaguar_after_open
