; The two register banks: MOVETA, MOVEFA and FLAGS.REGPAGE.
# mach: gpu dsp
# as(gpu): --defsym REGS=0xf02100
# as(dsp): -mdsp --defsym REGS=0xf1a100
# ld(dsp): -m elf32jrisc_dsp

	.include "testutils.inc"

	start

	moveq	#5,r1
	moveta	r1,r2		; bank 1 r2 = 5
	moveq	#0,r2
	movefa	r2,r3
	expect	r3,5

	; Switch to bank 1 and back.
	movei	#REGS,r10	; FLAGS
	movei	#0x4000,r11	; REGPAGE
	moveta	r10,r10		; bank 1 needs the address too
	store	r11,(r10)
	nop
	nop
	expect	r2,5		; r2 of bank 1
	moveq	#0,r11
	store	r11,(r10)
	nop
	nop
	expect	r2,0

	; FLAGS reads back Z, C and N.
	moveq	#0,r0
	cmpq	#1,r0		; 0 - 1: C and N set, Z clear
	load	(r10),r1
	moveq	#7,r2
	and	r2,r1
	expect	r1,6

	pass
