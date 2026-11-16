; Loads and stores, including local RAM's 32-bit-only behaviour.
# mach: gpu dsp
# as(gpu): --defsym LOCAL=0xf03800
# as(dsp): -mdsp --defsym LOCAL=0xf1c000
# ld(dsp): -m elf32jrisc_dsp
# sim: --no-local-ram-warnings

	.include "testutils.inc"

	start

	; Main RAM is big-endian and byte addressable.
	movei	#0x100000,r0
	movei	#0x11223344,r1
	store	r1,(r0)
	loadb	(r0),r2
	expect	r2,0x11
	move	r0,r3
	addq	#3,r3
	loadb	(r3),r2
	expect	r2,0x44
	move	r0,r3
	addq	#2,r3
	loadw	(r3),r2
	expect	r2,0x3344
	moveq	#0x1f,r2
	storeb	r2,(r3)
	load	(r0),r2
	expect	r2,0x11221f44
	movei	#0xabcd,r2
	storew	r2,(r0)
	load	(r0),r2
	expect	r2,0xabcd1f44

	; Indexed forms: the immediate counts longwords.
	move	r0,r14
	movei	#0x200,r15
	add	r0,r15
	moveq	#7,r4
	store	r4,(r14+2)
	load	(r14+2),r5
	expect	r5,7
	move	r14,r6
	addq	#8,r6
	load	(r6),r5
	expect	r5,7
	moveq	#12,r7
	moveq	#9,r4
	store	r4,(r15+r7)
	load	(r15+3),r5
	expect	r5,9
	load	(r15+r7),r5
	expect	r5,9
	store	r4,(r15+32)
	move	r15,r6
	movei	#128,r7
	add	r7,r6
	load	(r6),r5
	expect	r5,9

	; Local RAM: byte and halfword loads return the whole long; byte and
	; halfword stores write the zero-extended value to the whole long.
	movei	#LOCAL,r0
	movei	#0x11223344,r1
	store	r1,(r0)
	move	r0,r3
	addq	#1,r3
	loadb	(r3),r2
	expect	r2,0x11223344
	loadw	(r3),r2
	expect	r2,0x11223344
	moveq	#0x1f,r2
	storeb	r2,(r3)
	load	(r0),r2
	expect	r2,0x1f
	movei	#0x12345,r2
	storew	r2,(r0)
	load	(r0),r2
	expect	r2,0x2345

	pass
