/* Simulator for the Atari Jaguar RISC processors: the GPU in TOM and the
   DSP in JERRY.

   Copyright (C) 2026 Free Software Foundation, Inc.

   This file is part of simulators.

   This program is free software; you can redistribute it and/or modify
   it under the terms of the GNU General Public License as published by
   the Free Software Foundation; either version 3 of the License, or
   (at your option) any later version.

   This program is distributed in the hope that it will be useful,
   but WITHOUT ANY WARRANTY; without even the implied warranty of
   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
   GNU General Public License for more details.

   You should have received a copy of the GNU General Public License
   along with this program.  If not, see <http://www.gnu.org/licenses/>.  */

/* This is an instruction-level simulator for testing the toolchain.  It
   models the instruction set, the flags, delay slots, the divide unit,
   the multiply accumulator, both register banks and the 32-bit-only
   local RAM.  It does not model timing, the pipeline and its hazards,
   interrupts, or the rest of the Jaguar (blitter, object processor,
   68000).

   Memory map:

     0x000000-0x1fffff  main DRAM (2MB)
     0x800000-0xdfffff  cartridge space (writable here)
     0xf02100-0xf0211f  GPU control registers
     0xf03000-0xf03fff  GPU local RAM
     0xf1a100-0xf1a123  DSP control registers
     0xf1b000-0xf1cfff  DSP local RAM
     0xf0fff0           simulator console: a store writes its low byte
			to standard output
     0xf0fff4           simulator exit: a store ends the program with
			that exit status

   Only the control registers of the core being simulated exist.  Local
   RAM can only be accessed as longs: LOADB and LOADW return the whole
   long containing the address, and STOREB and STOREW write a long
   holding the zero-extended value.  The simulator warns about these
   accesses unless --no-local-ram-warnings is given.

   Code normally runs from the core's own local RAM.  The cores can
   execute from main RAM too, slowly, but only if every JUMP and JR
   there is at a long-aligned address.  The simulator allows that only
   for the linker's overlay stubs (section .ovl.stubs of the program):
   fetching an instruction anywhere else outside local RAM stops the
   program with SIGSEGV, and so does a JUMP or JR in main RAM that is
   not long aligned.  --allow-dram-execution lifts both restrictions,
   for running programs linked entirely into main RAM.

   --jaguar-core=gpu or dsp runs that core's part of a Jaguar program:
   a 68000 ELF from ld -m m68kjaguar, holding the GPU and DSP programs
   linked with --jaguar-object.  The 68000 is not simulated; instead,
   when the program starts, the simulator does what its startup code
   would: it copies .data to where it runs (__data_start) if it was
   loaded elsewhere (__data_load), copies the core's image to local RAM
   (__gpu_image_start to __gpu_image_end, to __gpu_image_dest) and
   starts the core at __gpu_entry.  The core's overlay stubs are between
   __gpu_stubs_start and __gpu_stubs_end.  The symbols' prefix is gpu_
   or dsp_, or that given with --jaguar-prefix, as for the linker.

   The program stops when it clears GO in G_CTRL or D_CTRL; the exit
   status is then r0.

   There is no breakpoint instruction.  GDB's breakpoints write
   0xe7ff, a NOP with both register fields set, which no tool generates;
   the simulator stops with SIGTRAP when it executes one.  */

/* This must come before any other includes.  */
#include "defs.h"

#include <stdlib.h>
#include <string.h>

#include "bfd.h"
#include "sim/callback.h"
#include "libiberty.h"
#include "sim/sim.h"

#include "sim-main.h"
#include "sim-options.h"
#include "sim-signal.h"

#include "jrisc-sim.h"

#define MAIN_RAM	0x000000
#define MAIN_RAM_SIZE	0x200000
#define CART		0x800000
#define CART_SIZE	0x600000
#define GPU_RAM		0xf03000
#define GPU_RAM_SIZE	0x1000
#define DSP_RAM		0xf1b000
#define DSP_RAM_SIZE	0x2000
#define GPU_REGS	0xf02100
#define DSP_REGS	0xf1a100
#define SIM_CONSOLE	0xf0fff0
#define SIM_EXIT	0xf0fff4

/* Offsets of the control registers from GPU_REGS or DSP_REGS.  */
#define R_FLAGS		0x00
#define R_MTXC		0x04
#define R_MTXA		0x08
#define R_END		0x0c
#define R_PC		0x10
#define R_CTRL		0x14
#define R_HIDATA	0x18	/* GPU HIDATA, DSP MOD (write only).  */
#define R_DIVCTRL	0x1c	/* Write: DIVCTRL.  Read: REMAIN.  */
#define R_MACHI		0x20	/* DSP only, read only.  */

#define FLAG_REGPAGE	(1u << 14)
#define CTRL_GO		1u

/* GDB's breakpoint: NOP with both register fields set.  */
#define JRISC_BREAKPOINT_INSN	0xe7ff

static bool local_ram_warnings = true;
static bool allow_dram_execution = false;

/* The program's overlay stubs in main RAM, which may be executed.  */
static uint32_t dram_code_start, dram_code_end;

/* --jaguar-core: which core of a Jaguar program to run, or -1 for a
   program for one core.  */
enum { JAGUAR_NONE = -1, JAGUAR_GPU, JAGUAR_DSP };
static int jaguar_core = JAGUAR_NONE;
static char *jaguar_prefix;

static void
write_flags (struct jrisc_cpu_state *js, uint32_t v)
{
  int page = (v & FLAG_REGPAGE) != 0;

  js->z = v & 1;
  js->c = (v >> 1) & 1;
  js->n = (v >> 2) & 1;
  js->flags_hi = v & ~7u;
  js->r = js->bank[page];
  js->alt = js->bank[!page];
}

static uint32_t
read_flags (const struct jrisc_cpu_state *js)
{
  return js->flags_hi | (js->n << 2) | (js->c << 1) | js->z;
}

static bool
local_ram_p (uint32_t addr)
{
  return ((addr >= GPU_RAM && addr < GPU_RAM + GPU_RAM_SIZE)
	  || (addr >= DSP_RAM && addr < DSP_RAM + DSP_RAM_SIZE));
}

/* Whether ADDR is in the local RAM of the core being simulated, the
   only memory it can execute code from.  */

static bool
own_local_ram_p (const struct jrisc_cpu_state *js, uint32_t addr)
{
  if (js->dsp)
    return addr >= DSP_RAM && addr < DSP_RAM + DSP_RAM_SIZE;
  return addr >= GPU_RAM && addr < GPU_RAM + GPU_RAM_SIZE;
}

static uint32_t
regs_base (const struct jrisc_cpu_state *js)
{
  return js->dsp ? DSP_REGS : GPU_REGS;
}

/* Read the control register at ADDR into *V; return false if ADDR is not
   one.  */

static bool
ctrl_read (sim_cpu *cpu, sim_cia cia, uint32_t addr, uint32_t *v)
{
  struct jrisc_cpu_state *js = JRISC_SIM_CPU (cpu);
  uint32_t base = regs_base (js);

  if (addr < base || addr >= base + (js->dsp ? 0x24 : 0x20))
    return false;
  switch (addr - base)
    {
    case R_FLAGS: *v = read_flags (js); break;
    case R_MTXC: *v = js->mtxc; break;
    case R_MTXA: *v = js->mtxa; break;
    case R_END: *v = js->end; break;
    case R_PC: *v = cia; break;
    case R_CTRL: *v = js->ctrl; break;
    case R_HIDATA: *v = js->dsp ? 0 : js->hidata; break;
    case R_DIVCTRL: *v = js->remain; break;
    case R_MACHI: *v = (uint32_t) (int32_t) (js->acc >> 32); break;
    default: *v = 0; break;
    }
  return true;
}

/* Write V to the control register or simulator port at ADDR; return
   false if ADDR is neither.  */

static bool
ctrl_write (sim_cpu *cpu, sim_cia cia, uint32_t addr, uint32_t v)
{
  struct jrisc_cpu_state *js = JRISC_SIM_CPU (cpu);
  SIM_DESC sd = CPU_STATE (cpu);
  uint32_t base = regs_base (js);

  if (addr == SIM_CONSOLE)
    {
      char ch = v & 0xff;
      sim_io_write_stdout (sd, &ch, 1);
      return true;
    }
  if (addr == SIM_EXIT)
    sim_engine_halt (sd, cpu, NULL, js->pc, sim_exited, v);
  if (addr < base || addr >= base + 0x20)
    return false;
  switch (addr - base)
    {
    case R_FLAGS: write_flags (js, v); break;
    case R_MTXC: js->mtxc = v; break;
    case R_MTXA: js->mtxa = v; break;
    case R_END: js->end = v; break;
    case R_PC: break;
    case R_CTRL:
      js->ctrl = v;
      if (!(v & CTRL_GO))
	sim_engine_halt (sd, cpu, NULL, js->pc, sim_exited, js->r[0]);
      break;
    case R_HIDATA: js->hidata = v; break;
    case R_DIVCTRL: js->divctrl = v; break;
    default: break;
    }
  return true;
}

/* Data accesses of SIZE bytes (1, 2 or 4).  */

static uint32_t
mem_read (sim_cpu *cpu, sim_cia cia, uint32_t addr, int size)
{
  uint32_t v;

  addr &= 0xffffff;
  if (ctrl_read (cpu, cia, addr & ~3u, &v))
    return v;
  if (local_ram_p (addr))
    {
      if (size != 4 && local_ram_warnings)
	sim_io_eprintf (CPU_STATE (cpu),
			"jrisc: pc 0x%06x: %s from local RAM at 0x%06x "
			"returns the whole long\n", (unsigned) cia,
			size == 1 ? "loadb" : "loadw", addr);
      return sim_core_read_aligned_4 (cpu, cia, read_map, addr & ~3u);
    }
  switch (size)
    {
    case 1:
      return sim_core_read_aligned_1 (cpu, cia, read_map, addr);
    case 2:
      return sim_core_read_aligned_2 (cpu, cia, read_map, addr & ~1u);
    default:
      return sim_core_read_aligned_4 (cpu, cia, read_map, addr & ~3u);
    }
}

static void
mem_write (sim_cpu *cpu, sim_cia cia, uint32_t addr, uint32_t v, int size)
{
  addr &= 0xffffff;
  if (ctrl_write (cpu, cia, addr & ~3u, v))
    return;
  if (local_ram_p (addr))
    {
      if (size != 4)
	{
	  if (local_ram_warnings)
	    sim_io_eprintf (CPU_STATE (cpu),
			    "jrisc: pc 0x%06x: %s to local RAM at 0x%06x "
			    "writes the whole long\n", (unsigned) cia,
			    size == 1 ? "storeb" : "storew", addr);
	  v &= size == 1 ? 0xff : 0xffff;
	}
      sim_core_write_aligned_4 (cpu, cia, write_map, addr & ~3u, v);
      return;
    }
  switch (size)
    {
    case 1:
      sim_core_write_aligned_1 (cpu, cia, write_map, addr, v);
      break;
    case 2:
      sim_core_write_aligned_2 (cpu, cia, write_map, addr & ~1u, v);
      break;
    default:
      sim_core_write_aligned_4 (cpu, cia, write_map, addr & ~3u, v);
      break;
    }
}

/* The divide unit: a 33-bit non-restoring divide.  OFFSET selects the
   16.16 mode of DIVCTRL bit 0.  A zero divisor gives 0xffffffff with the
   dividend in REMAIN.  */

static uint32_t
jrisc_divide (uint32_t dividend, uint32_t divisor, int offset,
	      uint32_t *remain)
{
  const uint64_t mask33 = 0x1ffffffffull;
  uint64_t wk = offset ? (dividend >> 16) : 0;
  uint32_t q = offset ? dividend << 16 : dividend;
  uint64_t minus = ((uint64_t) 1 << 33) - divisor;
  int neg = 0;

  for (int i = 0; i < 32; i++)
    {
      wk = ((wk << 1) | (q >> 31)) & mask33;
      q <<= 1;
      wk = (wk + (neg ? (uint64_t) divisor : minus)) & mask33;
      neg = (wk >> 32) & 1;
      q |= neg ^ 1;
    }
  *remain = (uint32_t) wk;
  return q;
}

/* Is the JUMP/JR condition CC true?  */

static bool
branch_condition (const struct jrisc_cpu_state *js, unsigned cc)
{
  int flag = (cc & 0x10) ? js->n : js->c;

  if ((cc & 1) && js->z)
    return false;
  if ((cc & 2) && !js->z)
    return false;
  if ((cc & 4) && flag)
    return false;
  if ((cc & 8) && !flag)
    return false;
  return true;
}

/* Keep the DSP accumulator to 40 bits and the GPU one to 32.  */

static int64_t
acc_wrap (const struct jrisc_cpu_state *js, int64_t acc)
{
  if (js->dsp)
    return (int64_t) ((uint64_t) acc << 24) >> 24;
  return (int32_t) acc;
}

/* MMULT: multiply the packed halfwords in the secondary register bank,
   starting at register REG, by the matrix at MTXA in local RAM.  */

static uint32_t
jrisc_mmult (sim_cpu *cpu, sim_cia cia, unsigned reg)
{
  struct jrisc_cpu_state *js = JRISC_SIM_CPU (cpu);
  uint32_t ram = js->dsp ? DSP_RAM : GPU_RAM;
  uint32_t mask = js->dsp ? 0x1ffc : 0xffc;
  unsigned count = js->mtxc & 0xf;
  uint32_t step = (js->mtxc & 0x10) ? 4 * count : 4;
  uint32_t addr = ram | (js->mtxa & mask);
  int64_t accum = 0;

  for (unsigned i = 0; i < count; i++)
    {
      uint32_t w = js->bank[1][(reg + (i >> 1)) & 31];
      int16_t a = (i & 1) ? (int16_t) (w >> 16) : (int16_t) w;
      int16_t b = (int16_t) sim_core_read_aligned_4 (cpu, cia, read_map,
						     addr);
      accum += (int32_t) a * b;
      addr = ram | ((addr + step) & mask);
    }
  js->mtxa = addr;
  return (uint32_t) accum;
}

static uint32_t
mirror32 (uint32_t v)
{
  uint32_t r = 0;
  for (int i = 0; i < 32; i++)
    if (v & (1u << i))
      r |= 1u << (31 - i);
  return r;
}

static void ATTRIBUTE_NORETURN
illegal (sim_cpu *cpu, sim_cia cia, const char *what)
{
  SIM_DESC sd = CPU_STATE (cpu);
  sim_io_eprintf (sd, "jrisc: pc 0x%06x: %s\n", (unsigned) cia, what);
  sim_engine_halt (sd, cpu, NULL, cia, sim_signalled, SIM_SIGILL);
}

/* Stop on an instruction fetch from ADDR outside the core's local RAM.  */

static void
fetch_fault (SIM_DESC sd, sim_cpu *cpu, sim_cia cia, uint32_t addr)
{
  struct jrisc_cpu_state *js = JRISC_SIM_CPU (cpu);

  sim_io_eprintf (sd, "jrisc: pc 0x%06x: instruction fetch from 0x%06x, "
		  "outside %s local RAM\n", (unsigned) cia, (unsigned) addr,
		  js->dsp ? "DSP" : "GPU");
  sim_engine_halt (sd, cpu, NULL, cia, sim_signalled, SIM_SIGSEGV);
}

/* Fetch the instruction word at ADDR, for the instruction at CIA.  */

static uint16_t
fetch_2 (SIM_DESC sd, sim_cpu *cpu, sim_cia cia, uint32_t addr)
{
  if (!allow_dram_execution
      && !own_local_ram_p (JRISC_SIM_CPU (cpu), addr)
      && !(addr >= dram_code_start && addr < dram_code_end))
    fetch_fault (sd, cpu, cia, addr);
  return sim_core_read_aligned_2 (cpu, cia, exec_map, addr);
}

#define SET_ZN(v) (js->z = ((v) == 0), js->n = ((uint32_t) (v) >> 31))
#define IMM32(f) ((f) == 0 ? 32u : (uint32_t) (f))
#define SIGNED5(f) (((f) & 0x10) ? (int) (f) - 32 : (int) (f))

static void
step_once (SIM_DESC sd, sim_cpu *cpu)
{
  struct jrisc_cpu_state *js = JRISC_SIM_CPU (cpu);
  sim_cia cia = js->pc;
  uint16_t insn = fetch_2 (sd, cpu, cia, cia);
  unsigned op = insn >> 10;
  unsigned f1 = (insn >> 5) & 31;
  unsigned f2 = insn & 31;
  uint32_t *r = js->r;
  uint32_t rm = r[f1];
  uint32_t rn = r[f2];
  uint32_t res;
  bool in_delay_slot = js->branch_pending != 0;

  if (insn == JRISC_BREAKPOINT_INSN)
    sim_engine_halt (sd, cpu, NULL, cia, sim_stopped, SIM_SIGTRAP);

  if (TRACE_DISASM_P (cpu))
    trace_disasm (sd, cpu, cia);

  js->pc += 2;
  switch (op)
    {
    case 0: /* add */
      res = rn + rm;
      js->c = rm > ~rn;
      r[f2] = res; SET_ZN (res);
      break;
    case 1: /* addc */
      {
	uint64_t t = (uint64_t) rn + rm + js->c;
	js->c = (t >> 32) & 1;
	r[f2] = (uint32_t) t; SET_ZN (r[f2]);
      }
      break;
    case 2: /* addq */
      {
	uint32_t i = IMM32 (f1);
	res = rn + i;
	js->c = i > ~rn;
	r[f2] = res; SET_ZN (res);
      }
      break;
    case 3: /* addqt */
      r[f2] = rn + IMM32 (f1);
      break;
    case 4: /* sub */
      res = rn - rm;
      js->c = rm > rn;
      r[f2] = res; SET_ZN (res);
      break;
    case 5: /* subc: two's complement with inverted carry.  */
      {
	uint64_t t = (uint64_t) rn + (rm ^ 0xffffffffu) + (js->c ^ 1);
	js->c = ((t >> 32) & 1) ^ 1;
	r[f2] = (uint32_t) t; SET_ZN (r[f2]);
      }
      break;
    case 6: /* subq */
      {
	uint32_t i = IMM32 (f1);
	res = rn - i;
	js->c = i > rn;
	r[f2] = res; SET_ZN (res);
      }
      break;
    case 7: /* subqt */
      r[f2] = rn - IMM32 (f1);
      break;
    case 8: /* neg */
      res = -rn;
      js->c = rn > 0;
      r[f2] = res; SET_ZN (res);
      break;
    case 9: r[f2] = rn & rm; SET_ZN (r[f2]); break;	/* and */
    case 10: r[f2] = rn | rm; SET_ZN (r[f2]); break;	/* or */
    case 11: r[f2] = rn ^ rm; SET_ZN (r[f2]); break;	/* xor */
    case 12: r[f2] = ~rn; SET_ZN (r[f2]); break;	/* not */
    case 13: js->z = (~rn >> f1) & 1; break;		/* btst */
    case 14: r[f2] = rn | (1u << f1); SET_ZN (r[f2]); break;	/* bset */
    case 15: r[f2] = rn & ~(1u << f1); SET_ZN (r[f2]); break;	/* bclr */
    case 16: /* mult */
      r[f2] = (uint32_t) (uint16_t) rm * (uint16_t) rn;
      SET_ZN (r[f2]);
      break;
    case 17: /* imult */
      r[f2] = (uint32_t) ((int32_t) (int16_t) rn * (int16_t) rm);
      SET_ZN (r[f2]);
      break;
    case 18: /* imultn */
      res = (uint32_t) ((int32_t) (int16_t) rn * (int16_t) rm);
      js->acc = (int32_t) res;
      SET_ZN (res);
      break;
    case 19: /* resmac */
      r[f2] = (uint32_t) js->acc;
      break;
    case 20: /* imacn */
      js->acc = acc_wrap (js, js->acc
			      + (int32_t) (int16_t) rn * (int16_t) rm);
      break;
    case 21: /* div */
      r[f2] = jrisc_divide (rn, rm, js->divctrl & 1, &js->remain);
      break;
    case 22: /* abs */
      js->c = rn >> 31;
      if (rn == 0x80000000u)
	js->n = 1, js->z = 0;
      else
	{
	  if (js->c)
	    r[f2] = -rn;
	  js->n = 0;
	  js->z = r[f2] == 0;
	}
      break;
    case 23: /* sh: shift left when Rm is negative.  */
      if (rm & 0x80000000u)
	{
	  js->c = rn >> 31;
	  res = (int32_t) rm <= -32 ? 0 : rn << -(int32_t) rm;
	}
      else
	{
	  js->c = rn & 1;
	  res = rm >= 32 ? 0 : rn >> rm;
	}
      r[f2] = res; SET_ZN (res);
      break;
    case 24: /* shlq: the field holds 32 - count.  */
      {
	unsigned s = 32 - f1;
	res = s >= 32 ? 0 : rn << s;
	js->c = rn >> 31;
	r[f2] = res; SET_ZN (res);
      }
      break;
    case 25: /* shrq */
      {
	unsigned s = IMM32 (f1);
	res = s >= 32 ? 0 : rn >> s;
	js->c = rn & 1;
	r[f2] = res; SET_ZN (res);
      }
      break;
    case 26: /* sha */
      if ((int32_t) rm < 0)
	{
	  res = (int32_t) rm <= -32 ? 0 : rn << -(int32_t) rm;
	  js->c = rn >> 31;
	}
      else
	{
	  res = ((int32_t) rm >= 32 ? (uint32_t) ((int32_t) rn >> 31)
		 : (uint32_t) ((int32_t) rn >> rm));
	  js->c = rn & 1;
	}
      r[f2] = res; SET_ZN (res);
      break;
    case 27: /* sharq */
      {
	unsigned s = IMM32 (f1);
	res = (uint32_t) ((int32_t) rn >> (s >= 32 ? 31 : s));
	js->c = rn & 1;
	r[f2] = res; SET_ZN (res);
      }
      break;
    case 28: /* ror */
      {
	unsigned s = rm & 31;
	res = (rn >> s) | (rn << ((32 - s) & 31));
	js->c = rn >> 31;
	r[f2] = res; SET_ZN (res);
      }
      break;
    case 29: /* rorq */
      {
	unsigned s = IMM32 (f1) & 31;
	res = (rn >> s) | (rn << ((32 - s) & 31));
	js->c = rn >> 31;
	r[f2] = res; SET_ZN (res);
      }
      break;
    case 30: /* cmp */
      res = rn - rm;
      js->c = rm > rn;
      SET_ZN (res);
      break;
    case 31: /* cmpq */
      {
	uint32_t i = (uint32_t) SIGNED5 (f1);
	res = rn - i;
	js->c = i > rn;
	SET_ZN (res);
      }
      break;
    case 32:
      if (js->dsp)
	{
	  /* subqmod */
	  uint32_t i = IMM32 (f1);
	  res = rn - i;
	  res = (res & ~js->hidata) | (rn & js->hidata);
	  js->c = i > rn;
	}
      else
	/* sat8 */
	res = (int32_t) rn < 0 ? 0 : rn > 0xff ? 0xff : rn;
      r[f2] = res; SET_ZN (res);
      break;
    case 33:
      if (js->dsp)
	{
	  /* sat16s */
	  int32_t v = (int32_t) rn;
	  res = v < -32768 ? (uint32_t) -32768 : v > 32767 ? 32767u : rn;
	}
      else
	/* sat16 */
	res = (int32_t) rn < 0 ? 0 : rn > 0xffff ? 0xffff : rn;
      r[f2] = res; SET_ZN (res);
      break;
    case 34: r[f2] = rm; break;			/* move */
    case 35: r[f2] = f1; break;			/* moveq */
    case 36: js->alt[f2] = rm; break;		/* moveta */
    case 37: r[f2] = js->alt[f1]; break;	/* movefa */
    case 38: /* movei: the low word comes first.  */
      {
	uint32_t lo = fetch_2 (sd, cpu, cia, js->pc);
	uint32_t hi = fetch_2 (sd, cpu, cia, js->pc + 2);
	js->pc += 4;
	r[f2] = (hi << 16) | lo;
      }
      break;
    case 39: r[f2] = mem_read (cpu, cia, rm, 1); break;	/* loadb */
    case 40: r[f2] = mem_read (cpu, cia, rm, 2); break;	/* loadw */
    case 41: r[f2] = mem_read (cpu, cia, rm, 4); break;	/* load */
    case 42:
      if (js->dsp)
	{
	  /* sat32s: saturate using the accumulator's extension bits.  */
	  int32_t top = (int32_t) (js->acc >> 32);
	  res = top < -1 ? 0x80000000u : top > 0 ? 0x7fffffffu : rn;
	  r[f2] = res; SET_ZN (res);
	}
      else
	{
	  /* loadp */
	  js->hidata = mem_read (cpu, cia, rm & ~7u, 4);
	  r[f2] = mem_read (cpu, cia, (rm & ~7u) + 4, 4);
	}
      break;
    case 43: /* load (r14+n) */
      r[f2] = mem_read (cpu, cia, r[14] + (IMM32 (f1) << 2), 4);
      break;
    case 44: /* load (r15+n) */
      r[f2] = mem_read (cpu, cia, r[15] + (IMM32 (f1) << 2), 4);
      break;
    case 45: mem_write (cpu, cia, rm, rn, 1); break;	/* storeb */
    case 46: mem_write (cpu, cia, rm, rn, 2); break;	/* storew */
    case 47: mem_write (cpu, cia, rm, rn, 4); break;	/* store */
    case 48:
      if (js->dsp)
	{
	  /* mirror */
	  r[f2] = mirror32 (rn);
	  SET_ZN (r[f2]);
	}
      else
	{
	  /* storep */
	  mem_write (cpu, cia, rm & ~7u, js->hidata, 4);
	  mem_write (cpu, cia, (rm & ~7u) + 4, rn, 4);
	}
      break;
    case 49: /* store Rn,(r14+n) */
      mem_write (cpu, cia, r[14] + (IMM32 (f1) << 2), rn, 4);
      break;
    case 50: /* store Rn,(r15+n) */
      mem_write (cpu, cia, r[15] + (IMM32 (f1) << 2), rn, 4);
      break;
    case 51: /* move pc,Rn: the address of this instruction.  */
      r[f2] = cia;
      break;
    case 52: /* jump cc,(Rm) */
    case 53: /* jr cc,disp */
      if (in_delay_slot)
	illegal (cpu, cia, "branch in a delay slot");
      /* Jumps only work in main RAM if they are long aligned.  */
      if ((cia & 3) != 0 && !allow_dram_execution
	  && !own_local_ram_p (js, cia))
	{
	  sim_io_eprintf (sd, "jrisc: pc 0x%06x: %s in main RAM is not "
			  "long aligned\n", (unsigned) cia,
			  op == 52 ? "jump" : "jr");
	  sim_engine_halt (sd, cpu, NULL, cia, sim_signalled, SIM_SIGSEGV);
	}
      if (branch_condition (js, f2))
	{
	  js->branch_pending = 2;
	  js->branch_target = (op == 52 ? rm
			       : js->pc + 2 * SIGNED5 (f1));
	}
      break;
    case 54: /* mmult */
      res = jrisc_mmult (cpu, cia, f1);
      r[f2] = res; SET_ZN (res);
      break;
    case 55: /* mtoi: the mantissa of an IEEE single, with its implied
		  leading 1, negated if the sign is set (arith.v
		  mantmode).  */
      res = (rm & 0x007fffffu) | 0x00800000u;
      if (rm >> 31)
	res = -res;
      r[f2] = res; SET_ZN (res);
      break;
    case 56: /* normi */
      {
	int32_t n = -32;
	if (rm)
	  {
	    uint32_t v = rm;
	    n = -23;
	    while ((v >>= 1) != 0)
	      n++;
	  }
	r[f2] = (uint32_t) n; SET_ZN (r[f2]);
      }
      break;
    case 57: /* nop */
      break;
    case 58: /* load (r14+Rm) */
      r[f2] = mem_read (cpu, cia, r[14] + rm, 4);
      break;
    case 59: /* load (r15+Rm) */
      r[f2] = mem_read (cpu, cia, r[15] + rm, 4);
      break;
    case 60: /* store Rn,(r14+Rm) */
      mem_write (cpu, cia, r[14] + rm, rn, 4);
      break;
    case 61: /* store Rn,(r15+Rm) */
      mem_write (cpu, cia, r[15] + rm, rn, 4);
      break;
    case 62:
      if (js->dsp)
	illegal (cpu, cia, "opcode 62 does not exist on the DSP");
      /* sat24 */
      res = (int32_t) rn < 0 ? 0 : rn > 0xffffff ? 0xffffff : rn;
      r[f2] = res; SET_ZN (res);
      break;
    case 63:
      if (js->dsp)
	{
	  /* addqmod */
	  uint32_t i = IMM32 (f1);
	  res = rn + i;
	  res = (res & ~js->hidata) | (rn & js->hidata);
	  js->c = i > ~rn;
	  r[f2] = res; SET_ZN (res);
	}
      else if (f1 == 0)
	/* pack */
	r[f2] = (((rn >> 10) & 0x0000f000u) | ((rn >> 5) & 0x00000f00u)
		 | (rn & 0xffu));
      else
	/* unpack */
	r[f2] = (((rn & 0x0000f000u) << 10) | ((rn & 0x00000f00u) << 5)
		 | (rn & 0xffu));
      break;
    }

  js->insn_count++;
  if (js->branch_pending != 0 && --js->branch_pending == 0)
    js->pc = js->branch_target;
}

void
sim_engine_run (SIM_DESC sd, int next_cpu_nr, int nr_cpus, int siggnal)
{
  sim_cpu *cpu = STATE_CPU (sd, 0);

  while (1)
    {
      step_once (sd, cpu);
      if (sim_events_tick (sd))
	sim_events_process (sd);
    }
}

/* Registers, numbered as GDB numbers them.  */

static uint32_t *
jrisc_reg (sim_cpu *cpu, int rn)
{
  struct jrisc_cpu_state *js = JRISC_SIM_CPU (cpu);

  if (rn >= JRISC_SIM_R0 && rn < JRISC_SIM_R0 + 32)
    return &js->r[rn - JRISC_SIM_R0];
  if (rn >= JRISC_SIM_AR0 && rn < JRISC_SIM_AR0 + 32)
    return &js->alt[rn - JRISC_SIM_AR0];
  switch (rn)
    {
    case JRISC_SIM_PC: return &js->pc;
    case JRISC_SIM_MTXC: return &js->mtxc;
    case JRISC_SIM_MTXA: return &js->mtxa;
    case JRISC_SIM_END: return &js->end;
    case JRISC_SIM_CTRL: return &js->ctrl;
    case JRISC_SIM_REMAIN: return &js->remain;
    case JRISC_SIM_DIVCTRL: return &js->divctrl;
    case JRISC_SIM_HIDATA: return &js->hidata;
    default: return NULL;
    }
}

static int
jrisc_reg_fetch (sim_cpu *cpu, int rn, void *buf, int length)
{
  struct jrisc_cpu_state *js = JRISC_SIM_CPU (cpu);
  unsigned char *b = buf;
  uint32_t v;

  if (length != 4)
    return 0;
  if (rn == JRISC_SIM_FLAGS)
    v = read_flags (js);
  else if (rn == JRISC_SIM_MACHI)
    v = (uint32_t) (int32_t) (js->acc >> 32);
  else
    {
      uint32_t *p = jrisc_reg (cpu, rn);
      if (p == NULL)
	return 0;
      v = *p;
    }
  b[0] = v >> 24;
  b[1] = v >> 16;
  b[2] = v >> 8;
  b[3] = v;
  return 4;
}

static int
jrisc_reg_store (sim_cpu *cpu, int rn, const void *buf, int length)
{
  struct jrisc_cpu_state *js = JRISC_SIM_CPU (cpu);
  const unsigned char *b = buf;
  uint32_t v;

  if (length != 4)
    return 0;
  v = ((uint32_t) b[0] << 24) | (b[1] << 16) | (b[2] << 8) | b[3];
  if (rn == JRISC_SIM_FLAGS)
    write_flags (js, v);
  else if (rn == JRISC_SIM_MACHI)
    js->acc = acc_wrap (js, ((int64_t) (int32_t) v << 32)
			     | (uint32_t) js->acc);
  else
    {
      uint32_t *p = jrisc_reg (cpu, rn);
      if (p == NULL)
	return 0;
      *p = v;
      /* Moving the PC abandons a branch in progress.  */
      if (rn == JRISC_SIM_PC)
	js->branch_pending = 0;
    }
  return 4;
}

static sim_cia
jrisc_pc_get (sim_cpu *cpu)
{
  return JRISC_SIM_CPU (cpu)->pc;
}

static void
jrisc_pc_set (sim_cpu *cpu, sim_cia pc)
{
  JRISC_SIM_CPU (cpu)->pc = pc;
}

/* Options.  */

enum
{
  OPTION_NO_LOCAL_RAM_WARNINGS = OPTION_START,
  OPTION_ALLOW_DRAM_EXECUTION,
  OPTION_JAGUAR_CORE,
  OPTION_JAGUAR_PREFIX,
};

static SIM_RC
jrisc_option_handler (SIM_DESC sd, sim_cpu *cpu, int opt, char *arg,
		      int is_command)
{
  switch (opt)
    {
    case OPTION_NO_LOCAL_RAM_WARNINGS:
      local_ram_warnings = false;
      return SIM_RC_OK;
    case OPTION_ALLOW_DRAM_EXECUTION:
      allow_dram_execution = true;
      return SIM_RC_OK;
    case OPTION_JAGUAR_CORE:
      if (strcmp (arg, "gpu") == 0 || strcmp (arg, "tom") == 0)
	jaguar_core = JAGUAR_GPU;
      else if (strcmp (arg, "dsp") == 0 || strcmp (arg, "jerry") == 0)
	jaguar_core = JAGUAR_DSP;
      else
	{
	  sim_io_eprintf (sd, "Unknown core `%s' (gpu or dsp)\n", arg);
	  return SIM_RC_FAIL;
	}
      return SIM_RC_OK;
    case OPTION_JAGUAR_PREFIX:
      free (jaguar_prefix);
      jaguar_prefix = xstrdup (arg);
      return SIM_RC_OK;
    default:
      sim_io_eprintf (sd, "Unknown jrisc option %d\n", opt);
      return SIM_RC_FAIL;
    }
}

static const OPTION jrisc_options[] =
{
  { {"no-local-ram-warnings", no_argument, NULL,
     OPTION_NO_LOCAL_RAM_WARNINGS},
    '\0', NULL, "Do not warn about byte and halfword accesses to local RAM",
    jrisc_option_handler, NULL },
  { {"allow-dram-execution", no_argument, NULL,
     OPTION_ALLOW_DRAM_EXECUTION},
    '\0', NULL, "Allow executing code outside the core's local RAM",
    jrisc_option_handler, NULL },
  { {"jaguar-core", required_argument, NULL, OPTION_JAGUAR_CORE},
    '\0', "gpu|dsp", "Run that core's part of a Jaguar program",
    jrisc_option_handler, NULL },
  { {"jaguar-prefix", required_argument, NULL, OPTION_JAGUAR_PREFIX},
    '\0', "PREFIX", "The prefix of the core's symbols in a Jaguar program",
    jrisc_option_handler, NULL },
  { {NULL, no_argument, NULL, 0}, '\0', NULL, NULL, NULL, NULL }
};

static void
free_state (SIM_DESC sd)
{
  if (STATE_MODULES (sd) != NULL)
    sim_module_uninstall (sd);
  sim_cpu_free_all (sd);
  sim_state_free (sd);
}

/* Look up NAME, or with --jaguar-core __<prefix>NAME, in ABFD.  */

static bool
jaguar_symbol (struct bfd *abfd, const char *name, bool core,
	       uint32_t *value)
{
  long size, n, i;
  asymbol **syms;
  char *full = NULL;
  bool found = false;

  if (abfd == NULL || (bfd_get_file_flags (abfd) & HAS_SYMS) == 0)
    return false;
  size = bfd_get_symtab_upper_bound (abfd);
  if (size <= 0)
    return false;
  syms = xmalloc (size);
  n = bfd_canonicalize_symtab (abfd, syms);
  if (core)
    name = full = concat ("__", (jaguar_prefix != NULL ? jaguar_prefix
				 : jaguar_core == JAGUAR_DSP ? "dsp_"
				 : "gpu_"),
			  name, (const char *) NULL);
  for (i = 0; i < n; i++)
    if (strcmp (bfd_asymbol_name (syms[i]), name) == 0
	&& !bfd_is_und_section (bfd_asymbol_section (syms[i])))
      {
	*value = bfd_asymbol_value (syms[i]);
	found = true;
	break;
      }
  free (full);
  free (syms);
  return found;
}

/* Copy LEN bytes of the simulated memory from FROM to TO.  */

static bool
jaguar_copy (SIM_DESC sd, uint32_t from, uint32_t to, uint32_t len)
{
  char *buf = xmalloc (len ? len : 1);
  bool ok = (sim_core_read_buffer (sd, NULL, read_map, buf, from, len)
	     == len
	     && sim_core_write_buffer (sd, NULL, write_map, buf, to, len)
	     == len);

  free (buf);
  return ok;
}

/* With --jaguar-core, check that program ABFD has the core's image and
   entry point, and set *START, *END and *DEST to the image's place.  */

static SIM_RC
jaguar_check (SIM_DESC sd, struct bfd *abfd, uint32_t *start,
	      uint32_t *end, uint32_t *dest)
{
  uint32_t entry;
  const char *prefix = (jaguar_prefix != NULL ? jaguar_prefix
			: jaguar_core == JAGUAR_DSP ? "dsp_" : "gpu_");

  if (jaguar_symbol (abfd, "image_start", true, start)
      && jaguar_symbol (abfd, "image_end", true, end)
      && jaguar_symbol (abfd, "image_dest", true, dest)
      && jaguar_symbol (abfd, "entry", true, &entry))
    return SIM_RC_OK;
  sim_io_eprintf (sd, "%s: no program for the %s in it (no __%simage_start, "
		  "__%simage_end, __%simage_dest or __%sentry)\n",
		  abfd != NULL ? bfd_get_filename (abfd) : "the program",
		  jaguar_core == JAGUAR_DSP ? "DSP" : "GPU",
		  prefix, prefix, prefix, prefix);
  return SIM_RC_FAIL;
}

/* With --jaguar-core, do what the 68000 would before starting the
   core: copy .data to where it runs and the core's image to local
   RAM.  ABFD is the program, loaded.  */

static SIM_RC
jaguar_start (SIM_DESC sd, struct bfd *abfd)
{
  uint32_t load, start, end, dest;

  if (jaguar_symbol (abfd, "__data_load", false, &load)
      && jaguar_symbol (abfd, "__data_start", false, &start)
      && jaguar_symbol (abfd, "__data_end", false, &end)
      && load != start && end > start
      && !jaguar_copy (sd, load, start, end - start))
    {
      sim_io_eprintf (sd, "cannot copy .data to 0x%x\n", start);
      return SIM_RC_FAIL;
    }

  if (jaguar_check (sd, abfd, &start, &end, &dest) != SIM_RC_OK)
    return SIM_RC_FAIL;
  if (end > start && !jaguar_copy (sd, start, dest, end - start))
    {
      sim_io_eprintf (sd, "cannot copy the core's image to 0x%x\n", dest);
      return SIM_RC_FAIL;
    }
  return SIM_RC_OK;
}

/* Reset the processor for a new run of program ABFD.  */

static void
jrisc_reset (SIM_DESC sd, struct bfd *abfd)
{
  sim_cpu *cpu = STATE_CPU (sd, 0);
  struct jrisc_cpu_state *js = JRISC_SIM_CPU (cpu);
  const struct bfd_arch_info *arch
    = abfd != NULL ? bfd_get_arch_info (abfd) : STATE_ARCHITECTURE (sd);

  memset (js->bank, 0, sizeof js->bank);
  write_flags (js, 0);
  if (jaguar_core != JAGUAR_NONE)
    js->dsp = jaguar_core == JAGUAR_DSP;
  else
    js->dsp = arch != NULL && arch->mach == bfd_mach_jrisc_dsp;
  js->pc = abfd != NULL ? bfd_get_start_address (abfd) : 0;
  if (jaguar_core != JAGUAR_NONE)
    {
      uint32_t entry;

      js->pc = jaguar_symbol (abfd, "entry", true, &entry) ? entry : 0;
    }
  js->mtxc = js->mtxa = js->end = 0;
  js->ctrl = CTRL_GO;
  js->remain = js->divctrl = js->hidata = 0;
  js->acc = 0;
  js->branch_pending = 0;
  js->insn_count = 0;

  dram_code_start = dram_code_end = 0;
  if (jaguar_core != JAGUAR_NONE)
    {
      if (!jaguar_symbol (abfd, "stubs_start", true, &dram_code_start)
	  || !jaguar_symbol (abfd, "stubs_end", true, &dram_code_end))
	dram_code_start = dram_code_end = 0;
    }
  else if (abfd != NULL)
    {
      asection *stubs = bfd_get_section_by_name (abfd, ".ovl.stubs");

      if (stubs != NULL)
	{
	  dram_code_start = bfd_section_vma (stubs);
	  dram_code_end = dram_code_start + bfd_section_size (stubs);
	}
    }
}

SIM_DESC
sim_open (SIM_OPEN_KIND kind, host_callback *cb, struct bfd *abfd,
	  char * const *argv)
{
  char c;
  SIM_DESC sd = sim_state_alloc (kind, cb);

  /* Set default options before parsing user options.  */
  current_alignment = STRICT_ALIGNMENT;
  current_target_byte_order = BFD_ENDIAN_BIG;

  if (sim_cpu_alloc_all_extra (sd, 0, sizeof (struct jrisc_cpu_state))
      != SIM_RC_OK)
    {
      free_state (sd);
      return 0;
    }

  if (sim_pre_argv_init (sd, argv[0]) != SIM_RC_OK)
    {
      free_state (sd);
      return 0;
    }
  sim_add_option_table (sd, NULL, jrisc_options);

  /* The parser will print an error message for us, so we silently
     return.  */
  if (sim_parse_args (sd, argv) != SIM_RC_OK)
    {
      free_state (sd);
      return 0;
    }

  /* Allocate the Jaguar's memory if the user did not specify any.  */
  if (sim_core_read_buffer (sd, NULL, read_map, &c, 4, 1) == 0)
    {
      sim_do_commandf (sd, "memory region 0x%x,0x%x", MAIN_RAM,
		       MAIN_RAM_SIZE);
      sim_do_commandf (sd, "memory region 0x%x,0x%x", CART, CART_SIZE);
      sim_do_commandf (sd, "memory region 0x%x,0x%x", GPU_RAM,
		       GPU_RAM_SIZE);
      sim_do_commandf (sd, "memory region 0x%x,0x%x", DSP_RAM,
		       DSP_RAM_SIZE);
    }

  /* A Jaguar program is a 68000 ELF: run its code for the core.  */
  if (jaguar_core != JAGUAR_NONE && STATE_ARCHITECTURE (sd) == NULL)
    STATE_ARCHITECTURE (sd)
      = bfd_scan_arch (jaguar_core == JAGUAR_DSP ? "jrisc:dsp" : "jrisc:gpu");

  /* Check for/establish the reference program image.  */
  if (sim_analyze_program (sd, STATE_PROG_FILE (sd), abfd) != SIM_RC_OK)
    {
      free_state (sd);
      return 0;
    }

  /* Fail now, not when the program starts, if it is not a Jaguar
     program with code for the core.  */
  if (jaguar_core != JAGUAR_NONE && STATE_PROG_BFD (sd) != NULL)
    {
      uint32_t start, end, dest;

      if (jaguar_check (sd, STATE_PROG_BFD (sd), &start, &end, &dest)
	  != SIM_RC_OK)
	{
	  free_state (sd);
	  return 0;
	}
    }

  /* Configure/verify the target byte order and other runtime
     configuration options.  */
  if (sim_config (sd) != SIM_RC_OK)
    {
      free_state (sd);
      return 0;
    }

  if (sim_post_argv_init (sd) != SIM_RC_OK)
    {
      free_state (sd);
      return 0;
    }

  /* CPU specific initialization.  */
  for (int i = 0; i < MAX_NR_PROCESSORS; ++i)
    {
      sim_cpu *cpu = STATE_CPU (sd, i);

      CPU_REG_FETCH (cpu) = jrisc_reg_fetch;
      CPU_REG_STORE (cpu) = jrisc_reg_store;
      CPU_PC_FETCH (cpu) = jrisc_pc_get;
      CPU_PC_STORE (cpu) = jrisc_pc_set;
    }

  jrisc_reset (sd, abfd);
  return sd;
}

SIM_RC
sim_create_inferior (SIM_DESC sd, struct bfd *abfd, char * const *argv,
		     char * const *env)
{
  host_callback *cb = STATE_CALLBACK (sd);

  if (abfd == NULL)
    abfd = STATE_PROG_BFD (sd);
  jrisc_reset (sd, abfd);
  if (jaguar_core != JAGUAR_NONE && jaguar_start (sd, abfd) != SIM_RC_OK)
    return SIM_RC_FAIL;

  /* Standalone mode (i.e. `run`) will take care of the argv for us in
     sim_open() -> sim_parse_args().  But in debug mode (i.e. 'target sim'
     with `gdb`), we need to handle it because the user can change the
     argv on the fly via gdb's 'run'.  */
  if (STATE_PROG_ARGV (sd) != argv)
    {
      freeargv (STATE_PROG_ARGV (sd));
      STATE_PROG_ARGV (sd) = dupargv (argv);
    }

  if (STATE_PROG_ENVP (sd) != env)
    {
      freeargv (STATE_PROG_ENVP (sd));
      STATE_PROG_ENVP (sd) = dupargv (env);
    }

  cb->argv = STATE_PROG_ARGV (sd);
  cb->envp = STATE_PROG_ENVP (sd);

  return SIM_RC_OK;
}
