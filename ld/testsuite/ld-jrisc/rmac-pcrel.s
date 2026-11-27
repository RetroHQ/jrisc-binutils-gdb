; MOVEI reference for R_68K_PC32_SWAPPED.  rmac emits R_68K_32_SWAPPED
; here and never emits type 44, so rmac-pcrel.o has that relocation's type
; changed from 43 to 44 by hand. Assembled with rmac (rmac -fe -o rmac-
; pcrel.o rmac-pcrel.s), not GNU as.  The object is kept as rmac-
; pcrel.o.bz2.
	.68000
	.text
	.extern	ext68
	.globl	pcstart
pcstart:
	nop
	.gpu
	.long
	.org	$f03000
	movei	#ext68+$34,r2
	nop
	.68000
