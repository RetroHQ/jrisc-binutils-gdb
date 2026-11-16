#as: -mauto-nop --no-warn-hazards
#objdump: -d
#source: hazards.s
#name: jrisc -mauto-nop


.*:     file format elf32-jrisc


Disassembly of section \.text:

00000000 <x-0x8>:
   0:	d000      	jump	t,\(r0\)
   2:	e400      	nop
   4:	d420      	jr	t,8 <x>
   6:	e400      	nop

00000008 <x>:
   8:	d7e0      	jr	t,8 <x>
   a:	e400      	nop
   c:	9800 0001 	movei	#\$1,r0
  10:	0000[ ]*
  12:	d020      	jump	t,\(r1\)

00000014 <y>:
  14:	e400      	nop
  16:	d7c0      	jr	t,14 <y>
  18:	0000      	add	r0,r0
  1a:	0000      	add	r0,r0
  1c:	9800 0001 	movei	#\$1,r0
  20:	0000[ ]*
  22:	d700      	jr	t,14 <y>
  24:	e400      	nop

