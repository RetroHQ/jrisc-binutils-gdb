#name: jrisc GPU and DSP objects cannot be mixed
#source: gpu.s
#source: dsp.s -mdsp
#ld:
#error: .*jrisc:dsp architecture of input file `.*' is incompatible with jrisc:gpu output.*
