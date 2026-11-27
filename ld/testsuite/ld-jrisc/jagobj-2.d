#name: jrisc --jaguar-object symbols and sections
#source: jagobj-1.s
#ld: --jaguar-object
#nm: -n

#...
00000000 t _start
#...
00000000 T gpu__start
00000000 B gpu_buf
00000000 D gpu_counter
00000004 d table
#...
00000010 B gpu__end
00000028 t flag
00000028 T gpu_flag
#...
00002000 B gpu___dram_stack
00f03000 A __gpu_entry
00f03000 A __gpu_image_dest
#pass
