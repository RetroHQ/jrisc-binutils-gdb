; Pipeline hazards (TOM bugs 2, 13 and 25).  Lines with a comment
; starting `ok' must give no message.
	.text
; TOM bug 2: indexed store of a quotient.
	div	r1,r2
	store	r2,(r14+1)		; error
	div	r1,r2
	store	r2,(r15+r3)		; error
	div	r1,r2
	store	r2,(r14+2)		; ok: the offset names r2
	div	r1,r3
	store	r3,(r14+r3)		; ok: the index names r3
	div	r1,r2
	store	r2,(r1)			; ok: not indexed
	div	r1,r2
	move	r2,r2
	store	r2,(r14+1)		; ok: waited for
	div	r1,r2
	.rept	18
	nop
	.endr
	store	r2,(r14+1)		; ok: the divide is over
	div	r1,r2
	.rept	17
	nop
	.endr
	store	r2,(r14+1)		; error: 17 instructions are not enough
	move	r2,r2
; TOM bug 13: a write over a pending load from main RAM, or a divide.
	load	(r0),r5
	moveq	#7,r5			; error
	loadw	(r0),r5
	movei	#7,r5			; error
	load	(r0),r5
	move	r6,r5			; error
	load	(r0),r5
	load	(r1),r5			; error
	move	r5,r5
	load	(r0),r5
	move	pc,r5			; error
	div	r1,r5
	moveq	#0,r5			; error
	load	(r0),r5
	addq	#1,r5			; ok: reads r5
	load	(r0),r5
	move	r5,r5
	moveq	#7,r5			; ok: waited for
	load	(r15),r5
	moveq	#7,r5			; ok: local RAM
	load	(r14+2),r5
	moveq	#7,r5			; ok: local RAM
	load	(r15+r1),r5
	moveq	#7,r5			; ok: local RAM
	load	(r0),r5
	moveta	r6,r5			; ok: the other bank
	moveq	#0,r5			; error
	load	(r0),r5
	cmpq	#0,r5			; ok: reads it
; TOM bug 25: consecutive divides.
	div	r1,r2
	div	r1,r3			; error
	move	r3,r3
	div	r1,r2
	nop
	nop
	div	r1,r3			; error
	move	r3,r3
	div	r1,r2
	div	r1,r2			; ok: reads the quotient
	div	r1,r2
	move	r2,r2
	div	r1,r3			; ok: waited for
	move	r3,r3
; Straight-line code only.
	load	(r0),r5
lab:	moveq	#7,r5			; error: a label can be fallen into
	load	(r0),r5
	jr	t,lab
	nop
	moveq	#7,r5			; ok: reached from elsewhere
	load	(r0),r5
	jr	ne,lab
	nop
	moveq	#7,r5			; error: the fall through
	load	(r0),r5
	.long	0
	moveq	#7,r5			; ok: data in between
	div	r1,r2
	jump	t,(r29)
	nop
	store	r2,(r14+1)		; ok: reached from elsewhere
