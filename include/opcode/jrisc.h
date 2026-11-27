/* Atari Jaguar RISC (TOM GPU / JERRY DSP) opcode definitions.
   Copyright (C) 2026 Free Software Foundation, Inc.

   This file is part of GDB, GAS, and the GNU binutils.

   This program is free software; you can redistribute it and/or modify
   it under the terms of the GNU General Public License as published by
   the Free Software Foundation; either version 3 of the License, or
   (at your option) any later version.

   This program is distributed in the hope that it will be useful,
   but WITHOUT ANY WARRANTY; without even the implied warranty of
   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
   GNU General Public License for more details.

   You should have received a copy of the GNU General Public License
   along with this file; see the file COPYING.  If not, write to the
   Free Software Foundation, 51 Franklin Street - Fifth Floor, Boston,
   MA 02110-1301, USA.  */

#ifndef _OPCODE_JRISC_H
#define _OPCODE_JRISC_H

#ifdef __cplusplus
extern "C" {
#endif

/* Every instruction is one big-endian 16-bit word

     15      10 9     5 4     0
     +---------+-------+-------+
     | opcode  | reg1  | reg2  |
     +---------+-------+-------+

   reg1 is the source register or 5-bit immediate, reg2 the destination
   (or, for JUMP/JR, the condition code).  MOVEI is followed by a 32-bit
   immediate stored as two 16-bit words, low word first.  */

#define JRISC_OPCODE(insn)	(((insn) >> 10) & 0x3f)
#define JRISC_REG1(insn)	(((insn) >> 5) & 0x1f)
#define JRISC_REG2(insn)	((insn) & 0x1f)
#define JRISC_INSN(op, r1, r2) \
  ((unsigned short) ((((op) & 0x3f) << 10) | (((r1) & 0x1f) << 5) \
		     | ((r2) & 0x1f)))

/* Major opcodes referred to by name in the tools.  */
#define JRISC_OP_MOVE		34
#define JRISC_OP_MOVEI		38
#define JRISC_OP_LOAD		41
#define JRISC_OP_STORE		47
#define JRISC_OP_MOVE_PC	51
#define JRISC_OP_JUMP		52
#define JRISC_OP_JR		53
#define JRISC_OP_NOP		57

#define JRISC_NOP_INSN		JRISC_INSN (JRISC_OP_NOP, 0, 0)

/* Which cores an opcode table entry is valid for.  */
#define JRISC_GPU		0x1	/* TOM.  */
#define JRISC_DSP		0x2	/* JERRY.  */
#define JRISC_BOTH		(JRISC_GPU | JRISC_DSP)

/* Operand formats.  The names describe the assembler syntax.  */
enum jrisc_format
{
  JRISC_FMT_NONE,		/* nop			*/
  JRISC_FMT_RD,			/* op Rn		reg2 = Rn, reg1 fixed */
  JRISC_FMT_RS_RD,		/* op Rs,Rd		*/
  JRISC_FMT_IMM_RD,		/* op #n,Rd		reg1 = n (see imm) */
  JRISC_FMT_MOVEI,		/* movei #imm32,Rd	*/
  JRISC_FMT_PC_RD,		/* move pc,Rd		*/
  JRISC_FMT_LOAD,		/* op (Rs),Rd		*/
  JRISC_FMT_LOAD_IDX_IMM,	/* load (r14+n),Rd	base from base_reg */
  JRISC_FMT_LOAD_IDX_REG,	/* load (r14+Rs),Rd	*/
  JRISC_FMT_STORE,		/* op Rd,(Rs)		reg1 = Rs, reg2 = Rd */
  JRISC_FMT_STORE_IDX_IMM,	/* store Rd,(r14+n)	*/
  JRISC_FMT_STORE_IDX_REG,	/* store Rd,(r14+Rs)	*/
  JRISC_FMT_JUMP,		/* jump cc,(Rs)		reg1 = Rs, reg2 = cc */
  JRISC_FMT_JR			/* jr cc,label		reg1 = disp, reg2 = cc */
};

/* Encodings of 5-bit immediates in the reg1 field.  */
enum jrisc_imm
{
  JRISC_IMM_NONE,
  JRISC_IMM_U5,			/* 0..31, stored as is.  */
  JRISC_IMM_1_32,		/* 1..32, 32 stored as 0.  */
  JRISC_IMM_SUB32,		/* 1..32, stored as 32-n (SHLQ, ROLQ).  */
  JRISC_IMM_S5,			/* -16..15 two's complement (CMPQ).  */
  JRISC_IMM_IDX			/* 1..32 longwords, 32 stored as 0.  */
};

/* Instruction properties used for hazard checking and analysis.  */
#define JRISC_F_BRANCH	0x01	/* JUMP/JR: has a delay slot.  */
#define JRISC_F_MOVEI	0x02	/* 48-bit MOVEI.  */
#define JRISC_F_ALIAS	0x04	/* Assembler-only spelling, never printed.  */
#define JRISC_F_LOAD	0x08	/* Reads memory.  */
#define JRISC_F_STORE	0x10	/* Writes memory.  */

struct jrisc_opcode
{
  const char *name;
  unsigned char opcode;		/* Major opcode, 0..63.  */
  unsigned char format;		/* enum jrisc_format.  */
  unsigned char imm;		/* enum jrisc_imm.  */
  unsigned char reg1;		/* Fixed reg1 value (PACK/UNPACK) or
				   index base register (14/15).  */
  unsigned char mach;		/* JRISC_GPU / JRISC_DSP.  */
  unsigned char flags;		/* JRISC_F_*.  */
};

extern const struct jrisc_opcode jrisc_opcodes[];
extern const unsigned int jrisc_num_opcodes;

/* Condition code names.  Several names may share a value; the first
   entry for a value is the one the disassembler prints.  */
struct jrisc_cond
{
  const char *name;
  unsigned char value;
};

extern const struct jrisc_cond jrisc_conds[];
extern const unsigned int jrisc_num_conds;

/* Find the table entry decoding INSN for the cores in MACH (a mask of
   JRISC_GPU/JRISC_DSP), or NULL.  */
extern const struct jrisc_opcode *jrisc_decode (unsigned int insn,
						unsigned int mach);

/* Return the printable name of condition code CC, or NULL.  */
extern const char *jrisc_cond_name (unsigned int cc);

/* Decode a 5-bit immediate field according to KIND.  */
extern int jrisc_decode_imm (unsigned int field, enum jrisc_imm kind);

/* ABI, shared by GDB and GCC.  The stack and frame pointers are r15 and
   r14 because those are the only registers with base+offset
   addressing.  */
#define JRISC_FP_REGNUM		14	/* Frame pointer.  */
#define JRISC_SP_REGNUM		15	/* Stack pointer, grows down.  */
#define JRISC_ASM_TEMP_REGNUM	28	/* Used by gas/ld for long jumps.  */
#define JRISC_DRAM_SP_REGNUM	27	/* Stack pointer in main RAM.  */
#define JRISC_LR_REGNUM		29	/* Return address.  */
/* r30 and r31 are reserved for interrupt handlers.  */
#define JRISC_FIRST_ARG_REGNUM	0
#define JRISC_LAST_ARG_REGNUM	5
#define JRISC_RETVAL_REGNUM	0

/* DWARF register numbers.  */
#define JRISC_DWARF_R0		0	/* r0..r31 of the active bank.  */
#define JRISC_DWARF_ALT_R0	32	/* r0..r31 of the other bank.  */
#define JRISC_DWARF_PC		64
#define JRISC_DWARF_FLAGS	65

#ifdef __cplusplus
}
#endif

#endif /* _OPCODE_JRISC_H */
