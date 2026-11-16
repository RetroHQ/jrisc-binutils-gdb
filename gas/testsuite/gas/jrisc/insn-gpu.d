#as:
#objdump: -d
#name: jrisc GPU instructions


.*:     file format elf32-jrisc


Disassembly of section \.text:

00000000 <start>:
   0:	0022      	add	r1,r2
   2:	0464      	addc	r3,r4
   4:	0825      	addq	#1,r5
   6:	0805      	addq	#32,r5
   8:	0e06      	addqt	#16,r6
   a:	10e8      	sub	r7,r8
   c:	152a      	subc	r9,r10
   e:	182b      	subq	#1,r11
  10:	180b      	subq	#32,r11
  12:	1c4c      	subqt	#2,r12
  14:	200d      	neg	r13
  16:	25cf      	and	r14,r15
  18:	2a11      	or	r16,r17
  1a:	2e53      	xor	r18,r19
  1c:	3014      	not	r20
  1e:	3415      	btst	#0,r21
  20:	3bf6      	bset	#31,r22
  22:	3df7      	bclr	#15,r23
  24:	4319      	mult	r24,r25
  26:	475b      	imult	r26,r27
  28:	4b9d      	imultn	r28,r29
  2a:	4c1e      	resmac	r30
  2c:	53e0      	imacn	r31,r0
  2e:	5422      	div	r1,r2
  30:	5803      	abs	r3
  32:	5c85      	sh	r4,r5
  34:	63e6      	shlq	#1,r6
  36:	6006      	shlq	#32,r6
  38:	6427      	shrq	#1,r7
  3a:	6407      	shrq	#32,r7
  3c:	6909      	sha	r8,r9
  3e:	6c8a      	sharq	#4,r10
  40:	716c      	ror	r11,r12
  42:	750d      	rorq	#8,r13
  44:	770d      	rorq	#24,r13
  46:	79cf      	cmp	r14,r15
  48:	7e10      	cmpq	#-16,r16
  4a:	7df0      	cmpq	#15,r16
  4c:	8011      	sat8	r17
  4e:	8412      	sat16	r18
  50:	8a74      	move	r19,r20
  52:	cc15      	move	pc,r21
  54:	8c16      	moveq	#0,r22
  56:	8ff6      	moveq	#31,r22
  58:	92f8      	moveta	r23,r24
  5a:	973a      	movefa	r25,r26
  5c:	981b 5678 	movei	#\$12345678,r27
  60:	1234[ ]*
  62:	9f9d      	loadb	\(r28\),r29
  64:	a3df      	loadw	\(r30\),r31
  66:	a401      	load	\(r0\),r1
  68:	ac22      	load	\(r14\+1\),r2
  6a:	ac02      	load	\(r14\+32\),r2
  6c:	b0e3      	load	\(r15\+7\),r3
  6e:	e885      	load	\(r14\+r4\),r5
  70:	ecc7      	load	\(r15\+r6\),r7
  72:	a909      	loadp	\(r8\),r9
  74:	f80a      	sat24	r10
  76:	b58b      	storeb	r11,\(r12\)
  78:	b9cd      	storew	r13,\(r14\)
  7a:	be0f      	store	r15,\(r16\)
  7c:	c431      	store	r17,\(r14\+1\)
  7e:	c812      	store	r18,\(r15\+32\)
  80:	f293      	store	r19,\(r14\+r20\)
  82:	f6d5      	store	r21,\(r15\+r22\)
  84:	c317      	storep	r23,\(r24\)
  86:	d320      	jump	t,\(r25\)
  88:	e400      	nop
  8a:	d341      	jump	ne,\(r26\)
  8c:	e400      	nop

0000008e <back>:
  8e:	d7e2      	jr	eq,8e <back>
  90:	e400      	nop
  92:	d420      	jr	t,96 <fwd>
  94:	e400      	nop

00000096 <fwd>:
  96:	db7c      	mmult	r27,r28
  98:	dfbe      	mtoi	r29,r30
  9a:	e3e0      	normi	r31,r0
  9c:	fc01      	pack	r1
  9e:	fc22      	unpack	r2
  a0:	e400      	nop

