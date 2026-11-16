; MADMAC/RMAC syntax features.
	.text
start:	movei	#$F03000,r0		; $ hexadecimal
	moveq	#%10101,r1		; % binary
	MOVEQ	#$1F,R2			; case insensitive
	.equr	ptr, r14
	.equr	tmp, r3
	load	(ptr+2),tmp		; register aliases
	store	tmp,(ptr+r4)
* Asterisk comments at the start of a line
	jr	a,.			; condition aliases
	nop
	jr	nz,.
	nop
	jr	z,.
	nop
	jr	nc,.
	nop
	jr	hs,.
	nop
	jr	ncnz,.
	nop
	jr	c,.
	nop
	jr	lo,.
	nop
	jr	nn,.
	nop
	jr	n,.
	nop
	jr	cz,.
	nop
	jr	n_z,.
	nop
	jr	n_nz,.
	nop
	jr	nnz,.
	nop
	jr	nnnz,.
	nop
	jr	cnz,.
	nop
	jr	ncz,.
	nop
	jr	f,.
	nop
	jr	3,.			; numeric condition
	nop
	jump	#7,(r1)
	nop
	movei	label+4,r5		; '#' is optional
label:	nop
