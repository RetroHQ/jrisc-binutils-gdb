; TOM-only instructions are rejected when assembling for JERRY.
	sat8	r1
	sat16	r2
	sat24	r3
	loadp	(r1),r2
	storep	r2,(r1)
	pack	r1
	unpack	r1
