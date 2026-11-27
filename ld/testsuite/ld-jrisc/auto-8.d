#name: jrisc DSP overlay manager: word stores and loads to main RAM
#source: auto-1.s
#as: -mdsp
#ld: -m elf32jrisc_dsp --reserved-space=0x1000
#objdump: -d

.*:     file format elf32-jrisc

#...
[0-9a-f]+ <__ovly_call>:
#...
 +[0-9a-f]+:	8bac      	move	r29,r12
 +[0-9a-f]+:	660c      	shrq	#16,r12
 +[0-9a-f]+:	bb6c      	storew	r12,\(r27\)
 +[0-9a-f]+:	8b6c      	move	r27,r12
 +[0-9a-f]+:	084c      	addq	#2,r12
 +[0-9a-f]+:	b99d      	storew	r29,\(r12\)
#...
 +[0-9a-f]+:	894c      	move	r10,r12
 +[0-9a-f]+:	660c      	shrq	#16,r12
 +[0-9a-f]+:	b96c      	storew	r12,\(r11\)
 +[0-9a-f]+:	896c      	move	r11,r12
 +[0-9a-f]+:	084c      	addq	#2,r12
 +[0-9a-f]+:	b98a      	storew	r10,\(r12\)
#...
 +[0-9a-f]+:	8989      	move	r12,r9
 +[0-9a-f]+:	6609      	shrq	#16,r9
 +[0-9a-f]+:	b969      	storew	r9,\(r11\)
 +[0-9a-f]+:	8969      	move	r11,r9
 +[0-9a-f]+:	0849      	addq	#2,r9
 +[0-9a-f]+:	b92c      	storew	r12,\(r9\)
#...
 +[0-9a-f]+:	a16c      	loadw	\(r11\),r12
 +[0-9a-f]+:	084b      	addq	#2,r11
 +[0-9a-f]+:	a16a      	loadw	\(r11\),r10
 +[0-9a-f]+:	084b      	addq	#2,r11
 +[0-9a-f]+:	620c      	shlq	#16,r12
 +[0-9a-f]+:	294c      	or	r10,r12
#...
 +[0-9a-f]+:	88e9      	move	r7,r9
 +[0-9a-f]+:	6609      	shrq	#16,r9
 +[0-9a-f]+:	b949      	storew	r9,\(r10\)
 +[0-9a-f]+:	8949      	move	r10,r9
 +[0-9a-f]+:	0849      	addq	#2,r9
 +[0-9a-f]+:	b927      	storew	r7,\(r9\)
#...
 +[0-9a-f]+:	8989      	move	r12,r9
 +[0-9a-f]+:	6609      	shrq	#16,r9
 +[0-9a-f]+:	b969      	storew	r9,\(r11\)
 +[0-9a-f]+:	8969      	move	r11,r9
 +[0-9a-f]+:	0849      	addq	#2,r9
 +[0-9a-f]+:	b92c      	storew	r12,\(r9\)
#pass
