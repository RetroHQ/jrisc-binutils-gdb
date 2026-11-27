; Helpers for the Jaguar RISC simulator tests.  The macros use r26 and
; r28 as scratch registers and talk to the simulator's console
; (0xf0fff0) and exit (0xf0fff4) ports.

	.macro outch ch
	movei	#\ch,r28
	movei	#0xf0fff0,r26
	store	r28,(r26)
	.endm

; End the test with exit status \c.
	.macro exit c
	movei	#\c,r28
	movei	#0xf0fff4,r26
	store	r28,(r26)
	.endm

; Every test starts with "start" and ends with "pass".
	.macro start
	.text
	.globl	_start
_start:
	movei	#__start,r28
	jump	t,(r28)
	nop
failcase:
	outch	'f'
	outch	'a'
	outch	'i'
	outch	'l'
	outch	'\n'
	exit	1
__start:
	.endm

	.macro pass
	outch	'p'
	outch	'a'
	outch	's'
	outch	's'
	outch	'\n'
	exit	0
	.endm

; Fail if condition \cc holds (for example "fail_if ne").
	.macro fail_if cc
	movei	#failcase,r26
	jump	\cc,(r26)
	nop
	.endm

; Fail unless register \reg holds \value.  Clobbers the flags.
	.macro expect reg,value
	movei	#\value,r28
	cmp	r28,\reg
	fail_if	ne
	.endm
