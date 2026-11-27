#name: jrisc --jaguar-object relocations
#source: jagobj-1.s
#ld: --jaguar-object
#readelf: -rW

Relocation section '\.rela\.jaguar\.image\.gpu_' at offset 0x[0-9a-f]+ contains 4 entries:
 Offset     Info    Type                Sym\. Value  Symbol's Name \+ Addend
00000002  [0-9a-f]+2b R_68K_32_SWAPPED       00000000   \.jaguar\.stack\.gpu_ \+ 20000000
00000008  [0-9a-f]+2b R_68K_32_SWAPPED       00000000   frame_count \+ 0
0000000e  [0-9a-f]+2b R_68K_32_SWAPPED       00000000   \.jaguar\.data\.gpu_ \+ 0
0000001a  [0-9a-f]+2b R_68K_32_SWAPPED       00000000   \.jaguar\.bss\.gpu_ \+ 40000

Relocation section '\.rela\.jaguar\.data\.gpu_' at offset 0x[0-9a-f]+ contains 2 entries:
 Offset     Info    Type                Sym\. Value  Symbol's Name \+ Addend
00000000  [0-9a-f]+01 R_68K_32               00000000   frame_count \+ 8
00000004  [0-9a-f]+01 R_68K_32               00000000   \.jaguar\.data\.gpu_ \+ 0
