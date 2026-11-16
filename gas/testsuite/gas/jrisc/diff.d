#as: -mrelax
#objdump: -r
#name: jrisc DIFF relocs


.*:     file format elf32-jrisc

RELOCATION RECORDS FOR \[\.text\]:
OFFSET   TYPE              VALUE
00000004 R_JRISC_DIFF32    \.text\+0x00000002
00000008 R_JRISC_DIFF16    \.text
0000000a R_JRISC_DIFF8     \.text\+0x00000002



