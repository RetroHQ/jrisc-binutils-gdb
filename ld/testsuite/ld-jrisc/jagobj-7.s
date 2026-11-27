# A program with no data in main RAM: the start and end of its empty
# .bss stay as they are.
	.text
	.globl	_start
_start:
	movei	#__bss_start, r0
	movei	#_end, r1
	movei	#ext, r2
	nop
