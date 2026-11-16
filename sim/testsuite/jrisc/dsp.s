; DSP-only instructions.
# mach: dsp
# as: -mdsp
# ld: -m elf32jrisc_dsp

	.include "testutils.inc"

	start

	movei	#100000,r0
	sat16s	r0
	expect	r0,32767
	movei	#-100000,r0
	sat16s	r0
	expect	r0,-32768

	movei	#0x80000003,r0
	mirror	r0
	expect	r0,0xc0000001

	; The accumulator has 40 bits; sat32s clamps on its extension.
	movei	#0x7fff,r1
	movei	#0x7fff,r2
	imultn	r1,r2
	moveq	#3,r9
1:	imacn	r1,r2
	imacn	r1,r2
	imacn	r1,r2
	imacn	r1,r2
	subq	#1,r9
	jr	ne,1b
	nop
	resmac	r3
	expect	r3,0x3ff3000d	; 13 * 0x3fff0001 = 0x33ff3000d
	moveq	#5,r4
	sat32s	r4		; extension bits are 3: saturate
	expect	r4,0x7fffffff

	; addqmod/subqmod keep the bits set in MOD.
	movei	#0xf1a118,r10	; D_MOD
	movei	#0xfffffff0,r11
	store	r11,(r10)
	movei	#0x1238,r0
	addqmod	#12,r0
	expect	r0,0x1234
	subqmod	#8,r0
	expect	r0,0x123c

	pass
