#name: jrisc --overlay-stubs with a bad value
#source: auto-1.s
#ld: --overlay-stubs=dram
#error: .*--overlay-stubs must be main or local: dram
