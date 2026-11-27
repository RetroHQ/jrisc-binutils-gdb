# Atari Jaguar programs: 68000 code linked with the GPU and DSP programs
# that jrisc-elf-ld writes as 68000 objects (--jaguar-object).
SCRIPT_NAME=jaguar
OUTPUT_FORMAT="elf32-m68k"
NO_REL_RELOCS=yes
# Where a program loaded into RAM starts; a cartridge sets
# __jag_text_start (see scripttempl/jaguar.sc).
TEXT_START_ADDR=0x4000
RAM_END=0x200000
# Room kept free below __stack for the 68000's stack.
STACK_SIZE=0x1000
ARCH=m68k
MACHINE=
NOP=0x4e714e71
TEMPLATE_NAME=elf
EXTRA_EM_FILE=m68kjaguar
