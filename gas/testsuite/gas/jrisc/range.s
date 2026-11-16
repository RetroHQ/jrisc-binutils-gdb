; Operand range checking.
	addq	#0,r1
	addq	#33,r1
	subq	#-1,r1
	moveq	#32,r1
	btst	#-1,r1
	cmpq	#16,r1
	cmpq	#-17,r1
	shlq	#0,r1
	load	(r14+33),r2
	store	r2,(r15+-1)
	load	(r13+1),r2
	store	r2,(r0+r1)
	jr	32,.
	jr	foo,.
	add	r1
	add	r1,r2,r3
	movei	r1,r2
	frob	r1,r2
	moveq	#undefined_sym,r1
	addq	#undefined_sym,r1
	load	(r14+0),r3
here:	jr	t,here+40
	jr	t,here+1
