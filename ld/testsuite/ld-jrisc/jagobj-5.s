; A short jump to a symbol outside the core's program cannot be kept.
	.text
	.globl	_start
_start:
	jr	t,elsewhere
	nop
