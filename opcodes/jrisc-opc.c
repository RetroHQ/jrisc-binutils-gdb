/* Atari Jaguar RISC (TOM GPU / JERRY DSP) opcode table.
   Copyright (C) 2026 Free Software Foundation, Inc.

   This file is part of the GNU opcodes library.

   This library is free software; you can redistribute it and/or modify
   it under the terms of the GNU General Public License as published by
   the Free Software Foundation; either version 3, or (at your option)
   any later version.

   It is distributed in the hope that it will be useful, but WITHOUT
   ANY WARRANTY; without even the implied warranty of MERCHANTABILITY
   or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public
   License for more details.

   You should have received a copy of the GNU General Public License
   along with this file; see the file COPYING.  If not, write to the
   Free Software Foundation, 51 Franklin Street - Fifth Floor, Boston,
   MA 02110-1301, USA.  */

#include "sysdep.h"
#include "opcode/jrisc.h"

#define G JRISC_GPU
#define D JRISC_DSP
#define B JRISC_BOTH

#define NONE		JRISC_FMT_NONE, JRISC_IMM_NONE, 0
#define RD		JRISC_FMT_RD, JRISC_IMM_NONE, 0
#define RS_RD		JRISC_FMT_RS_RD, JRISC_IMM_NONE, 0
#define IMM(k)		JRISC_FMT_IMM_RD, JRISC_IMM_##k, 0

/* Entries sharing a mnemonic must be adjacent; the assembler tries them
   in order.  Mnemonics follow Atari's MADMAC (and RMAC).  */

const struct jrisc_opcode jrisc_opcodes[] =
{
  { "add",     0, RS_RD,     B, 0 },
  { "addc",    1, RS_RD,     B, 0 },
  { "addq",    2, IMM (1_32), B, 0 },
  { "addqt",   3, IMM (1_32), B, 0 },
  { "sub",     4, RS_RD,     B, 0 },
  { "subc",    5, RS_RD,     B, 0 },
  { "subq",    6, IMM (1_32), B, 0 },
  { "subqt",   7, IMM (1_32), B, 0 },
  { "neg",     8, RD,        B, 0 },
  { "and",     9, RS_RD,     B, 0 },
  { "or",     10, RS_RD,     B, 0 },
  { "xor",    11, RS_RD,     B, 0 },
  { "not",    12, RD,        B, 0 },
  { "btst",   13, IMM (U5),  B, 0 },
  { "bset",   14, IMM (U5),  B, 0 },
  { "bclr",   15, IMM (U5),  B, 0 },
  { "mult",   16, RS_RD,     B, 0 },
  { "imult",  17, RS_RD,     B, 0 },
  { "imultn", 18, RS_RD,     B, 0 },
  { "resmac", 19, RD,        B, 0 },
  { "imacn",  20, RS_RD,     B, 0 },
  { "div",    21, RS_RD,     B, 0 },
  { "abs",    22, RD,        B, 0 },
  { "sh",     23, RS_RD,     B, 0 },
  { "shlq",   24, IMM (SUB32), B, 0 },
  { "shrq",   25, IMM (1_32), B, 0 },
  { "sha",    26, RS_RD,     B, 0 },
  { "sharq",  27, IMM (1_32), B, 0 },
  { "ror",    28, RS_RD,     B, 0 },
  { "rorq",   29, IMM (1_32), B, 0 },
  { "rolq",   29, IMM (SUB32), B, JRISC_F_ALIAS },
  { "cmp",    30, RS_RD,     B, 0 },
  { "cmpq",   31, IMM (S5),  B, 0 },
  { "sat8",   32, RD,        G, 0 },
  { "subqmod", 32, IMM (1_32), D, 0 },
  { "sat16",  33, RD,        G, 0 },
  { "sat16s", 33, RD,        D, 0 },
  { "move",   34, RS_RD,     B, 0 },
  { "move",   51, JRISC_FMT_PC_RD, JRISC_IMM_NONE, 0, B, 0 },
  { "moveq",  35, IMM (U5),  B, 0 },
  { "moveta", 36, RS_RD,     B, 0 },
  { "movefa", 37, RS_RD,     B, 0 },
  { "movei",  38, JRISC_FMT_MOVEI, JRISC_IMM_NONE, 0, B, JRISC_F_MOVEI },
  { "loadb",  39, JRISC_FMT_LOAD, JRISC_IMM_NONE, 0, B, JRISC_F_LOAD },
  { "loadw",  40, JRISC_FMT_LOAD, JRISC_IMM_NONE, 0, B, JRISC_F_LOAD },
  { "load",   41, JRISC_FMT_LOAD, JRISC_IMM_NONE, 0, B, JRISC_F_LOAD },
  { "load",   43, JRISC_FMT_LOAD_IDX_IMM, JRISC_IMM_IDX, 14, B, JRISC_F_LOAD },
  { "load",   44, JRISC_FMT_LOAD_IDX_IMM, JRISC_IMM_IDX, 15, B, JRISC_F_LOAD },
  { "load",   58, JRISC_FMT_LOAD_IDX_REG, JRISC_IMM_NONE, 14, B, JRISC_F_LOAD },
  { "load",   59, JRISC_FMT_LOAD_IDX_REG, JRISC_IMM_NONE, 15, B, JRISC_F_LOAD },
  { "loadp",  42, JRISC_FMT_LOAD, JRISC_IMM_NONE, 0, G, JRISC_F_LOAD },
  { "sat32s", 42, RD,        D, 0 },
  { "storeb", 45, JRISC_FMT_STORE, JRISC_IMM_NONE, 0, B, JRISC_F_STORE },
  { "storew", 46, JRISC_FMT_STORE, JRISC_IMM_NONE, 0, B, JRISC_F_STORE },
  { "store",  47, JRISC_FMT_STORE, JRISC_IMM_NONE, 0, B, JRISC_F_STORE },
  { "store",  49, JRISC_FMT_STORE_IDX_IMM, JRISC_IMM_IDX, 14, B, JRISC_F_STORE },
  { "store",  50, JRISC_FMT_STORE_IDX_IMM, JRISC_IMM_IDX, 15, B, JRISC_F_STORE },
  { "store",  60, JRISC_FMT_STORE_IDX_REG, JRISC_IMM_NONE, 14, B, JRISC_F_STORE },
  { "store",  61, JRISC_FMT_STORE_IDX_REG, JRISC_IMM_NONE, 15, B, JRISC_F_STORE },
  { "storep", 48, JRISC_FMT_STORE, JRISC_IMM_NONE, 0, G, JRISC_F_STORE },
  { "mirror", 48, RD,        D, 0 },
  { "jump",   52, JRISC_FMT_JUMP, JRISC_IMM_NONE, 0, B, JRISC_F_BRANCH },
  { "jr",     53, JRISC_FMT_JR, JRISC_IMM_NONE, 0, B, JRISC_F_BRANCH },
  { "mmult",  54, RS_RD,     B, 0 },
  { "mtoi",   55, RS_RD,     B, 0 },
  { "normi",  56, RS_RD,     B, 0 },
  { "nop",    57, NONE,      B, 0 },
  { "sat24",  62, RD,        G, 0 },
  { "pack",   63, JRISC_FMT_RD, JRISC_IMM_NONE, 0, G, 0 },
  { "unpack", 63, JRISC_FMT_RD, JRISC_IMM_NONE, 1, G, 0 },
  { "addqmod", 63, IMM (1_32), D, 0 },
};

const unsigned int jrisc_num_opcodes
  = sizeof (jrisc_opcodes) / sizeof (jrisc_opcodes[0]);

/* MADMAC condition names; the first spelling of each value is the
   canonical one used by the disassembler.  */

const struct jrisc_cond jrisc_conds[] =
{
  { "t",     0 },
  { "ne",    1 },
  { "eq",    2 },
  { "cc",    4 },
  { "hi",    5 },
  { "ncz",   6 },
  { "cs",    8 },
  { "cnz",   9 },
  { "cz",   10 },
  { "pl",   20 },
  { "nnnz", 21 },
  { "nnz",  22 },
  { "mi",   24 },
  { "n_nz", 25 },
  { "n_z",  26 },
  { "f",    31 },
  /* Alternative spellings.  */
  { "a",     0 },
  { "nz",    1 },
  { "z",     2 },
  { "nc",    4 },
  { "hs",    4 },
  { "ncnz",  5 },
  { "c",     8 },
  { "lo",    8 },
  { "nn",   20 },
  { "n",    24 },
};

const unsigned int jrisc_num_conds
  = sizeof (jrisc_conds) / sizeof (jrisc_conds[0]);

const struct jrisc_opcode *
jrisc_decode (unsigned int insn, unsigned int mach)
{
  unsigned int op = JRISC_OPCODE (insn);
  unsigned int i;

  for (i = 0; i < jrisc_num_opcodes; i++)
    {
      const struct jrisc_opcode *o = &jrisc_opcodes[i];

      if (o->opcode != op
	  || (o->mach & mach) == 0
	  || (o->flags & JRISC_F_ALIAS) != 0)
	continue;

      /* PACK and UNPACK are distinguished by reg1.  */
      if (op == 63 && o->format == JRISC_FMT_RD
	  && JRISC_REG1 (insn) != o->reg1)
	continue;

      return o;
    }

  return NULL;
}

const char *
jrisc_cond_name (unsigned int cc)
{
  unsigned int i;

  for (i = 0; i < jrisc_num_conds; i++)
    if (jrisc_conds[i].value == cc)
      return jrisc_conds[i].name;

  return NULL;
}

int
jrisc_decode_imm (unsigned int field, enum jrisc_imm kind)
{
  field &= 0x1f;

  switch (kind)
    {
    case JRISC_IMM_U5:
      return field;
    case JRISC_IMM_1_32:
    case JRISC_IMM_IDX:
      return field == 0 ? 32 : field;
    case JRISC_IMM_SUB32:
      return 32 - field;
    case JRISC_IMM_S5:
      return (field & 0x10) ? (int) field - 32 : (int) field;
    default:
      return 0;
    }
}
