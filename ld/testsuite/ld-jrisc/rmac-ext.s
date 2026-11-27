; 68000 data for the rmac swapped relocation tests. Assembled with rmac
; (rmac -fe -o rmac-ext.o rmac-ext.s), not GNU as.  The object is kept as
; rmac-ext.o.bz2.
	.68000
	.data
	dc.l	$11111111,$22222222,$33333333
	.globl	ext68
ext68:	dc.l	$44444444
