#name: jrisc overlay stubs
#source: ovl-1.s
#ld: -T ovl-1.t
#objdump: -d
#warning: .*dot moved backwards.*

.*:     file format elf32-jrisc


Disassembly of section \.text:

00f03000 <_start>:
  f03000:	cc1d      	move	pc,r29
  f03002:	981c 3114 	movei	#\$f03114,r28
  f03006:	00f0 
  f03008:	d380      	jump	t,\(r28\)
  f0300a:	099d      	addq	#12,r29
  f0300c:	cc1d      	move	pc,r29
  f0300e:	981c 3026 	movei	#\$f03026,r28
  f03012:	00f0 
  f03014:	d380      	jump	t,\(r28\)
  f03016:	099d      	addq	#12,r29
  f03018:	9800 3114 	movei	#\$f03114,r0
#...
00f03038 <__ovly_call>:
#...
00f0309c <__ovly_return>:
#...
00f0310e <_ovly_debug_event>:
  f0310e:	e400      	nop
  f03110:	d1a0      	jump	t,\(r13\)
  f03112:	e400      	nop
  f03114:	9806 3400 	movei	#\$1f03400,r6
  f03118:	01f0 
  f0311a:	9807 3038 	movei	#\$f03038,r7
  f0311e:	00f0 
  f03120:	d0e0      	jump	t,\(r7\)
  f03122:	e400      	nop
  f03124:	9806 343a 	movei	#\$1f0343a,r6
  f03128:	01f0 
  f0312a:	9807 3038 	movei	#\$f03038,r7
  f0312e:	00f0 
  f03130:	d0e0      	jump	t,\(r7\)
  f03132:	e400      	nop

Disassembly of section \.ovl1:

00f03400 <a1>:
  f03400:	cc1d      	move	pc,r29
  f03402:	981c 343a 	movei	#\$f0343a,r28
  f03406:	00f0 
  f03408:	d380      	jump	t,\(r28\)
  f0340a:	099d      	addq	#12,r29
  f0340c:	cc1d      	move	pc,r29
  f0340e:	981c 343e 	movei	#\$f0343e,r28
  f03412:	00f0 
  f03414:	d380      	jump	t,\(r28\)
  f03416:	099d      	addq	#12,r29
  f03418:	cc1d      	move	pc,r29
  f0341a:	981c 3022 	movei	#\$f03022,r28
  f0341e:	00f0 
  f03420:	d380      	jump	t,\(r28\)
  f03422:	099d      	addq	#12,r29
  f03424:	cc1d      	move	pc,r29
  f03426:	981c 344e 	movei	#\$f0344e,r28
  f0342a:	00f0 
  f0342c:	d380      	jump	t,\(r28\)
  f0342e:	099d      	addq	#12,r29
  f03430:	9800 3436 	movei	#\$f03436,r0
  f03434:	00f0 
  f03436:	d3a0      	jump	t,\(r29\)
  f03438:	e400      	nop

00f0343a <b1>:
  f0343a:	d3a0      	jump	t,\(r29\)
  f0343c:	e400      	nop
  f0343e:	9806 3400 	movei	#\$2f03400,r6
  f03442:	02f0 
  f03444:	9807 3038 	movei	#\$f03038,r7
  f03448:	00f0 
  f0344a:	d0e0      	jump	t,\(r7\)
  f0344c:	e400      	nop
  f0344e:	9806 3026 	movei	#\$f03026,r6
  f03452:	00f0 
  f03454:	9807 3038 	movei	#\$f03038,r7
  f03458:	00f0 
  f0345a:	d0e0      	jump	t,\(r7\)
  f0345c:	e400      	nop
	\.\.\.

Disassembly of section \.ovl2:

00f03400 <a2>:
  f03400:	9801 3124 	movei	#\$f03124,r1
#pass
