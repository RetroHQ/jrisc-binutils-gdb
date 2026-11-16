; Clearing GO in G_CTRL/D_CTRL stops the program with r0 as the status.
# mach: gpu dsp
# as(gpu): --defsym REGS=0xf02100
# as(dsp): -mdsp --defsym REGS=0xf1a100
# ld(dsp): -m elf32jrisc_dsp
# status: 7
# output:

	.include "testutils.inc"

	start

	moveq	#7,r0
	moveq	#0,r1
	movei	#REGS+0x14,r2
	store	r1,(r2)
	exit	1
