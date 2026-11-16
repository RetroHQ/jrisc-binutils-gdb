; With -mrelax, differences between code labels become DIFF relocs.
	.text
a:	nop
b:	nop
	.long	b - a
	.word	a - b
	.byte	b - a
