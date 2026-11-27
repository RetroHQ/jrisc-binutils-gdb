#name: jrisc automatic overlays
#source: auto-1.s
#ld:
#objdump: -h

.*:     file format elf32-jrisc

Sections:
Idx Name .*
  0 \.text +000000f8  00f03000  00f03000  .*
                  CONTENTS, ALLOC, LOAD, READONLY, CODE
#...
  [0-9] \.ovly1 +00000bcc  00f030f8  0010005c  .*
                  CONTENTS, ALLOC, LOAD, READONLY, CODE
  [0-9] \.ovly2 +00000bcc  00f030f8  00100c28  .*
                  CONTENTS, ALLOC, LOAD, READONLY, CODE
  [0-9] \.ovl\.stubs +00000020  00100000  00100000  .*  2\*\*2
                  CONTENTS, ALLOC, LOAD, READONLY, CODE
#pass
