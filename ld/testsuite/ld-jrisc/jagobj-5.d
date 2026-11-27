#name: jrisc --jaguar-object with an unsupported relocation
#source: jagobj-5.s
#ld: --jaguar-object
#error: .*R_JRISC_JR relocation against `elsewhere' cannot be kept in a 68000 object.*
