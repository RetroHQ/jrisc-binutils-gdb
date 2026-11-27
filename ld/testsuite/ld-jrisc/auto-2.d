#name: jrisc automatic overlays with an overlay (N) group
#source: auto-2.s
#ld:
#objdump: -h

.*:     file format elf32-jrisc

Sections:
Idx Name .*
#...
  [0-9] \.ovly1 +00000008  00f030f8  00100070  .*
                  CONTENTS, ALLOC, LOAD, READONLY, CODE
  [0-9] \.ovly2 +00000bcc  00f030f8  00100078  .*
                  CONTENTS, ALLOC, LOAD, READONLY, CODE
  [0-9] \.ovly3 +00000bcc  00f030f8  00100c44  .*
                  CONTENTS, ALLOC, LOAD, READONLY, CODE
#pass
