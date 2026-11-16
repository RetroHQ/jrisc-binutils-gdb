; Multiplies, the accumulator and the divide unit.
# mach: gpu dsp
# as(gpu): --defsym REGS=0xf02100
# as(dsp): -mdsp --defsym REGS=0xf1a100
# ld(dsp): -m elf32jrisc_dsp

	.include "testutils.inc"

	start

	; mult and imult use the low 16 bits.
	movei	#0x1234ffff,r0
	movei	#0x5678ffff,r1
	move	r0,r2
	mult	r1,r2
	expect	r2,0xfffe0001
	move	r0,r2
	imult	r1,r2
	expect	r2,1
	movei	#-300,r0
	moveq	#7,r1
	imult	r1,r0
	expect	r0,-2100

	; imultn, imacn, resmac.
	movei	#100,r0
	movei	#-3,r1
	moveq	#2,r2
	moveq	#5,r3
	imultn	r1,r0		; acc = -300
	imacn	r3,r2		; acc += 10
	resmac	r4
	expect	r4,-290

	; div, REMAIN and divide by zero.
	movei	#REGS+0x1c,r10	; DIVCTRL (write) / REMAIN (read)
	moveq	#0,r0
	store	r0,(r10)
	movei	#1000,r0
	moveq	#7,r1
	div	r1,r0
	expect	r0,142
	; REMAIN is the uncorrected remainder of the non-restoring divide:
	; when negative, adding the divisor gives the true remainder.
	load	(r10),r2
	expect	r2,0xffffffff	; 6 - 7
	movei	#1001,r0
	div	r1,r0
	expect	r0,143
	load	(r10),r2
	expect	r2,0
	movei	#0xfffffff0,r0
	movei	#0x80000001,r1
	div	r1,r0
	expect	r0,1
	moveq	#9,r0
	moveq	#0,r1
	div	r1,r0
	expect	r0,0xffffffff

	; 16.16 mode: 1.0 / 2.0 = 0.5.
	moveq	#1,r0
	store	r0,(r10)
	movei	#0x10000,r0
	movei	#0x20000,r1
	div	r1,r0
	expect	r0,0x8000
	moveq	#0,r0
	store	r0,(r10)

	pass
