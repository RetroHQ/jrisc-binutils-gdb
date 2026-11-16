#as: -mrelax
#objdump: -dr
#name: jrisc -mrelax


.*:     file format elf32-jrisc


Disassembly of section \.text:

00000000 <_start>:
   0:	d402      	jr	eq,2 <_start\+0x2>
			0: R_JRISC_JR	\.text\+0x18
   2:	e400      	nop
   4:	981c 0000 	movei	#\$0,r28
   8:	0000[ ]*
			4: R_JRISC_RELAX	\.text\+0x42
			6: R_JRISC_MOVEI32	\.text\+0x42
   a:	d381      	jump	ne,\(r28\)
   c:	e400      	nop
   e:	981c 0000 	movei	#\$0,r28
  12:	0000[ ]*
			e: R_JRISC_RELAX	ext
			10: R_JRISC_MOVEI32	ext
  14:	d380      	jump	t,\(r28\)
  16:	e400      	nop

00000018 <near>:
  18:	e400      	nop
  1a:	e400      	nop
  1c:	e400      	nop
  1e:	e400      	nop
  20:	e400      	nop
  22:	e400      	nop
  24:	e400      	nop
  26:	e400      	nop
  28:	e400      	nop
  2a:	e400      	nop
  2c:	e400      	nop
  2e:	e400      	nop
  30:	e400      	nop
  32:	e400      	nop
  34:	e400      	nop
  36:	e400      	nop
  38:	e400      	nop
  3a:	e400      	nop
  3c:	e400      	nop
  3e:	e400      	nop
  40:	e400      	nop

00000042 <far>:
  42:	e400      	nop
  44:	e400      	nop
			44: R_JRISC_ALIGN	\*ABS\*\+0x2
  46:	e400      	nop

