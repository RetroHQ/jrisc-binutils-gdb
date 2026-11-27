# Atari Jaguar JERRY (DSP): code in the DSP local RAM, data in main RAM
# (above the GPU's default, and its r27 stack 32K below the GPU's, so
# that both can run at once).
source_sh ${srcdir}/emulparams/elf32jrisc.sh
TEXT_START_ADDR=0xF1B000
LOCAL_RAM_SIZE=0x2000
LOCAL_STACK_SIZE=0x400
DRAM_STACK_TOP=0x1f8000
DATA_START_ADDR=0x180000
