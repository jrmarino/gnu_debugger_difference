/* Target-dependent code for DragonFly/amd64.

   Copyright (C) 2003-2019 Free Software Foundation, Inc.

   This file is part of GDB.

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

#include "arch-utils.h"
#include "frame.h"
#include "gdbcore.h"
#include "extract-store-integer.h"
#include "regcache.h"
#include "osabi.h"
#include "regset.h"
#include "target.h"
#include "gdbsupport/x86-xstate.h"

#include <string.h>

#include "amd64-tdep.h"
#include "dfly-tdep.h"
#include "solib-svr4.h"

/* DragonFly's sigcode calls the handler, loads &sf_uc, and pushes a
   dummy return address before invoking sigreturn.  Match the code
   even when the native sigtramp sysctl is unavailable (e.g. in cores).
   The four bytes of the syscall number are not needed for the match.  */

static const gdb_byte dfly_sigcode[] =
{
  0xff, 0x14, 0x24,			/* call *(%rsp) */
  0x48, 0x8d, 0x7c, 0x24, 0x40,	/* lea 64(%rsp), %rdi */
  0x6a, 0x00,				/* pushq $0 */
  0x48, 0xc7, 0xc0, 0, 0, 0, 0,	/* movq $SYS_sigreturn, %rax */
  0x0f, 0x05,				/* syscall */
  0xf4, 0xeb, 0xfd,			/* hlt; jmp back to hlt */
};

static std::optional<unsigned int>
amd64dfly_sigtramp_offset (const frame_info_ptr &this_frame)
{
  CORE_ADDR pc = get_frame_pc (this_frame);
  if (target_has_execution () && amd64dfly_sigtramp_start_addr != 0
      && pc >= amd64dfly_sigtramp_start_addr
      && pc < amd64dfly_sigtramp_end_addr)
    return pc - amd64dfly_sigtramp_start_addr;

  for (unsigned int offset : {0, 3, 8, 10, 17, 19, 20})
    {
      gdb_byte buf[sizeof (dfly_sigcode)];
      if (pc >= offset
	  && safe_frame_unwind_memory (this_frame, pc - offset, buf)
	  && memcmp (buf, dfly_sigcode, 13) == 0
	  && memcmp (buf + 17, dfly_sigcode + 17, sizeof (buf) - 17) == 0)
	return offset;
    }
  return {};
}

static int
amd64dfly_sigtramp_p (const frame_info_ptr &this_frame)
{
  return amd64dfly_sigtramp_offset (this_frame).has_value ();
}

/* Return the address of sf_uc.uc_mcontext, not struct sigcontext.  */

static CORE_ADDR
amd64dfly_sigcontext_addr (const frame_info_ptr &this_frame)
{
  CORE_ADDR sp = get_frame_register_unsigned (this_frame, AMD64_RSP_REGNUM);
  if (amd64dfly_sigtramp_offset (this_frame).value_or (0) >= 10)
    sp += 8;
  return sp + 64 + 64;
}

/* Mapping between the general-purpose registers in `struct reg'
   format and GDB's register cache layout.

   Note that some registers are 32-bit, but since we're little-endian
   we get away with that.  */

/* From <machine/reg.h>.  */
static int amd64dfly_r_reg_offset[] =
{
  6 * 8,			/* %rax */
  7 * 8,			/* %rbx */
  3 * 8,			/* %rcx */
  2 * 8,			/* %rdx */
  1 * 8,			/* %rsi */
  0 * 8,			/* %rdi */
  8 * 8,			/* %rbp */
  23 * 8,			/* %rsp */
  4 * 8,			/* %r8 ... */
  5 * 8,
  9 * 8,
  10 * 8,
  11 * 8,
  12 * 8,
  13 * 8,
  14 * 8,			/* ... %r15 */
  20 * 8,			/* %rip */
  22 * 8,			/* %eflags */
  21 * 8,			/* %cs */
  24 * 8,			/* %ss */
  -1,				/* %ds */
  -1,				/* %es */
  -1,				/* %fs */
  -1				/* %gs */
};

/* Location of the signal trampoline.  */
CORE_ADDR amd64dfly_sigtramp_start_addr;
CORE_ADDR amd64dfly_sigtramp_end_addr;

/* From mcontext_t in DragonFly's <machine/ucontext.h>.  */
static int amd64dfly_sc_reg_offset[] =
{
  8 + 6 * 8,			/* %rax */
  8 + 7 * 8,			/* %rbx */
  8 + 3 * 8,			/* %rcx */
  8 + 2 * 8,			/* %rdx */
  8 + 1 * 8,			/* %rsi */
  8 + 0 * 8,			/* %rdi */
  8 + 8 * 8,			/* %rbp */
  8 + 23 * 8,			/* %rsp */
  8 + 4 * 8,			/* %r8 ... */
  8 + 5 * 8,
  8 + 9 * 8,
  8 + 10 * 8,
  8 + 11 * 8,
  8 + 12 * 8,
  8 + 13 * 8,
  8 + 14 * 8,			/* ... %r15 */
  8 + 20 * 8,			/* %rip */
  8 + 22 * 8,			/* %eflags */
  8 + 21 * 8,			/* %cs */
  8 + 24 * 8,			/* %ss */
  -1,				/* %ds */
  -1,				/* %es */
  -1,				/* %fs */
  -1				/* %gs */
};

static void
amd64dfly_init_abi (struct gdbarch_info info, struct gdbarch *gdbarch)
{
  i386_gdbarch_tdep *tdep = gdbarch_tdep<i386_gdbarch_tdep> (gdbarch);

  /* Generic DragonFly support. */
  dfly_init_abi (info, gdbarch);

  /* Obviously DragonFly is BSD-based.  */
  i386bsd_init_abi (info, gdbarch);

  tdep->gregset_reg_offset = amd64dfly_r_reg_offset;
  tdep->gregset_num_regs = ARRAY_SIZE (amd64dfly_r_reg_offset);
  tdep->sizeof_gregset = 25 * 8;

  amd64_init_abi (info, gdbarch,
		  amd64_target_description (X86_XSTATE_SSE_MASK, true));

  tdep->sigtramp_start = 0;
  tdep->sigtramp_end = 0;
  tdep->sigtramp_p = amd64dfly_sigtramp_p;
  tdep->sigcontext_addr = amd64dfly_sigcontext_addr;
  tdep->sc_reg_offset = amd64dfly_sc_reg_offset;
  tdep->sc_num_regs = ARRAY_SIZE (amd64dfly_sc_reg_offset);

  /* DragonFly uses SVR4-style shared libraries.  */
  set_solib_svr4_ops (gdbarch, make_svr4_lp64_solib_ops);

  set_gdbarch_fetch_tls_load_module_address (gdbarch,
					     svr4_fetch_objfile_link_map);
}

INIT_GDB_FILE (amd64dfly_tdep)
{
  gdbarch_register_osabi (bfd_arch_i386, bfd_mach_x86_64,
			  GDB_OSABI_DRAGONFLY, amd64dfly_init_abi);
}
