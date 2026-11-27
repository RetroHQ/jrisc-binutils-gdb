#name: jrisc overlay loaded inside another overlay region
#source: ovl-2.s
#ld: -T ovl-2.t
#error: .*overlay section \.ovl3 is loaded at 0xf03400, inside an overlay region
