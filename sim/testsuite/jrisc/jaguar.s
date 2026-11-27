; The core's part of a Jaguar program, run with --jaguar-core: linked
; with --jaguar-object and then -m m68kjaguar, as a program in RAM and
; as a cartridge (see allinsn.exp).  The simulator copies the image to
; local RAM, and for the cartridge .data to RAM.

	.include "testutils.inc"

	start
	; The code runs in local RAM (a fetch outside it would stop the
	; program); check that its data was copied to where it runs, and
	; can be written there.
	movei	#value,r2
	load	(r2),r3
	expect	r3,0x12345678
	movei	#0x5a5a5a5a,r4
	store	r4,(r2)
	load	(r2),r3
	expect	r3,0x5a5a5a5a
	; And that .bss is clear.
	movei	#zero,r2
	load	(r2),r3
	expect	r3,0
	pass

	.data
	.p2align 2
value:	.long	0x12345678

	.bss
	.p2align 2
zero:	.space	4
