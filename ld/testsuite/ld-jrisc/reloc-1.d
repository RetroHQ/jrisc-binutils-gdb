#name: jrisc cross-object relocations
#source: reloc-1a.s
#source: reloc-1b.s
#source: reloc-1c.s
#ld:
#objdump: -d -s -j .text -j .data

.*:     file format elf32-jrisc

Contents of section \.text:
 f03000 98000008 00109801 00080010 d441e400  .*
 f03010 8e23e400 d020e400                    .*
Contents of section \.data:
 100000 00100004 12345678 00000001           .*

Disassembly of section \.text:

00f03000 <_start>:
  f03000:	9800 0008 	movei	#\$100008,r0
  f03004:	0010[ ]*
  f03006:	9801 0008 	movei	#\$100008,r1
  f0300a:	0010[ ]*
  f0300c:	d441      	jr	ne,f03012 <near>
  f0300e:	e400      	nop
  f03010:	8e23      	moveq	#17,r3

00f03012 <near>:
  f03012:	e400      	nop
  f03014:	d020      	jump	t,\(r1\)
  f03016:	e400      	nop
#...
