	.globl	_start
_start:	movei	#_start,r0
	jr	t,_start
	nop
