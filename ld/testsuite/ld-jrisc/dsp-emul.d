#name: jrisc DSP emulation
#as: -mdsp
#ld: -m elf32jrisc_dsp
#objdump: -d

.*:     file format elf32-jrisc


Disassembly of section \.text:

00f1b000 <_start>:
  f1b000:	9800 b000 	movei	#\$f1b000,r0
  f1b004:	00f1[ ]*
  f1b006:	d780      	jr	t,f1b000 <_start>
  f1b008:	e400      	nop
