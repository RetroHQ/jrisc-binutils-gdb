#name: jrisc --relax shrinks movei/jump to jr
#source: relax-1a.s
#source: relax-1b.s
#as: -mrelax
#ld: --relax
#objdump: -d

.*:     file format elf32-jrisc


Disassembly of section \.text:

00f03000 <_start>:
  f03000:	d4e1      	jr	ne,f03010 <other>
  f03002:	e400      	nop
  f03004:	d480      	jr	t,f0300e <back>
  f03006:	e400      	nop

00f03008 <after>:
  f03008:	e400      	nop
  f0300a:	0000      	add	r0,r0
  f0300c:	0008      	add	r0,r8

00f0300e <back>:
  f0300e:	e400      	nop

00f03010 <other>:
  f03010:	e400      	nop
  f03012:	d7c0      	jr	t,f03010 <other>
  f03014:	e400      	nop
