#name: jrisc overlay tables and function pointers
#source: ovl-1.s
#ld: -T ovl-1.t
#objdump: -s -j .data
#warning: .*dot moved backwards.*

.*:     file format elf32-jrisc

Contents of section \.data:
 20000 00f03114 00f03022 00000002 00f03400  .*
 20010 00000060 00010000 00000000 00f03400  .*
 20020 0000000c 00010060 00000000 00020038  .*
 20030 00020038 00000001 00f03400 00f03460  .*
 20040 00000000                             .*
