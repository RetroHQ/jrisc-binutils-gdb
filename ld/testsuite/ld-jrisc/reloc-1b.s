	.globl	near, ext, val
	.set	val, 17
near:	nop
	jump	t,(r1)
	nop
	.data
ext:	.long	0x12345678
