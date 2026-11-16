#name: jrisc --relax keeps long form before an aligned section
#source: relax-1a.s
#source: relax-2b.s
#as: -mrelax
#ld: --relax
#objdump: -d

.*:     file format elf32-jrisc


Disassembly of section \.text:

00f03000 <_start>:
  f03000:	981c 3016 	movei	#\$f03016,r28
  f03004:	00f0[ ]*
  f03006:	d381      	jump	ne,\(r28\)
#...
  f03012:	000e      	add	r0,r14
#pass
