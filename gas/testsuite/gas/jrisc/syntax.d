#as:
#objdump: -dr
#name: jrisc MADMAC syntax


.*:     file format elf32-jrisc


Disassembly of section \.text:

00000000 <start>:
   0:	9800 3000 	movei	#\$f03000,r0
   4:	00f0[ ]*
   6:	8ea1      	moveq	#21,r1
   8:	8fe2      	moveq	#31,r2
   a:	ac43      	load	\(r14\+2\),r3
   c:	f083      	store	r3,\(r14\+r4\)
   e:	d7e0      	jr	t,e <start\+0xe>
  10:	e400      	nop
  12:	d7e1      	jr	ne,12 <start\+0x12>
  14:	e400      	nop
  16:	d7e2      	jr	eq,16 <start\+0x16>
  18:	e400      	nop
  1a:	d7e4      	jr	cc,1a <start\+0x1a>
  1c:	e400      	nop
  1e:	d7e4      	jr	cc,1e <start\+0x1e>
  20:	e400      	nop
  22:	d7e5      	jr	hi,22 <start\+0x22>
  24:	e400      	nop
  26:	d7e8      	jr	cs,26 <start\+0x26>
  28:	e400      	nop
  2a:	d7e8      	jr	cs,2a <start\+0x2a>
  2c:	e400      	nop
  2e:	d7f4      	jr	pl,2e <start\+0x2e>
  30:	e400      	nop
  32:	d7f8      	jr	mi,32 <start\+0x32>
  34:	e400      	nop
  36:	d7ea      	jr	cz,36 <start\+0x36>
  38:	e400      	nop
  3a:	d7fa      	jr	n_z,3a <start\+0x3a>
  3c:	e400      	nop
  3e:	d7f9      	jr	n_nz,3e <start\+0x3e>
  40:	e400      	nop
  42:	d7f6      	jr	nnz,42 <start\+0x42>
  44:	e400      	nop
  46:	d7f5      	jr	nnnz,46 <start\+0x46>
  48:	e400      	nop
  4a:	d7e9      	jr	cnz,4a <start\+0x4a>
  4c:	e400      	nop
  4e:	d7e6      	jr	ncz,4e <start\+0x4e>
  50:	e400      	nop
  52:	d7ff      	jr	f,52 <start\+0x52>
  54:	e400      	nop
  56:	d7e3      	jr	3,56 <start\+0x56>
  58:	e400      	nop
  5a:	d027      	jump	7,\(r1\)
  5c:	e400      	nop
  5e:	9805 0000 	movei	#\$0,r5
  62:	0000[ ]*
			60: R_JRISC_MOVEI32	\.text\+0x68

00000064 <label>:
  64:	e400      	nop

