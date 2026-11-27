	.text
	.globl	_start
	.type	_start,@function
_start:
	jump	t,(r29)
	nop
	.section .text.ovl1,"ax"
	.type	a1,@function
a1:	jump	t,(r29)
	nop
	.section .text.ovl2,"ax"
	.type	a2,@function
a2:	jump	t,(r29)
	nop
