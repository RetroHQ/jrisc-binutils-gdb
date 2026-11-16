/* THIS FILE IS GENERATED.  -*- buffer-read-only: t -*- vi:set ro:
  Original: jrisc-dsp.xml */

#include "osabi.h"
#include "target-descriptions.h"

const_target_desc_up tdesc_jrisc_dsp;
static void
initialize_tdesc_jrisc_dsp (void)
{
  target_desc_up result = allocate_target_description ();
  set_tdesc_architecture (result.get (), bfd_scan_arch ("jrisc:dsp"));

  struct tdesc_feature *feature;

  feature = tdesc_create_feature (result.get (), "org.gnu.gdb.jrisc.core");
  tdesc_type_with_fields *type_with_fields;
  type_with_fields = tdesc_create_flags (feature, "jrisc_flags", 4);
  tdesc_add_flag (type_with_fields, 0, "Z");
  tdesc_add_flag (type_with_fields, 1, "C");
  tdesc_add_flag (type_with_fields, 2, "N");
  tdesc_add_flag (type_with_fields, 3, "IMASK");
  tdesc_add_bitfield (type_with_fields, "INT_ENA", 4, 8);
  tdesc_add_flag (type_with_fields, 14, "REGPAGE");
  tdesc_add_flag (type_with_fields, 15, "DMAEN");
  tdesc_add_flag (type_with_fields, 16, "EXT1_ENA");

  tdesc_create_reg (feature, "r0", 0, 1, NULL, 32, "int");
  tdesc_create_reg (feature, "r1", 1, 1, NULL, 32, "int");
  tdesc_create_reg (feature, "r2", 2, 1, NULL, 32, "int");
  tdesc_create_reg (feature, "r3", 3, 1, NULL, 32, "int");
  tdesc_create_reg (feature, "r4", 4, 1, NULL, 32, "int");
  tdesc_create_reg (feature, "r5", 5, 1, NULL, 32, "int");
  tdesc_create_reg (feature, "r6", 6, 1, NULL, 32, "int");
  tdesc_create_reg (feature, "r7", 7, 1, NULL, 32, "int");
  tdesc_create_reg (feature, "r8", 8, 1, NULL, 32, "int");
  tdesc_create_reg (feature, "r9", 9, 1, NULL, 32, "int");
  tdesc_create_reg (feature, "r10", 10, 1, NULL, 32, "int");
  tdesc_create_reg (feature, "r11", 11, 1, NULL, 32, "int");
  tdesc_create_reg (feature, "r12", 12, 1, NULL, 32, "int");
  tdesc_create_reg (feature, "r13", 13, 1, NULL, 32, "int");
  tdesc_create_reg (feature, "r14", 14, 1, NULL, 32, "data_ptr");
  tdesc_create_reg (feature, "r15", 15, 1, NULL, 32, "data_ptr");
  tdesc_create_reg (feature, "r16", 16, 1, NULL, 32, "int");
  tdesc_create_reg (feature, "r17", 17, 1, NULL, 32, "int");
  tdesc_create_reg (feature, "r18", 18, 1, NULL, 32, "int");
  tdesc_create_reg (feature, "r19", 19, 1, NULL, 32, "int");
  tdesc_create_reg (feature, "r20", 20, 1, NULL, 32, "int");
  tdesc_create_reg (feature, "r21", 21, 1, NULL, 32, "int");
  tdesc_create_reg (feature, "r22", 22, 1, NULL, 32, "int");
  tdesc_create_reg (feature, "r23", 23, 1, NULL, 32, "int");
  tdesc_create_reg (feature, "r24", 24, 1, NULL, 32, "int");
  tdesc_create_reg (feature, "r25", 25, 1, NULL, 32, "int");
  tdesc_create_reg (feature, "r26", 26, 1, NULL, 32, "int");
  tdesc_create_reg (feature, "r27", 27, 1, NULL, 32, "int");
  tdesc_create_reg (feature, "r28", 28, 1, NULL, 32, "int");
  tdesc_create_reg (feature, "r29", 29, 1, NULL, 32, "code_ptr");
  tdesc_create_reg (feature, "r30", 30, 1, NULL, 32, "int");
  tdesc_create_reg (feature, "r31", 31, 1, NULL, 32, "int");
  tdesc_create_reg (feature, "pc", 64, 1, NULL, 32, "code_ptr");
  tdesc_create_reg (feature, "flags", 65, 1, NULL, 32, "jrisc_flags");

  feature = tdesc_create_feature (result.get (), "org.gnu.gdb.jrisc.altbank");
  tdesc_create_reg (feature, "ar0", 32, 1, "system", 32, "int");
  tdesc_create_reg (feature, "ar1", 33, 1, "system", 32, "int");
  tdesc_create_reg (feature, "ar2", 34, 1, "system", 32, "int");
  tdesc_create_reg (feature, "ar3", 35, 1, "system", 32, "int");
  tdesc_create_reg (feature, "ar4", 36, 1, "system", 32, "int");
  tdesc_create_reg (feature, "ar5", 37, 1, "system", 32, "int");
  tdesc_create_reg (feature, "ar6", 38, 1, "system", 32, "int");
  tdesc_create_reg (feature, "ar7", 39, 1, "system", 32, "int");
  tdesc_create_reg (feature, "ar8", 40, 1, "system", 32, "int");
  tdesc_create_reg (feature, "ar9", 41, 1, "system", 32, "int");
  tdesc_create_reg (feature, "ar10", 42, 1, "system", 32, "int");
  tdesc_create_reg (feature, "ar11", 43, 1, "system", 32, "int");
  tdesc_create_reg (feature, "ar12", 44, 1, "system", 32, "int");
  tdesc_create_reg (feature, "ar13", 45, 1, "system", 32, "int");
  tdesc_create_reg (feature, "ar14", 46, 1, "system", 32, "int");
  tdesc_create_reg (feature, "ar15", 47, 1, "system", 32, "int");
  tdesc_create_reg (feature, "ar16", 48, 1, "system", 32, "int");
  tdesc_create_reg (feature, "ar17", 49, 1, "system", 32, "int");
  tdesc_create_reg (feature, "ar18", 50, 1, "system", 32, "int");
  tdesc_create_reg (feature, "ar19", 51, 1, "system", 32, "int");
  tdesc_create_reg (feature, "ar20", 52, 1, "system", 32, "int");
  tdesc_create_reg (feature, "ar21", 53, 1, "system", 32, "int");
  tdesc_create_reg (feature, "ar22", 54, 1, "system", 32, "int");
  tdesc_create_reg (feature, "ar23", 55, 1, "system", 32, "int");
  tdesc_create_reg (feature, "ar24", 56, 1, "system", 32, "int");
  tdesc_create_reg (feature, "ar25", 57, 1, "system", 32, "int");
  tdesc_create_reg (feature, "ar26", 58, 1, "system", 32, "int");
  tdesc_create_reg (feature, "ar27", 59, 1, "system", 32, "int");
  tdesc_create_reg (feature, "ar28", 60, 1, "system", 32, "int");
  tdesc_create_reg (feature, "ar29", 61, 1, "system", 32, "int");
  tdesc_create_reg (feature, "ar30", 62, 1, "system", 32, "int");
  tdesc_create_reg (feature, "ar31", 63, 1, "system", 32, "int");

  feature = tdesc_create_feature (result.get (), "org.gnu.gdb.jrisc.dsp");
  tdesc_create_reg (feature, "mtxc", 66, 1, "system", 32, "int");
  tdesc_create_reg (feature, "mtxa", 67, 1, "system", 32, "data_ptr");
  tdesc_create_reg (feature, "end", 68, 1, "system", 32, "int");
  tdesc_create_reg (feature, "ctrl", 69, 1, "system", 32, "int");
  tdesc_create_reg (feature, "remain", 70, 1, "system", 32, "int");
  tdesc_create_reg (feature, "divctrl", 71, 1, "system", 32, "int");
  tdesc_create_reg (feature, "mod", 72, 1, "system", 32, "int");
  tdesc_create_reg (feature, "machi", 73, 1, "system", 32, "int");

  tdesc_jrisc_dsp = std::move (result);
}
