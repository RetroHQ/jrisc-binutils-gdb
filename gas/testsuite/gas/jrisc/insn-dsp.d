#as: -mdsp
#objdump: -d
#name: jrisc DSP instructions


.*:     file format elf32-jrisc


Disassembly of section \.text:

00000000 <\.text>:
   0:	8021      	subqmod	#1,r1
   2:	8001      	subqmod	#32,r1
   4:	8402      	sat16s	r2
   6:	a803      	sat32s	r3
   8:	c004      	mirror	r4
   a:	fca5      	addqmod	#5,r5
   c:	fc05      	addqmod	#32,r5
   e:	50c7      	imacn	r6,r7
  10:	4c08      	resmac	r8
  12:	e400      	nop

