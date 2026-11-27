# Linker script template for Atari Jaguar programs.
#   Copyright (C) 2026 Free Software Foundation, Inc.
#
# Copying and distribution of this file, with or without modification,
# are permitted in any medium without royalty provided the copyright
# notice and this notice are preserved.
#
# A Jaguar program is 68000 code linked with GPU and DSP programs that
# jrisc-elf-ld has written as 68000 objects (--jaguar-object), and with
# objects from rmac.  The same script serves programs loaded into RAM
# and cartridges; these symbols, set with --defsym, choose the
# addresses:
#
#   __jag_text_start	where the program starts (TEXT_START_ADDR, for
#			a program loaded into RAM, by default; 0x800000
#			for a cartridge)
#   __jag_data_start	where .data runs, if not where it is loaded (a
#			cartridge's data must run in RAM)
#   __jag_ram_end	the end of RAM (RAM_END by default)
#
# The 68000's stack is at the end of RAM: __stack, which startup code
# loads into the stack pointer, is __jag_ram_end unless defined, and
# __jag_stack_size bytes (STACK_SIZE by default) below it are kept free.
#
# Everything that is loaded is contiguous, so objcopy -O binary gives
# the program's file:
#
#   .jaguar.header	the input sections of that name: a cartridge
#			header, for example
#   .text, .rodata	68000 code and read-only data
#   (__jag_cores_load)	the GPU and DSP programs' images and overlays,
#			__jag_cores_size bytes, in output sections of
#			their own that the emulation adds: they run in
#			local RAM (see emultempl/m68kjaguar.em)
#   .data		data, with the GPU and DSP programs' data and
#			overlay stubs (which must be in RAM).  Startup
#			code copies it from __data_load to __data_start
#			(up to __data_end) when they differ.
#
# and then, not loaded:
#
#   .bss		cleared by startup code from __bss_start to
#			__bss_end, with the GPU and DSP programs' .bss
#   .jaguar.stacks	the GPU and DSP programs' r27 stacks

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
  ${RELOCATING+. = DEFINED (__jag_text_start) ? __jag_text_start : ${TEXT_START_ADDR};}
  .jaguar.header ${RELOCATING-0} :
  {
    KEEP (*(.jaguar.header))
  }
  .text ${RELOCATING-0} :
  {
    *(.text${RELOCATING+ .text.* .gnu.linkonce.t.*})
    /* .gnu.warning sections are handled specially by elf.em.  */
    *(.gnu.warning)
  }
  ${RELOCATING+PROVIDE (__etext = .);}
  ${RELOCATING+PROVIDE (_etext = .);}
  ${RELOCATING+PROVIDE (etext = .);}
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
EOF

# The GPU and DSP programs.  A relocatable link leaves their sections as
# they are, for a later link.
test -n "${RELOCATING}" && cat <<EOF

  /* What the 68000 copies to the cores' local RAM, and the overlays,
     which their overlay managers copy: the emulation puts them here.
     Long aligned, to be copied a long at a time.  */
  __jag_cores_load = ALIGN (4);
  . = __jag_cores_load + __jag_cores_size;
EOF

cat <<EOF

  ${RELOCATING+__data_load = ALIGN (4);}
  .data ${RELOCATING-0}${RELOCATING+DEFINED (__jag_data_start) ? __jag_data_start : __data_load} :${RELOCATING+ AT (__data_load)}
  {
    ${RELOCATING+__data_start = .;}
    *(.data${RELOCATING+ .data.* .gnu.linkonce.d.*})
    ${CONSTRUCTING+SORT(CONSTRUCTORS)}
    /* The cores' data and overlay stubs: the stubs run from here, so
       this must be RAM.  */
    ${RELOCATING+*(.jaguar.data.*)}
    ${RELOCATING+. = ALIGN (4);}
    ${RELOCATING+__data_end = .;}
  }
  .bss ${RELOCATING-0} :
  {
    ${RELOCATING+__bss_start = .;}
    *(.bss${RELOCATING+ .bss.* .gnu.linkonce.b.*})
    *(COMMON)
    ${RELOCATING+*(.jaguar.bss.*)}
    ${RELOCATING+. = ALIGN (4);}
    ${RELOCATING+__bss_end = .;}
  }
EOF

test -n "${RELOCATING}" && cat <<EOF
  /* The cores' main RAM (r27) stacks.  */
  .jaguar.stacks (NOLOAD) : ALIGN (4)
  {
    *(.jaguar.stack.*)
  }
  _end = .;
  PROVIDE (end = .);
  __stack = DEFINED (__stack) ? __stack
	    : DEFINED (__jag_ram_end) ? __jag_ram_end : ${RAM_END};
EOF

source_sh $srcdir/scripttempl/misc-sections.sc
source_sh $srcdir/scripttempl/DWARF.sc

test -n "${RELOCATING}" && cat <<EOF
  /DISCARD/ : { *(.note.GNU-stack) *(.gnu_debuglink) *(.gnu.lto_*) *(.gnu_object_only) }
EOF

cat <<EOF
}
EOF

test -n "${RELOCATING}" && cat <<EOF

/* What runs in RAM must fit in it, with the 68000's stack.  */
ASSERT (_end + (DEFINED (__jag_stack_size) ? __jag_stack_size : ${STACK_SIZE}) <= __stack,
	"the program does not fit in RAM")
EOF
