#name: jrisc --jaguar-object for the DSP with --jaguar-prefix
#source: jagobj-1.s
#as: -mdsp
#ld: -m elf32jrisc_dsp --jaguar-object --jaguar-prefix=snd_ --dram-stack-size=0x400
#readelf: -SsW

#...
  \[ 1\] \.jaguar\.image\.snd_ +PROGBITS +00000000 [0-9a-f]+ 00002c 00 WAX .*
#...
  \[ *[0-9]+\] \.jaguar\.stack\.snd_ +NOBITS +00000000 [0-9a-f]+ 000400 00  WA .*
#...
 +[0-9]+: 00000000 +0 FUNC +GLOBAL DEFAULT +1 snd__start
 +[0-9]+: 00000400 +0 NOTYPE +GLOBAL DEFAULT +[0-9]+ snd___dram_stack
#...
 +[0-9]+: 00f1b000 +0 NOTYPE +GLOBAL DEFAULT +ABS __snd_entry
#pass
