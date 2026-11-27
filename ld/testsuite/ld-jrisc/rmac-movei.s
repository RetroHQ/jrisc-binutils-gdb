; 68000 and GPU code from rmac: MOVEI references to a 68000 symbol in
; another file (R_68K_32_SWAPPED against ext68), to a local 68000 label
; (against .data) and to a GPU label (absolute, no relocation). Assembled
; with rmac (rmac -fe -o rmac-movei.o rmac-movei.s), not GNU as.  The
; object is kept as rmac-movei.o.bz2.
	.68000
	.text
	.extern	ext68
	.globl	gpu_exp
	move.l	#gpu_exp,d0
	.gpu
	.long
gcode:
	.org	$f03000
gpu_exp:
	movei	#shared+$12,r1
	movei	#ext68+$34,r2
	movei	#gpu_exp+8,r3
	nop
	.68000
	.data
	dc.l	0
shared:	dc.l	1
