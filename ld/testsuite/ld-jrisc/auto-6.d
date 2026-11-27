#name: jrisc automatic overlays with stubs in local RAM
#source: auto-1.s
#ld: --overlay-stubs=local
#objdump: -h

.*:     file format elf32-jrisc

Sections:
Idx Name .*
  0 \.text +00000118  00f03000  00f03000  .*
                  CONTENTS, ALLOC, LOAD, READONLY, CODE
#...
  [0-9] \.ovly1 +00000bcc  00f03118  .*
                  CONTENTS, ALLOC, LOAD, READONLY, CODE
  [0-9] \.ovly2 +00000bcc  00f03118  .*
                  CONTENTS, ALLOC, LOAD, READONLY, CODE
#failif
.*\.ovl\.stubs.*
