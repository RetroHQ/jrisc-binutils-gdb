#name: jrisc automatic overlays: stubs in main RAM
#source: auto-1.s
#ld:
#objdump: -d -j .ovl.stubs

.*:     file format elf32-jrisc


Disassembly of section \.ovl\.stubs:

00100000 <\.ovl\.stubs>:
  100000:	9806 .... 	movei	#\$[12]f030f8,r6
  100004:	..f0 
  100006:	9807 .... 	movei	#\$f030..,r7
  10000a:	00f0 
  10000c:	d0e0      	jump	t,\(r7\)
  10000e:	e400      	nop
  100010:	9806 .... 	movei	#\$[12]f030f8,r6
  100014:	..f0 
  100016:	9807 .... 	movei	#\$f030..,r7
  10001a:	00f0 
  10001c:	d0e0      	jump	t,\(r7\)
  10001e:	e400      	nop
