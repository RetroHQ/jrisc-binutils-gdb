#name: jrisc overlay manager symbols
#source: ovl-1.s
#ld: -T ovl-1.t
#nm: -n
#warning: .*dot moved backwards.*

0+20008 D _novlys
0+2000c D _ovly_table
0+2002c D _ovly_region_of
0+20034 D _novly_regions
0+20038 D _ovly_regions
0+f03000 T _start
0+f03022 t leaf
0+f03026 t nonleaf
0+f03038 T __ovly_call
0+f0309c T __ovly_return
0+f0310e T _ovly_debug_event
0+f03400 t a1
0+f03400 t a2
0+f0343a t b1
