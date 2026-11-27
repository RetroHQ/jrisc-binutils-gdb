#name: jrisc overlays without calls into them need no manager
#source: ovl-3.s
#ld: -T ovl-1.t
#nm: -n

0+f03000 T _start
0+f03400 t a1
0+f03400 t a2
