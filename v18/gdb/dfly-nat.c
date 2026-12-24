/* Native-dependent code for DragonFly.

   Copyright (C) 2002-2023 Free Software Foundation, Inc.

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

#include "inferior.h"
#include <sys/types.h>
#include <sys/sysctl.h>
#include "gdbsupport/filestuff.h"
#include "gdbsupport/scope-exit.h"
#include "dfly-nat.h"

/* Return the name of a file that can be opened to get the symbols for
   the child process identified by PID.  */

const char *
dfly_nat_target::pid_to_exec_file (int pid)
{
  ssize_t len;
  static char buf[PATH_MAX];
  char name[PATH_MAX];

#ifdef KERN_PROC_PATHNAME
  size_t buflen;
  int mib[4];

  mib[0] = CTL_KERN;
  mib[1] = KERN_PROC;
  mib[2] = KERN_PROC_PATHNAME;
  mib[3] = pid;
  buflen = sizeof buf;
  if (sysctl (mib, 4, buf, &buflen, NULL, 0) == 0)
    /* The kern.proc.pathname.<pid> sysctl returns a length of zero
       for processes without an associated executable such as kernel
       processes.  */
    return buflen == 0 ? NULL : buf;
#endif

  xsnprintf (name, PATH_MAX, "/proc/%d/exe", pid);
  len = readlink (name, buf, PATH_MAX - 1);
  if (len != -1)
    {
      buf[len] = '\0';
      return buf;
    }

  return NULL;
}

/* The DragonFly procfs map has six leading fields followed by more
   metadata and an optional path.  Read full lines so long paths cannot
   cause the next mapping to be mistaken for a malformed line.  */

bool
dfly_nat_target::find_memory_regions (find_memory_region_ftype func)
{
  const int pid = inferior_ptid.pid ();
  std::string filename = string_printf ("/proc/%d/map", pid);
  gdb_file_up mapfile (fopen (filename.c_str (), "r"));
  if (mapfile == nullptr)
    perror_with_name (string_printf (_("Couldn't open %s (is procfs mounted?)"),
				     filename.c_str ()).c_str ());

  char *line = nullptr;
  size_t capacity = 0;
  SCOPE_EXIT { free (line); };
  for (;;)
    {
      ssize_t n = getline (&line, &capacity, mapfile.get ());
      if (n < 0)
	{
	  if (!feof (mapfile.get ()) || ferror (mapfile.get ()))
	    perror_with_name (filename.c_str ());
	  return true;
	}
      unsigned long start, end;
      char prot[5] = {};
      if (sscanf (line, "%lx %lx %*s %*s %*s %4s", &start, &end, prot) != 3
	  || end <= start || strlen (prot) != 3
	  || (prot[0] != 'r' && prot[0] != '-')
	  || (prot[1] != 'w' && prot[1] != '-')
	  || (prot[2] != 'x' && prot[2] != '-'))
	error (_("Malformed mapping in %s"), filename.c_str ());

      /* Do not ask gcore to fetch bytes from unreadable mappings.  */
      if (prot[0] == 'r'
	  && !func (start, end - start, true, prot[1] == 'w', prot[2] == 'x',
		    true, false, false))
	return false;
    }
}
