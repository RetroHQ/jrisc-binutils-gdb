
.*:     file format elf32-m68k

Sections:
Idx Name +Size +VMA +LMA +File off +Algn
  0 \.data +0000000c  00004000  0080002c  .*
                  CONTENTS, ALLOC, LOAD, DATA
  1 \.bss +00000010  0000400c  00800038  .*
                  ALLOC
  2 \.jaguar\.stacks 00002000  0000401c  00800048  .*
                  ALLOC
  3 \.jaguar\.image\.gpu_ 0000002c  00f03000  00800000  .*
                  CONTENTS, ALLOC, LOAD, CODE
#pass
