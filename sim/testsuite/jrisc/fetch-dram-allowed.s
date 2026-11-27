; --allow-dram-execution lets code outside local RAM run.
# mach: gpu dsp
# as(dsp): -mdsp
# ld(gpu): -Ttext=0x4000
# ld(dsp): -m elf32jrisc_dsp -Ttext=0x4000
# sim: --allow-dram-execution

	.include "testutils.inc"

	start
	pass
