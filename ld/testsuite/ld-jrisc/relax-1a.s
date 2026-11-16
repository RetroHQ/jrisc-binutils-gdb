	.globl	_start
_start:	jr	ne,other	; external: long form, ld should shrink
	nop
	jr	t,back
	nop
after:	nop
	.long	after - _start	; must become 10 after relaxing
back:	nop
