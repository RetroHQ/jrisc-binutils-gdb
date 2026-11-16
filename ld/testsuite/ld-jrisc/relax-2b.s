	.globl	other
other:	nop
	jr	t,other
	nop
	.section .text.aligned,"ax"
	.p2align 3
	nop
