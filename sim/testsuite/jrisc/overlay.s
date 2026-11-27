; Code overlays: the linker's overlay manager and stubs.
# mach: gpu dsp
# as(dsp): -mdsp
# ld(gpu): -T overlay-gpu.ld
# ld(dsp): -m elf32jrisc_dsp -T overlay-dsp.ld

	.include "testutils.inc"

	.macro	call f
	move	pc,r29
	movei	#\f,r28
	jump	t,(r28)
	addq	#12,r29
	.endm

	; Save and restore the return address on the r15 stack.
	.macro	enter
	subq	#4,r15
	store	r29,(r15)
	.endm
	.macro	leave
	load	(r15),r29
	addq	#4,r15
	jump	t,(r29)
	nop
	.endm

	start
	movei	#0x1ff000,r27		; overlay manager stack
	movei	#0x1f0000,r15

	; Into ovl1, which calls ovl2 in the same region: ovl1 is
	; reloaded for the return.
	call	f1
	expect	r0,6

	; ovl1 calls a resident function that loads ovl2.
	call	k1
	expect	r0,7

	; Through a function pointer.
	movei	#fp,r1
	load	(r1),r2
	move	pc,r29
	jump	t,(r2)
	addq	#6,r29
	expect	r0,6

	; Within an overlay.
	call	same
	expect	r0,8

	; From one region into another.
	call	x1
	expect	r0,31

	; Recursion between two overlays in the same region.
	moveq	#7,r0
	call	even
	expect	r0,0
	moveq	#10,r0
	call	even
	expect	r0,1

	; The manager's stack is back where it started.
	movei	#0x1ff000,r1
	cmp	r1,r27
	fail_if	ne

	pass

	.type	h,@function
h:	enter
	call	g2
	leave

	.section .text.ovl1,"ax"
	.type	f1,@function
f1:	enter
	call	g2
	addq	#1,r0
	leave

	.type	k1,@function
k1:	enter
	call	h
	addq	#2,r0
	leave

	.type	x1,@function
x1:	enter
	call	c3
	addq	#1,r0
	leave

	; even (n) = n == 0 ? 1 : odd (n - 1)
	.type	even,@function
even:	enter
	cmpq	#0,r0
	jr	ne,1f
	nop
	moveq	#1,r0
	leave
1:	subq	#1,r0
	call	odd
	leave

	.section .text.ovl2,"ax"
	.type	g2,@function
g2:	moveq	#5,r0
	jump	t,(r29)
	nop

	.type	same,@function
same:	enter
	call	g2
	addq	#3,r0
	leave

	; odd (n) = n == 0 ? 0 : even (n - 1)
	.type	odd,@function
odd:	enter
	cmpq	#0,r0
	jr	ne,1f
	nop
	leave
1:	subq	#1,r0
	call	even
	leave

	.section .text.ovl3,"ax"
	.type	c3,@function
c3:	moveq	#30,r0
	jump	t,(r29)
	nop

	.section .text.ovl4,"ax"
	.type	d4,@function
d4:	moveq	#4,r0
	jump	t,(r29)
	nop

	.data
fp:	.long	f1
	.long	d4
