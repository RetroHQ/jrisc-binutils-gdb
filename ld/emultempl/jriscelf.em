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
#

# This file is sourced from elf.em and adds code overlay support for the
# Atari Jaguar RISC processors (see bfd/elf32-jrisc.h).

fragment <<EOF
#include "elf32-jrisc.h"
#include "libiberty.h"
#include <errno.h>

static void jrisc_place_section (asection *, const char *);
static bool jrisc_have_output_section (const char *);

static struct jrisc_elf_params params =
{
  &jrisc_place_section,
  &jrisc_have_output_section,
  false
};

/* --jaguar-object, --jaguar-prefix and --dram-stack-size.  */
static struct jrisc_jaguar_object_params jaguar_params =
{
  NULL, ${TEXT_START_ADDR}, ${TEXT_START_ADDR} + ${LOCAL_RAM_SIZE}, 0x2000
};

/* --auto-overlay: 0 if off, 1 by default (used only with the default
   linker script's layout) and 2 if asked for.  */
static int auto_overlay = 1;
static const char *auto_overlay_file;

static struct jrisc_auto_overlay_params auto_params =
{
  ${TEXT_START_ADDR}, ${TEXT_START_ADDR} + ${LOCAL_RAM_SIZE}, 1, 0,
  ${LOCAL_STACK_SIZE}, NULL
};

/* --overlay-stubs: where the stubs for calls into overlays go.  -1 by
   default: in main RAM if the linker script has an output section
   .ovl.stubs; 0 for local RAM, 1 for main RAM.  */
static int overlay_stubs = -1;

static int my_argc;
static char **my_argv;

static char *
jrisc_choose_target (int argc, char *argv[])
{
  my_argc = argc;
  my_argv = argv;
  return ldemul_default_target (argc, argv);
}

/* Put the linker-created section S at the end of output section
   OUTPUT_NAME.  The linker script is not consulted: like the SPU
   linker, this puts the overlay manager in .text and its tables in
   .data whatever the script says about .ovl.text and .ovl.data.  */

static void
jrisc_place_section (asection *s, const char *output_name)
{
  lang_output_section_statement_type *os;

  os = lang_output_section_find (output_name);
  if (os == NULL)
    {
      os = ldelf_place_orphan (s, output_name, 0);
      if (os == NULL)
	{
	  einfo (_("%X%P: cannot place %pA\n"), s);
	  return;
	}
    }
  else
    lang_add_section (&os->children, s, NULL, NULL, os);

  s->output_section->size += s->size;
}

static bool
jrisc_have_output_section (const char *name)
{
  if (strcmp (name, ".ovl.stubs") == 0)
    {
      if (overlay_stubs == 0)
	return false;
      if (overlay_stubs > 0 && lang_output_section_find (name) == NULL)
	fatal (_("%P: --overlay-stubs=main needs an output section "
		 ".ovl.stubs in the linker script\n"));
    }
  return lang_output_section_find (name) != NULL;
}

static void
jrisc_after_open (void)
{
  if (params.jaguar_object
      && (bfd_link_relocatable (&link_info) || bfd_link_pic (&link_info)))
    fatal (_("%P: --jaguar-object cannot be used with -r, -shared or "
	     "-pie\n"));
  jrisc_elf_setup (&link_info, &params);
  gld${EMULATION_NAME}_after_open ();
}

/* Whether the linker script defines NAME.  */

static bool
jrisc_script_defines_p (const char *name)
{
  struct bfd_link_hash_entry *h;

  h = bfd_link_hash_lookup (link_info.hash, name, false, false, false);
  return (h != NULL
	  && (h->type == bfd_link_hash_defined
	      || h->type == bfd_link_hash_defweak)
	  && h->ldscript_def);
}

/* Run the linker again with the overlay script SCRIPT added, and exit
   with its status.  */

static void ATTRIBUTE_NORETURN
jrisc_relink (char *script, bool temporary)
{
  const char *err;
  char **argv;
  int argc, status, err_no;

  argv = xmalloc ((my_argc + 4) * sizeof (*argv));
  memcpy (argv, my_argv, my_argc * sizeof (*argv));
  argc = my_argc;
  argv[argc++] = (char *) "--no-auto-overlay";
  argv[argc++] = (char *) "-T";
  argv[argc++] = script;
  argv[argc] = NULL;

  fflush (stdout);
  fflush (stderr);
  err = pex_one (PEX_SEARCH | PEX_LAST, argv[0], argv, argv[0],
		 NULL, NULL, &status, &err_no);
  if (temporary)
    unlink (script);
  if (err != NULL)
    {
      errno = err_no;
      einfo (_("%P: cannot run %s again for overlays: %s: %E\n"),
	     argv[0], err);
      status = 1;
    }
  else if (WIFEXITED (status))
    status = WEXITSTATUS (status);
  else
    status = 1;

  /* The second link has written the output: skip the clean-up at exit,
     which would remove it.  */
  fflush (stdout);
  fflush (stderr);
  _exit (status);
}

/* If the code does not fit in local RAM, put it in overlays and link
   again.  */

static void
jrisc_auto_overlay (void)
{
  char *name;
  FILE *script;
  bool temporary;
  int ret;

  /* The script places the overlays by symbols in the default linker
     script.  */
  if (!jrisc_script_defines_p ("__lbss_end")
      || !jrisc_script_defines_p ("__ovly_load_start"))
    {
      if (auto_overlay == 2)
	einfo (_("%P: --auto-overlay ignored: the linker script does not "
		 "define __lbss_end and __ovly_load_start\n"));
      return;
    }

  temporary = auto_overlay_file == NULL;
  name = (temporary ? make_temp_file (".ld")
	  : xstrdup (auto_overlay_file));
  script = fopen (name, "w");
  if (script == NULL)
    fatal (_("%P: cannot create overlay script %s: %E\n"), name);

  auto_params.entry = entry_symbol.name;
  ret = jrisc_elf_auto_overlay (&link_info, &auto_params, script);
  if (fclose (script) != 0 && ret == 2)
    ret = 0;
  if (ret != 2)
    {
      if (temporary)
	unlink (name);
      free (name);
      /* The reason has been given for a bad layout.  */
      if (ret == 0 && bfd_get_error () == bfd_error_bad_value)
	fatal (_("%P: cannot make overlays\n"));
      if (ret == 0)
	fatal (_("%P: cannot make overlays: %E\n"));
      return;
    }
  jrisc_relink (name, temporary);
}

/* Find the overlays and add what they need.  */

static void
jrisc_before_allocation (void)
{
  if (!bfd_link_relocatable (&link_info)
      && jrisc_elf_overlay_link_p (&link_info))
    {
      int ret;

      /* Size the sections.  This is premature, but the overlays are
	 found from the section addresses.  */
      expld.phase = lang_mark_phase_enum;
      expld.dataseg.phase = exp_seg_none;
      one_lang_size_sections_pass (NULL, true);

      ret = jrisc_elf_find_overlays (&link_info);
      if (ret == 0)
	einfo (_("%X%P: cannot set up overlays: %E\n"));
      else if (ret == 1 && auto_overlay != 0)
	jrisc_auto_overlay ();
      else if (ret == 2 && auto_overlay == 2)
	einfo (_("%P: --auto-overlay ignored: the linker script "
		 "already has overlays\n"));
      if (ret == 2)
	{
	  lang_output_section_statement_type *os;

	  /* The manager copies overlays a long at a time.  */
	  for (os = (void *) lang_os_list.head; os != NULL; os = os->next)
	    if (os->bfd_section != NULL
		&& jrisc_elf_overlay_section_p (&link_info, os->bfd_section))
	      {
		if (os->bfd_section->alignment_power < 2)
		  os->bfd_section->alignment_power = 2;
		os->block_value = 4;
	      }

	  if (!jrisc_elf_size_overlay_support (&link_info))
	    einfo (_("%X%P: cannot set up overlays: %E\n"));
	}

      /* Nothing from the preliminary sizing may be kept.  */
      lang_reset_memory_regions ();
    }

  gld${EMULATION_NAME}_before_allocation ();
}

/* With --jaguar-object, rewrite the program just written as a 68000
   object.  */

static bool
jrisc_after_close (void)
{
  char *tmp;
  bool ok;

  if (!params.jaguar_object)
    return true;

  tmp = concat (output_filename, ".jag-tmp", (const char *) NULL);
  ok = jrisc_elf_write_jaguar_object (output_filename, tmp, &jaguar_params);
  if (ok && rename (tmp, output_filename) != 0)
    {
      einfo (_("%P: cannot rename %s to %s: %E\n"), tmp, output_filename);
      ok = false;
    }
  if (!ok)
    {
      unlink (tmp);
      einfo (_("%P: %s: cannot write the program as a 68000 object\n"),
	     output_filename);
    }
  free (tmp);
  return ok;
}

EOF

LDEMUL_AFTER_CLOSE=jrisc_after_close
LDEMUL_AFTER_OPEN=jrisc_after_open
LDEMUL_BEFORE_ALLOCATION=jrisc_before_allocation
LDEMUL_CHOOSE_TARGET=jrisc_choose_target

PARSE_AND_LIST_LONGOPTS='
  { "auto-overlay", optional_argument, NULL, OPTION_JRISC_AUTO_OVERLAY },
  { "no-auto-overlay", no_argument, NULL, OPTION_JRISC_NO_AUTO_OVERLAY },
  { "num-regions", required_argument, NULL, OPTION_JRISC_NUM_REGIONS },
  { "reserved-space", required_argument, NULL, OPTION_JRISC_RESERVED_SPACE },
  { "local-stack-size", required_argument, NULL,
    OPTION_JRISC_LOCAL_STACK_SIZE },
  { "jaguar-object", no_argument, NULL, OPTION_JRISC_JAGUAR_OBJECT },
  { "jaguar-prefix", required_argument, NULL, OPTION_JRISC_JAGUAR_PREFIX },
  { "dram-stack-size", required_argument, NULL,
    OPTION_JRISC_DRAM_STACK_SIZE },
  { "overlay-stubs", required_argument, NULL, OPTION_JRISC_OVERLAY_STUBS },
'

PARSE_AND_LIST_OPTIONS='
  fprintf (file, _("\
  --auto-overlay[=FILE]       Put code in overlays if it does not fit in\n\
                                local RAM (the default), writing the\n\
                                linker script for them to FILE\n"));
  fprintf (file, _("\
  --no-auto-overlay           Do not make overlays\n"));
  fprintf (file, _("\
  --num-regions=N             Make N overlay regions (default 1)\n"));
  fprintf (file, _("\
  --reserved-space=BYTES      Leave BYTES at the top of local RAM unused\n"));
  fprintf (file, _("\
  --local-stack-size=BYTES    Keep BYTES of local RAM for the stack\n\
                                (default 512 on the GPU, 1024 on the DSP)\n"));
  fprintf (file, _("\
  --jaguar-object             Write the program as a 68000 object, to be\n\
                                linked into a Jaguar program\n"));
  fprintf (file, _("\
  --jaguar-prefix=PREFIX      Put PREFIX before the names of its global\n\
                                symbols (default gpu_ or dsp_)\n"));
  fprintf (file, _("\
  --dram-stack-size=BYTES     Make its r27 stack in main RAM BYTES long\n\
                                (default 8192)\n"));
  fprintf (file, _("\
  --overlay-stubs=main|local  Put the stubs for calls into overlays in\n\
                                main RAM (the default) or in local RAM\n"));
'

PARSE_AND_LIST_ARGS_CASES='
    case OPTION_JRISC_AUTO_OVERLAY:
      auto_overlay = 2;
      if (optarg != NULL)
	auto_overlay_file = optarg;
      break;

    case OPTION_JRISC_NO_AUTO_OVERLAY:
      auto_overlay = 0;
      break;

    case OPTION_JRISC_JAGUAR_OBJECT:
      /* The relocations show which addresses must move, and undefined
	 symbols are for the 68000 program or the other core.  */
      params.jaguar_object = true;
      link_info.emitrelocations = true;
      link_info.unresolved_syms_in_objects = RM_IGNORE;
      /* Global symbols are for the 68000 program and the other core too,
	 so link-time optimization must keep them.  */
      link_info.export_dynamic = true;
      break;

    case OPTION_JRISC_JAGUAR_PREFIX:
      jaguar_params.prefix = optarg;
      break;

    case OPTION_JRISC_OVERLAY_STUBS:
      if (strcmp (optarg, "main") == 0)
	overlay_stubs = 1;
      else if (strcmp (optarg, "local") == 0)
	overlay_stubs = 0;
      else
	fatal (_("%P: --overlay-stubs must be main or local: %s\n"), optarg);
      break;

    case OPTION_JRISC_NUM_REGIONS:
    case OPTION_JRISC_RESERVED_SPACE:
    case OPTION_JRISC_LOCAL_STACK_SIZE:
    case OPTION_JRISC_DRAM_STACK_SIZE:
      {
	const char *end;
	bfd_vma val = bfd_scan_vma (optarg, &end, 0);

	if (*optarg == 0 || *end != 0)
	  fatal (_("%P: invalid number for --%s: %s\n"),
		 (optc == OPTION_JRISC_NUM_REGIONS ? "num-regions"
		  : optc == OPTION_JRISC_RESERVED_SPACE ? "reserved-space"
		  : optc == OPTION_JRISC_DRAM_STACK_SIZE ? "dram-stack-size"
		  : "local-stack-size"), optarg);
	if (optc == OPTION_JRISC_NUM_REGIONS)
	  {
	    if (val < 1 || val > 255)
	      fatal (_("%P: --num-regions must be from 1 to 255\n"));
	    auto_params.num_regions = val;
	  }
	else if (optc == OPTION_JRISC_RESERVED_SPACE)
	  auto_params.reserved_space = val;
	else if (optc == OPTION_JRISC_DRAM_STACK_SIZE)
	  jaguar_params.dram_stack_size = val;
	else
	  {
	    /* Like --defsym, so that the default linker script uses it
	       too.  */
	    auto_params.local_stack_size = val;
	    lang_add_assignment (exp_defsym ("__local_stack_size",
					     exp_intop (val)));
	  }
      }
      break;
'
