; Executing code outside the core's local RAM stops the program.
# mach: gpu dsp
# as(dsp): -mdsp
# ld(gpu): -Ttext=0x4000
# ld(dsp): -m elf32jrisc_dsp -Ttext=0x4000
# xerror:
# output: *instruction fetch from 0x004000, outside*local RAM*

	.include "testutils.inc"

	start
	pass
