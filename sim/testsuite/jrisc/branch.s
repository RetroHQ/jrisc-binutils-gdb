; Branches, delay slots and MOVE PC.
# mach: gpu dsp
# as(dsp): -mdsp
# ld(dsp): -m elf32jrisc_dsp

	.include "testutils.inc"

	start

	; The delay slot instruction runs whether or not the branch is taken.
	moveq	#0,r0
	jr	t,1f
	addq	#1,r0
	addq	#16,r0		; skipped
1:	expect	r0,1
	moveq	#0,r0
	cmpq	#0,r0
	jr	ne,2f		; not taken
	addq	#1,r0
	addq	#2,r0
2:	expect	r0,3

	; Conditions after a compare of 5 with 3.
	moveq	#5,r0
	moveq	#3,r1
	cmp	r1,r0
	jr	cs,fail1	; 5 >= 3: no borrow
	nop
	jr	eq,fail1
	nop
	jr	mi,fail1
	nop
	jr	hi,3f		; C clear and Z clear
	nop
fail1:	fail_if	t
3:	cmp	r0,r1		; 3 - 5
	jr	cc,fail1
	nop
	jr	pl,fail1
	nop

	; jump through a register, and MOVE PC giving its own address.
	movei	#4f,r2
	jump	t,(r2)
	moveq	#9,r3
	jr	t,fail1
	nop
4:	expect	r3,9
5:	move	pc,r4
	movei	#5b,r5
	cmp	r4,r5
	fail_if	ne

	; The compiler's call sequence returns past the jump's delay slot.
	moveq	#0,r0
	move	pc,r29
	movei	#sub,r28
	jump	t,(r28)
	addq	#12,r29
	expect	r0,21

	; A backward loop.
	moveq	#10,r0
	moveq	#0,r1
6:	subq	#1,r0
	jr	ne,6b
	addq	#2,r1
	expect	r1,20

	pass

sub:	jump	t,(r29)
	moveq	#21,r0
