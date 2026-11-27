; Code that does not fit in the GPU's 4K of local RAM is put in
; overlays.  Calls go a -> b and c -> d, so a and b share an overlay,
; as do c and d.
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
