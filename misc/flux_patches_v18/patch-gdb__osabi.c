--- gdb/osabi.c.orig
+++ gdb/osabi.c
@@ -427,6 +427,15 @@
 	  return;
 	}
 
+      /* DragonFly.  */
+      if (check_note (abfd, sect, note, &sectsize, "DragonFly", 4,
+		      NT_DRAGONFLY_ABI_TAG))
+	{
+	  /* There is no need to check the version yet.  */
+	  *osabi = GDB_OSABI_DRAGONFLY;
+	  return;
+	}
+
       /* FreeBSD.  */
       if (check_note (abfd, sect, note, &sectsize, "FreeBSD", 4,
 		      NT_FREEBSD_ABI_TAG))
@@ -474,6 +483,10 @@
 
   elfosabi = elf_elfheader (abfd)->e_ident[EI_OSABI];
 
+  if (elfosabi == ELFOSABI_NONE && bfd_get_format (abfd) == bfd_core
+      && bfd_get_section_by_name (abfd, ".note.dragonfly-core") != nullptr)
+    return GDB_OSABI_DRAGONFLY;
+
   switch (elfosabi)
     {
     case ELFOSABI_NONE:
