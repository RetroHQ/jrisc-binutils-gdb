# Linker script template for the Atari Jaguar RISC processors.
#   Copyright (C) 2026 Free Software Foundation, Inc.
#
# Copying and distribution of this file, with or without modification,
# are permitted in any medium without royalty provided the copyright
# notice and this notice are preserved.
#
# The TOM (GPU) and JERRY (DSP) cores execute code only from their own
# small local RAM, which can only be accessed a word at a time.  So:
#
#   local RAM	code; data declared with GCC's "local" attribute
#		(.ldata, .lbss); the linker's overlay regions
#   main RAM	read-only data, data and .bss; overlay images
#
# Parameters (from emulparams):
#   TEXT_START_ADDR	start of local RAM
#   LOCAL_RAM_SIZE	its size
#   DATA_START_ADDR	where data starts in main RAM; -Trodata-segment
#			overrides it
#   LOCAL_STACK_SIZE	local RAM kept free for the r15 stack
#   DRAM_STACK_TOP	where the r27 stack starts in main RAM
#
# Symbols defined for crt0 and the overlay manager:
#   __lbss_start, __lbss_end	.lbss, which crt0 clears
#   __bss_start, _end		.bss, which crt0 clears
#   __local_ram_end		end of local RAM
#   __stack			start of the r15 stack, at the end of local RAM
#   __local_stack_size		local RAM kept for it (--local-stack-size)
#   __dram_stack		start of the r27 stack in main RAM
#   __ovly_load_start		where overlay images may go in main RAM

cat <<EOF
/* Copyright (C) 2026 Free Software Foundation, Inc.

   Copying and distribution of this script, with or without modification,
   are permitted in any medium without royalty provided the copyright
   notice and this notice are preserved.  */

OUTPUT_FORMAT("${OUTPUT_FORMAT}")
OUTPUT_ARCH(${ARCH})
${RELOCATING+ENTRY(_start)}

SECTIONS
{
  .note.gnu.build-id ${RELOCATING-0}: { *(.note.gnu.build-id) }

  /* Local RAM.  Resident code comes first; the linker keeps it out of
     overlays.  */
  .text ${RELOCATING-0}${RELOCATING+${TEXT_START_ADDR}} :
  {
    ${RELOCATING+*(.text.resident .text.resident.*)}
    *(.text .stub${RELOCATING+ .text.* .gnu.linkonce.t.*})
    /* .gnu.warning sections are handled specially by elf.em.  */
    *(.gnu.warning)
  }
  ${RELOCATING+PROVIDE (__etext = .);}
  ${RELOCATING+PROVIDE (_etext = .);}
  ${RELOCATING+PROVIDE (etext = .);}

  .ldata ${RELOCATING-0} :${RELOCATING+ ALIGN (4)}
  {
    *(.ldata${RELOCATING+ .ldata.*})
  }
  .lbss ${RELOCATING-0} :${RELOCATING+ ALIGN (4)}
  {
    ${RELOCATING+__lbss_start = .;}
    *(.lbss${RELOCATING+ .lbss.*})
    ${RELOCATING+. = ALIGN (4);}
    ${RELOCATING+__lbss_end = .;}
  }
  ${RELOCATING+__local_ram_end = ${TEXT_START_ADDR} + ${LOCAL_RAM_SIZE};}
  ${RELOCATING+PROVIDE (__stack = __local_ram_end);}
  ${RELOCATING+PROVIDE (__local_stack_size = ${LOCAL_STACK_SIZE});}
  ${RELOCATING+PROVIDE (__dram_stack = ${DRAM_STACK_TOP});}

  /* Main RAM.  If the code has been put there (for example with -Ttext,
     for the simulator), the data follows it.  */
  ${RELOCATING+. = SEGMENT_START (\"rodata-segment\",
				  (ADDR (.text) >= ${TEXT_START_ADDR}
				   && ADDR (.text) < __local_ram_end)
				  ? ${DATA_START_ADDR} : ALIGN (4));}
  /* Overlay stubs, which the cores can execute from main RAM because
     the linker keeps their jumps long aligned.  */
  .ovl.stubs ${RELOCATING-0} :${RELOCATING+ ALIGN (4)}
  {
    *(.ovl.stubs)
  }
  .rodata ${RELOCATING-0} :
  {
    *(.rodata${RELOCATING+ .rodata.* .gnu.linkonce.r.*})
  }
  .init_array ${RELOCATING-0} :
  {
    ${RELOCATING+PROVIDE_HIDDEN (__init_array_start = .);}
    ${RELOCATING+KEEP (*(SORT_BY_INIT_PRIORITY(.init_array.*) SORT_BY_INIT_PRIORITY(.ctors.*)))}
    KEEP (*(.init_array${RELOCATING+ .ctors}))
    ${RELOCATING+PROVIDE_HIDDEN (__init_array_end = .);}
  }
  .fini_array ${RELOCATING-0} :
  {
    ${RELOCATING+PROVIDE_HIDDEN (__fini_array_start = .);}
    ${RELOCATING+KEEP (*(SORT_BY_INIT_PRIORITY(.fini_array.*) SORT_BY_INIT_PRIORITY(.dtors.*)))}
    KEEP (*(.fini_array${RELOCATING+ .dtors}))
    ${RELOCATING+PROVIDE_HIDDEN (__fini_array_end = .);}
  }
  .data ${RELOCATING-0} :
  {
    *(.data${RELOCATING+ .data.* .gnu.linkonce.d.*})
    ${CONSTRUCTING+SORT(CONSTRUCTORS)}
  }
  .eh_frame ${RELOCATING-0} : { KEEP (*(.eh_frame)) }
  .gcc_except_table ${RELOCATING-0} : { *(.gcc_except_table${RELOCATING+ .gcc_except_table.*}) }
  /* __bss_start is inside .bss so that it moves with it when a core's
     program is linked into a Jaguar program (--jaguar-object).  */
  .bss ${RELOCATING-0} :
  {
    ${RELOCATING+__bss_start = .;}
    *(.bss${RELOCATING+ .bss.* .gnu.linkonce.b.*})
    *(COMMON)
    ${RELOCATING+. = ALIGN (4);}
  }
  /* No assignments to dot here: the overlays from --auto-overlay are
     inserted after .bss and the symbols that follow it.  */
  ${RELOCATING+_end = .;}
  ${RELOCATING+PROVIDE (end = .);}
  ${RELOCATING+__ovly_load_start = .;}

EOF

source_sh $srcdir/scripttempl/misc-sections.sc
source_sh $srcdir/scripttempl/DWARF.sc

DISCARDED="/DISCARD/ : { *(.note.GNU-stack) *(.gnu_debuglink) *(.gnu.lto_*) *(.gnu_object_only) }"

cat <<EOF
  ${RELOCATING+${DISCARDED}}
}
EOF

test -n "${RELOCATING}" && cat <<EOF

/* Code and local data must fit in local RAM with room for the stack,
   unless the code has been put elsewhere (for example with -Ttext, for
   the simulator).  */
ASSERT (ADDR (.text) < ${TEXT_START_ADDR}
	|| ADDR (.text) >= __local_ram_end
	|| (ADDR (.lbss) + SIZEOF (.lbss) + __local_stack_size
	    <= __local_ram_end),
	"code and local data do not fit in local RAM with the stack")
EOF
