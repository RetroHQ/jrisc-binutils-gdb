; Every TOM (GPU) instruction, in MADMAC syntax.
	.text
start:
	add	r1,r2
	addc	r3,r4
	addq	#1,r5
	addq	#32,r5
	addqt	#16,r6
	sub	r7,r8
	subc	r9,r10
	subq	#1,r11
	subq	#32,r11
	subqt	#2,r12
	neg	r13
	and	r14,r15
	or	r16,r17
	xor	r18,r19
	not	r20
	btst	#0,r21
	bset	#31,r22
	bclr	#15,r23
	mult	r24,r25
	imult	r26,r27
	imultn	r28,r29
	resmac	r30
	imacn	r31,r0
	div	r1,r2
	abs	r3
	sh	r4,r5
	shlq	#1,r6
	shlq	#32,r6
	shrq	#1,r7
	shrq	#32,r7
	sha	r8,r9
	sharq	#4,r10
	ror	r11,r12
	rorq	#8,r13
	rolq	#8,r13
	cmp	r14,r15
	cmpq	#-16,r16
	cmpq	#15,r16
	sat8	r17
	sat16	r18
	move	r19,r20
	move	pc,r21
	moveq	#0,r22
	moveq	#31,r22
	moveta	r23,r24
	movefa	r25,r26
	movei	#$12345678,r27
	loadb	(r28),r29
	loadw	(r30),r31
	load	(r0),r1
	load	(r14+1),r2
	load	(r14+32),r2
	load	(r15+7),r3
	load	(r14+r4),r5
	load	(r15+r6),r7
	loadp	(r8),r9
	sat24	r10
	storeb	r11,(r12)
	storew	r13,(r14)
	store	r15,(r16)
	store	r17,(r14+1)
	store	r18,(r15+32)
	store	r19,(r14+r20)
	store	r21,(r15+r22)
	storep	r23,(r24)
	jump	(r25)
	nop
	jump	ne,(r26)
	nop
back:	jr	eq,back
	nop
	jr	fwd
	nop
fwd:	mmult	r27,r28
	mtoi	r29,r30
	normi	r31,r0
	pack	r1
	unpack	r2
	nop
