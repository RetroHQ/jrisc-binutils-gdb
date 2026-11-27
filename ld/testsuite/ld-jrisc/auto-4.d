#name: jrisc no automatic overlays for code outside local RAM
#source: auto-1.s
#ld: -Ttext=0x4000
#nm: -n
#failif
#...
.* __ovly_call
#...
