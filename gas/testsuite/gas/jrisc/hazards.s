; Pipeline hazards in delay slots.
	jump	t,(r0)
	jr	t,x		; jump in a delay slot
	nop
x:	jr	t,x
	movei	#1,r0		; movei in a delay slot
	jump	(r1)
y:	nop			; a label does not end the delay slot
	jr	t,y
	.long	0		; data: not a delay slot
	movei	#1,r0
	jr	t,y
	nop			; fine
