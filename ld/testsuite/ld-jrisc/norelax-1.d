#name: jrisc -mrelax objects linked without --relax
#source: relax-1a.s
#source: relax-1b.s
#as: -mrelax
#ld:
#objdump: -d

.*:     file format elf32-jrisc


Disassembly of section \.text:

00f03000 <_start>:
  f03000:	981c 3016 	movei	#\$f03016,r28
  f03004:	00f0[ ]*
  f03006:	d381      	jump	ne,\(r28\)
  f03008:	e400      	nop
  f0300a:	d480      	jr	t,f03014 <back>
  f0300c:	e400      	nop

00f0300e <after>:
  f0300e:	e400      	nop
  f03010:	0000      	add	r0,r0
  f03012:	000e      	add	r0,r14

00f03014 <back>:
  f03014:	e400      	nop

00f03016 <other>:
  f03016:	e400      	nop
  f03018:	d7c0      	jr	t,f03016 <other>
  f0301a:	e400      	nop
