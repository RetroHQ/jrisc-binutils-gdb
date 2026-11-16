	.globl	_start
_start:	movei	#data,r0	; MOVEI32 against another file's .data
	movei	#ext+4,r1	; ... with an addend
	jr	ne,near		; JR across files
	nop
	moveq	#val,r3		; IMM5 from an absolute symbol
	.data
	.long	ext		; plain 32-bit
