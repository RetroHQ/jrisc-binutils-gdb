	.macro	call f
	move	pc,r29
	movei	#\f,r28
	jump	t,(r28)
	addq	#12,r29
	.endm

	.text
	.globl	_start
	.type	_start,@function
_start:
	call	a1		; root -> overlay: resident stub 1
	call	nonleaf		; root -> resident: direct
	movei	#a1,r0		; address of an overlay function: resident stub 1
	jump	t,(r29)
	nop

	.section .text.leaf,"ax"
	.type	leaf,@function
leaf:	jump	t,(r29)		; makes no calls
	nop

	.section .text.nonleaf,"ax"
	.type	nonleaf,@function
nonleaf:
	move	r29,r20
	call	leaf
	jump	t,(r20)
	nop

	.section .text.ovl1,"ax"
	.type	a1,@function
a1:	call	b1		; same overlay: direct
	call	a2		; other overlay: stub at the end of ovl1
	call	leaf		; resident leaf: direct
	call	nonleaf		; resident, makes calls: stub at the end of ovl1
	movei	#1f,r0		; not a function: direct
1:	jump	t,(r29)
	nop
	.type	b1,@function
b1:	jump	t,(r29)
	nop

	.section .text.ovl2,"ax"
	.type	a2,@function
a2:	movei	#b1,r1		; address of a function in another overlay:
			; resident stub 2
	jump	t,(r29)
	nop

	.data
	.long	a1		; resident stub 1
	.long	leaf		; direct
