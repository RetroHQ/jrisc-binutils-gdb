; A GPU program written as a 68000 object (--jaguar-object): references
; to local RAM are final, references to main RAM and to the 68000's
; frame_count get relocations, and global symbols get the prefix gpu_.
	.text
	.globl	_start
	.type	_start,@function
_start:
	movei	#__dram_stack,r27	; the r27 stack: .gpu.stack
	movei	#frame_count,r0		; undefined: for the 68000
	movei	#counter,r1		; main RAM: .gpu.data
	movei	#flag,r2		; local RAM: final
	movei	#buf+4,r3		; main RAM: .gpu.bss
	load	(r1),r4
	store	r4,(r0)
1:	jr	t,1b
	nop

	.section .ldata,"aw"
	.globl	flag
flag:	.long	0

	.data
	.globl	counter
counter:
	.long	frame_count+8		; R_68K_32 against frame_count
table:	.long	counter			; R_68K_32 against .gpu.data
	.long	_start			; final

	.bss
	.globl	buf
buf:	.space	16
