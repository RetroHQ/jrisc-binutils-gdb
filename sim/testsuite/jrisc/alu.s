; Arithmetic and logic instructions, and the flags they set.
# mach: gpu dsp
# as(dsp): -mdsp
# ld(dsp): -m elf32jrisc_dsp

	.include "testutils.inc"

	start

	; add: carry out of bit 31.
	movei	#0xfffffffe,r0
	moveq	#3,r1
	add	r1,r0
	fail_if	cc		; C must be set
	expect	r0,1
	movei	#0x7fffffff,r0
	moveq	#1,r1
	add	r1,r0
	fail_if	cs
	fail_if	pl		; N set
	expect	r0,0x80000000

	; addc: 64-bit add.
	movei	#0xffffffff,r2	; low
	moveq	#0,r3		; high
	moveq	#1,r4
	moveq	#0,r5
	add	r4,r2
	addc	r5,r3
	expect	r2,0
	expect	r3,1

	; addq/addqt: #32 encodes as 0; addqt leaves the flags.
	moveq	#5,r0
	addq	#32,r0
	expect	r0,37
	moveq	#0,r0
	cmpq	#0,r0		; Z set
	addqt	#3,r0
	fail_if	ne
	expect	r0,3

	; sub/cmp: C is borrow.
	moveq	#3,r0
	moveq	#5,r1
	sub	r1,r0		; 3 - 5
	fail_if	cc
	fail_if	pl
	expect	r0,0xfffffffe
	moveq	#5,r0
	moveq	#3,r1
	cmp	r1,r0		; 5 - 3
	fail_if	cs
	fail_if	eq
	cmp	r0,r0
	fail_if	ne

	; subc: 64-bit subtract.
	moveq	#0,r2
	moveq	#1,r3		; 0x1_00000000
	moveq	#1,r4
	moveq	#0,r5
	sub	r4,r2
	subc	r5,r3
	expect	r2,0xffffffff
	expect	r3,0

	; subq/subqt, cmpq is signed 5 bits.
	moveq	#10,r0
	subq	#11,r0
	fail_if	cc
	expect	r0,0xffffffff
	cmpq	#-1,r0
	fail_if	ne
	movei	#-16,r0
	cmpq	#-16,r0
	fail_if	ne
	moveq	#9,r0
	subqt	#9,r0
	expect	r0,0

	; neg, not, and, or, xor.
	moveq	#7,r0
	neg	r0
	fail_if	cc		; borrow from 0 - 7
	expect	r0,0xfffffff9
	not	r0
	expect	r0,6
	movei	#0xff00ff00,r0
	movei	#0x0ff00ff0,r1
	move	r0,r2
	and	r1,r2
	expect	r2,0x0f000f00
	move	r0,r2
	or	r1,r2
	expect	r2,0xfff0fff0
	move	r0,r2
	xor	r1,r2
	expect	r2,0xf0f0f0f0
	xor	r2,r2
	fail_if	ne

	; btst sets Z from the bit; bset, bclr.
	movei	#0x80000001,r0
	btst	#31,r0
	fail_if	eq
	btst	#30,r0
	fail_if	ne
	bset	#4,r0
	expect	r0,0x80000011
	bclr	#31,r0
	expect	r0,0x11

	; abs: C is the sign of the operand.
	movei	#-42,r0
	abs	r0
	fail_if	cc
	expect	r0,42
	moveq	#0,r0
	abs	r0
	fail_if	ne
	movei	#0x80000000,r0
	abs	r0
	fail_if	pl		; N set, value unchanged
	expect	r0,0x80000000

	; move, moveq, movei.
	moveq	#31,r0
	move	r0,r1
	expect	r1,31
	movei	#0x12345678,r1
	expect	r1,0x12345678

	pass
