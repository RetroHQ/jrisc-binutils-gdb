#name: jrisc --jaguar-object with overlays
#source: auto-1.s
#ld: --jaguar-object
#readelf: -rW

Relocation section '\.rela\.jaguar\.image\.gpu_' at offset 0x[0-9a-f]+ contains 6 entries:
 Offset     Info    Type                Sym\. Value  Symbol's Name \+ Addend
00000004  [0-9a-f]+2b R_68K_32_SWAPPED       00000000   \.jaguar\.data\.gpu_ \+ 0
00000010  [0-9a-f]+2b R_68K_32_SWAPPED       00000000   \.jaguar\.data\.gpu_ \+ 100000
00000026  [0-9a-f]+2b R_68K_32_SWAPPED       00000000   \.jaguar\.data\.gpu_ \+ 500000
0000006a  [0-9a-f]+2b R_68K_32_SWAPPED       00000000   \.jaguar\.data\.gpu_ \+ 140000
0000009e  [0-9a-f]+2b R_68K_32_SWAPPED       00000000   \.jaguar\.data\.gpu_ \+ 240000
000000aa  [0-9a-f]+2b R_68K_32_SWAPPED       00000000   \.jaguar\.data\.gpu_ \+ 440000

Relocation section '\.rela\.jaguar\.data\.gpu_' at offset 0x[0-9a-f]+ contains 4 entries:
 Offset     Info    Type                Sym\. Value  Symbol's Name \+ Addend
0000002c  [0-9a-f]+01 R_68K_32               00000000   __gpu_ovly0_load \+ 0
00000044  [0-9a-f]+01 R_68K_32               00000000   \.jaguar\.data\.gpu_ \+ 50
0000003c  [0-9a-f]+01 R_68K_32               00000000   __gpu_ovly1_load \+ 0
00000048  [0-9a-f]+01 R_68K_32               00000000   \.jaguar\.data\.gpu_ \+ 50
