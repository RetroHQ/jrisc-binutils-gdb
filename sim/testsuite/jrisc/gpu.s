; GPU-only instructions.
# mach: gpu

	.include "testutils.inc"

	start

	movei	#0x1234,r0
	sat8	r0
	expect	r0,0xff
	movei	#-5,r0
	sat16	r0
	expect	r0,0
	movei	#0x1234567,r0
	sat24	r0
	expect	r0,0xffffff

	; pack/unpack CRY pixels.
	movei	#0x0000e5ab,r0
	unpack	r0
	expect	r0,0x0380a0ab
	pack	r0
	expect	r0,0x0000e5ab

	; loadp/storep move phrases through HIDATA.
	movei	#0x100000,r0
	movei	#0x11111111,r1
	movei	#0x22222222,r2
	store	r1,(r0)
	move	r0,r3
	addq	#4,r3
	store	r2,(r3)
	loadp	(r0),r4
	expect	r4,0x22222222
	movei	#0x100008,r5
	storep	r4,(r5)
	load	(r5),r6
	expect	r6,0x11111111

	pass
