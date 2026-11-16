; JERRY (DSP) specific instructions and encodings that differ from TOM.
	.text
	subqmod	#1,r1
	subqmod	#32,r1
	sat16s	r2
	sat32s	r3
	mirror	r4
	addqmod	#5,r5
	addqmod	#32,r5
	imacn	r6,r7
	resmac	r8
	nop
