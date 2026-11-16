; -mrelax: jr becomes "movei #target,r28 ; jump cc,(r28)" when the
; target is out of range or not known.
	.text
	.globl	_start
_start:	jr	eq,near			; short
	nop
	jr	ne,far			; out of range: long
	nop
	jr	t,ext			; undefined: long
	nop
near:	nop
	.fill	20,2,0xe400
far:	nop
	.p2align 2			; R_JRISC_ALIGN
	nop
