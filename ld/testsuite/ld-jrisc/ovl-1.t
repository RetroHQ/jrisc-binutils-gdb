SECTIONS
{
  .text 0xF03000 : { *(.text) *(.text.leaf) *(.text.nonleaf) }
  OVERLAY 0xF03400 : AT (0x10000)
  {
    .ovl1 { *(.text.ovl1) }
    .ovl2 { *(.text.ovl2) }
  }
  .data 0x20000 : { *(.data) }
}
