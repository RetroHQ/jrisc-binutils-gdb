#name: jrisc automatic overlays: functions too large for the region
#source: auto-1.s
#ld: --reserved-space=0xc00
#error: .*4 functions are larger than the overlay region \(260 bytes\), the largest being \.text\.a in .*auto-1\.o \(1516 bytes\)\n.*cannot fit the program in local RAM.*\n.*cannot make overlays
