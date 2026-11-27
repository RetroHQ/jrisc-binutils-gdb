	.text
	.globl	_start
_start:
	movei	#a1,r28
	jump	t,(r28)
	nop
	.irp	n,1,2,3,4
	.section .text.ovl\n,"ax"
	.type	a\n,@function
a\n:	jump	t,(r29)
	nop
	.endr
