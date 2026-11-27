/* Two overlay regions in the DSP local RAM, for overlay.s.  */
SECTIONS
{
  .data 0x20000 : { *(.data) }
  .text 0xF1B000 : { *(.text) }
  OVERLAY 0xF1B800 : AT (0x10000)
  {
    .ovl1 { *(.text.ovl1) }
    .ovl2 { *(.text.ovl2) }
  }
  OVERLAY 0xF1C800 : AT (0x11000)
  {
    .ovl3 { *(.text.ovl3) }
    .ovl4 { *(.text.ovl4) }
  }
}
