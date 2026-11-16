; Shifts and rotates.
# mach: gpu dsp
# as(dsp): -mdsp
# ld(dsp): -m elf32jrisc_dsp

	.include "testutils.inc"

	start

	movei	#0x80000001,r0
	move	r0,r1
	shlq	#1,r1
	fail_if	cc		; C = old bit 31
	expect	r1,2
	move	r0,r1
	shlq	#31,r1
	expect	r1,0x80000000
	move	r0,r1
	shrq	#1,r1
	fail_if	cc		; C = old bit 0
	expect	r1,0x40000000
	move	r0,r1
	shrq	#32,r1
	expect	r1,0
	move	r0,r1
	sharq	#4,r1
	expect	r1,0xf8000000
	move	r0,r1
	sharq	#32,r1
	expect	r1,0xffffffff
	move	r0,r1
	rorq	#4,r1
	expect	r1,0x18000000
	move	r0,r1
	rolq	#4,r1		; rorq #28
	expect	r1,0x00000018

	; sh/sha: a negative count shifts left.
	moveq	#4,r2
	move	r0,r1
	sh	r2,r1
	expect	r1,0x08000000
	move	r0,r1
	sha	r2,r1
	expect	r1,0xf8000000
	movei	#-4,r2
	move	r0,r1
	sh	r2,r1
	expect	r1,0x10
	move	r0,r1
	sha	r2,r1
	expect	r1,0x10
	movei	#40,r2
	move	r0,r1
	sh	r2,r1
	expect	r1,0
	move	r0,r1
	sha	r2,r1
	expect	r1,0xffffffff

	; ror uses the count modulo 32.
	movei	#36,r2
	move	r0,r1
	ror	r2,r1
	expect	r1,0x18000000

	pass
