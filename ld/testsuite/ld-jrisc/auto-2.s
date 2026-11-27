; Functions given GCC's "overlay (1)" attribute get an overlay of their
; own, even though they call nothing in it.
; The rest is packed as in auto-1.
	.section .text.resident,"ax"
	.globl	_start
	.type	_start,@function
_start:	move	pc,r29
	movei	#a,r28
	jump	t,(r28)
	addq	#12,r29
	move	pc,r29
	movei	#c,r28
	jump	t,(r28)
	addq	#12,r29
1:	jr	t,1b
	nop

	.macro	func name, callee
	.section .text.\name,"ax"
	.globl	\name
	.type	\name,@function
\name:
	.ifnb	\callee
	move	pc,r29
	movei	#\callee,r28
	jump	t,(r28)
	addq	#12,r29
	.endif
	.space	1500
	jump	t,(r29)
	nop
	.size	\name,.-\name
	.endm

	func	a, b
	func	b
	func	c, d
	func	d

	.section .text.overlay.1,"ax"
	.globl	x
	.type	x,@function
x:	jump	t,(r29)
	nop
	.globl	y
	.type	y,@function
y:	jump	t,(r29)
	nop
