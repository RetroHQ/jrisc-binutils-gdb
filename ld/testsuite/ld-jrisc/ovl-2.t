SECTIONS
{
  .text 0xF03000 : { *(.text) }
  OVERLAY 0xF03400 : AT (0x10000)
  {
    .ovl1 { *(.text.ovl1) }
    .ovl2 { *(.text.ovl2) }
  }
  /* Loaded where the first region runs.  */
  OVERLAY 0xF03800 : AT (0xF03400)
  {
    .ovl3 { *(.text.ovl3) }
    .ovl4 { *(.text.ovl4) }
  }
}
