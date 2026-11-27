/* Two overlay regions in the GPU local RAM, for overlay.s.  */
SECTIONS
{
  .data 0x20000 : { *(.data) }
  .text 0xF03000 : { *(.text) }
  OVERLAY 0xF03600 : AT (0x10000)
  {
    .ovl1 { *(.text.ovl1) }
    .ovl2 { *(.text.ovl2) }
  }
  OVERLAY 0xF03C00 : AT (0x11000)
  {
    .ovl3 { *(.text.ovl3) }
    .ovl4 { *(.text.ovl4) }
  }
}
