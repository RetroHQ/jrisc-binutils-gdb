#name: jrisc cross-object relocations
#source: reloc-1a.s
#source: reloc-1b.s
#source: reloc-1c.s
#ld:
#objdump: -d -s -j .text -j .data

.*:     file format elf32-jrisc

Contents of section \.text:
 f03000 98003020 00f09801 302000f0 d441e400  .*
 f03010 8e23e400 d020e400                    .*
Contents of section \.data:
 f03018 00f0301c 12345678 00000001           .*

Disassembly of section \.text:

00f03000 <_start>:
  f03000:	9800 3020 	movei	#\$f03020,r0
  f03004:	00f0[ ]*
  f03006:	9801 3020 	movei	#\$f03020,r1
  f0300a:	00f0[ ]*
  f0300c:	d441      	jr	ne,f03012 <near>
  f0300e:	e400      	nop
  f03010:	8e23      	moveq	#17,r3

00f03012 <near>:
  f03012:	e400      	nop
  f03014:	d020      	jump	t,\(r1\)
  f03016:	e400      	nop
#...
