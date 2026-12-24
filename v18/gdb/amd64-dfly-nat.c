/* Native-dependent code for DragonFly/amd64.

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

#include "gdbthread.h"
#include "inferior.h"
#include "elf-bfd.h"

#include <signal.h>
#include <sys/types.h>
#include <sys/param.h>
#include <sys/user.h>
#include <sys/procfs.h>
#include <sys/ptrace.h>
#include <sys/sysctl.h>
#include <machine/reg.h>
#include <machine/segments.h>
#include <machine/sigframe.h>

#include "dfly-nat.h"
#include "amd64-tdep.h"
#include "amd64-nat.h"
#include "amd64-bsd-nat.h"
#include "gdbsupport/x86-xstate.h"

class amd64_dfly_nat_target final
  : public amd64_bsd_nat_target<dfly_nat_target>
{
public:
  const struct target_desc *read_description () override;
  int can_use_hw_breakpoint (enum bptype, int, int) override;
  bool stopped_by_watchpoint () override;
  std::vector<CORE_ADDR> stopped_data_addresses () override;
  gdb::unique_xmalloc_ptr<char> make_corefile_notes (bfd *, int *) override;
};

static amd64_dfly_nat_target the_amd64_dfly_nat_target;

/* Offset in `struct reg' where MEMBER is stored.  */
#define REG_OFFSET(member) offsetof (struct reg, member)

/* At amd64dfly64_r_reg_offset[REGNUM] you'll find the offset in
   `struct reg' location where the GDB register REGNUM is stored.
   Unsupported registers are marked with `-1'.  */
static int amd64dfly64_r_reg_offset[] =
{
  REG_OFFSET (r_rax),
  REG_OFFSET (r_rbx),
  REG_OFFSET (r_rcx),
  REG_OFFSET (r_rdx),
  REG_OFFSET (r_rsi),
  REG_OFFSET (r_rdi),
  REG_OFFSET (r_rbp),
  REG_OFFSET (r_rsp),
  REG_OFFSET (r_r8),
  REG_OFFSET (r_r9),
  REG_OFFSET (r_r10),
  REG_OFFSET (r_r11),
  REG_OFFSET (r_r12),
  REG_OFFSET (r_r13),
  REG_OFFSET (r_r14),
  REG_OFFSET (r_r15),
  REG_OFFSET (r_rip),
  REG_OFFSET (r_rflags),
  REG_OFFSET (r_cs),
  REG_OFFSET (r_ss),
  -1,
  -1,
  -1,
  -1
};

static_assert (offsetof (struct sigframe, sf_uc) == 64);
static_assert (offsetof (ucontext_t, uc_mcontext) == 64);
static_assert (offsetof (mcontext_t, mc_rdi) == 8);

const struct target_desc *
amd64_dfly_nat_target::read_description ()
{
  struct reg regs;
  if (ptrace (PT_GETREGS, inferior_ptid.pid (),
	      (PTRACE_TYPE_ARG3) &regs, 0) == -1)
    perror_with_name (_("Couldn't get registers"));
  if (regs.r_cs != GSEL (GUCODE_SEL, SEL_UPL))
    error (_("Only native amd64 DragonFly inferiors are supported"));

  return amd64_target_description (X86_XSTATE_SSE_MASK, true);
}

#ifdef HAVE_PT_GETDBREGS
/* The vkernel advertises the ptrace request numbers in userland headers,
   but its debug-register handlers return ENOSYS.  */
static bool
dfly_vkernel_p ()
{
  char guest[32] = {};
  size_t len = sizeof (guest);
  return (sysctlbyname ("kern.vmm_guest", guest, &len, nullptr, 0) == 0
	  && len == sizeof ("vkernel")
	  && memcmp (guest, "vkernel", len) == 0);
}
#endif

int
amd64_dfly_nat_target::can_use_hw_breakpoint (enum bptype type, int count,
					     int other)
{
#ifdef HAVE_PT_GETDBREGS
  if (!dfly_vkernel_p ())
    return x86_can_use_hw_breakpoint (type, count, other);
#endif
  return 0;
}

bool
amd64_dfly_nat_target::stopped_by_watchpoint ()
{
#ifdef HAVE_PT_GETDBREGS
  if (!dfly_vkernel_p ())
    return x86_stopped_by_watchpoint ();
#endif
  return false;
}

std::vector<CORE_ADDR>
amd64_dfly_nat_target::stopped_data_addresses ()
{
#ifdef HAVE_PT_GETDBREGS
  if (!dfly_vkernel_p ())
    return amd64_bsd_nat_target<dfly_nat_target>::stopped_data_addresses ();
#endif
  return {};
}

gdb::unique_xmalloc_ptr<char>
amd64_dfly_nat_target::make_corefile_notes (bfd *obfd, int *note_size)
{
  static_assert (sizeof (prstatus_t) == 248);
  static_assert (offsetof (prstatus_t, pr_reg) == 48);
  static_assert (sizeof (gregset_t) == 200);
  static_assert (sizeof (prfpregset_t) == 512);
  static_assert (sizeof (prpsinfo_t) == 120);
  static_assert (offsetof (prpsinfo_t, pr_psargs) == 33);

  const pid_t pid = inferior_ptid.pid ();
  int mib[] = { CTL_KERN, KERN_PROC, KERN_PROC_PID | KERN_PROC_FLAG_LWP, pid };
  struct kinfo_proc kp = {};
  size_t len = 0;
  if (sysctl (mib, 4, nullptr, &len, nullptr, 0) == -1)
    perror_with_name (_("Couldn't enumerate DragonFly LWPs"));
  if (len != sizeof (kp))
    error (_("DragonFly gcore: LWP size query for PID %d returned %zu bytes;"
             " expected %zu for one kinfo_proc record"),
           (int) pid, len, sizeof (kp));
  if (sysctl (mib, 4, &kp, &len, nullptr, 0) == -1)
    perror_with_name (_("Couldn't read DragonFly LWP information"));
  if (len != sizeof (kp))
    error (_("DragonFly gcore: LWP data query for PID %d returned %zu bytes;"
             " expected %zu for one kinfo_proc record"),
           (int) pid, len, sizeof (kp));
  if (kp.kp_nthreads != 1 || kp.kp_lwp.kl_tid <= 0)
    error (_("DragonFly gcore: PID %d returned %zu bytes"
             " (expected %zu), kp_nthreads=%d, kl_tid=%d;"
             " expected one LWP with a positive thread ID"),
           (int) pid, len, sizeof (kp), kp.kp_nthreads,
           (int) kp.kp_lwp.kl_tid);

  warning (_("DragonFly gcore cannot honor MAP_NOCORE or MADV_NOCORE"));

  prstatus_t status = {};
  prfpregset_t fpregs = {};
  status.pr_version = PRSTATUS_VERSION;
  status.pr_statussz = sizeof (status);
  status.pr_gregsetsz = sizeof (status.pr_reg);
  status.pr_fpregsetsz = sizeof (fpregs);
  size_t osrel_len = sizeof (status.pr_osreldate);
  sysctlbyname ("kern.osreldate", &status.pr_osreldate, &osrel_len,
		nullptr, 0);
  status.pr_cursig = gdb_signal_to_host (inferior_thread ()->stop_signal ());
  status.pr_pid = kp.kp_lwp.kl_tid;
  if (ptrace (PT_GETREGS, pid, (PTRACE_TYPE_ARG3) &status.pr_reg, 0) == -1)
    perror_with_name (_("Couldn't get registers"));
  if (ptrace (PT_GETFPREGS, pid, (PTRACE_TYPE_ARG3) &fpregs, 0) == -1)
    perror_with_name (_("Couldn't get floating-point registers"));

  prpsinfo_t psinfo = {};
  psinfo.pr_version = PRPSINFO_VERSION;
  psinfo.pr_psinfosz = sizeof (psinfo);
  xsnprintf (psinfo.pr_fname, sizeof (psinfo.pr_fname), "%s", kp.kp_comm);
  std::string command = psinfo.pr_fname;
  const auto &args = current_inferior ()->args ();
  if (!args.empty ())
    command += ' ' + args;
  /* Like the kernel, truncate the command to fit the note.  */
  memcpy (psinfo.pr_psargs, command.data (),
	  std::min (command.size (), sizeof (psinfo.pr_psargs) - 1));

  elf_elfheader (obfd)->e_ident[EI_OSABI] = ELFOSABI_NONE;
  gdb::unique_xmalloc_ptr<char> notes;
  auto append = [&] (int type, const auto &desc)
    {
      char *next = elfcore_write_note (obfd, notes.get (), note_size,
				       "CORE", type, &desc, sizeof (desc));
      if (next == nullptr)
	error (_("Couldn't write DragonFly ELF core note"));
      notes.release ();
      notes.reset (next);
    };
  append (NT_PRPSINFO, psinfo);
  append (NT_PRSTATUS, status);
  append (NT_FPREGSET, fpregs);
  return notes;
}

INIT_GDB_FILE (amd64dfly_nat)
{
  amd64_native_gregset64_reg_offset = amd64dfly64_r_reg_offset;
  add_inf_child_target (&the_amd64_dfly_nat_target);

  struct kinfo_sigtramp kst = {};
  size_t len = sizeof (kst);
  int mib[] = { CTL_KERN, KERN_PROC, KERN_PROC_SIGTRAMP };
  if (sysctl (mib, 3, &kst, &len, nullptr, 0) == 0 && len == sizeof (kst))
    {
      amd64dfly_sigtramp_start_addr = (uintptr_t) kst.ksigtramp_start;
      amd64dfly_sigtramp_end_addr = (uintptr_t) kst.ksigtramp_end;
    }
}
