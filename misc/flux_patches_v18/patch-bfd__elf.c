--- bfd/elf.c.orig
+++ bfd/elf.c
@@ -11864,6 +11864,40 @@
   return true;
 }
 
+/* DragonFly/amd64 writes unbranded ELF cores with "CORE" notes.  Use
+   the target's versioned wire layout rather than the host's procfs.h.
+   The PRSTATUS fields match the BSD layout but the gregset has 25
+   64-bit slots and the note owner is not "FreeBSD".  */
+
+static bool
+elfcore_dragonfly_note_p (bfd *abfd, Elf_Internal_Note *note)
+{
+  const Elf_Internal_Ehdr *ehdr = elf_elfheader (abfd);
+  const bfd_byte *desc = (const bfd_byte *) note->descdata;
+
+  if (note->namesz != 5 || memcmp (note->namedata, "CORE", 5) != 0
+      || ehdr->e_ident[EI_OSABI] != ELFOSABI_NONE
+      || ehdr->e_ident[EI_CLASS] != ELFCLASS64
+      || ehdr->e_ident[EI_DATA] != ELFDATA2LSB
+      || ehdr->e_type != ET_CORE
+      || ehdr->e_machine != EM_X86_64)
+    return false;
+
+  if (note->type == NT_PRSTATUS && note->descsz == 248)
+    return (bfd_h_get_32 (abfd, desc) == 1
+	    && bfd_h_get_64 (abfd, desc + 8) == 248
+	    && bfd_h_get_64 (abfd, desc + 16) == 200
+	    && bfd_h_get_64 (abfd, desc + 24) == 512
+	    && bfd_h_get_32 (abfd, desc + 40) > 0
+	    && bfd_h_get_32 (abfd, desc + 40) <= INT_MAX);
+
+  if (note->type == NT_PRPSINFO && note->descsz == 120)
+    return (bfd_h_get_32 (abfd, desc) == 1
+	    && bfd_h_get_64 (abfd, desc + 8) == 120);
+
+  return false;
+}
+
 /* For name starting with "CORE" this may be either a Solaris
    core file or a gdb-generated core file.  Do Solaris-specific
    processing on selected note types first with
@@ -11873,6 +11907,26 @@
 static bool
 elfcore_grok_solaris_note (bfd *abfd, Elf_Internal_Note *note)
 {
+  if (elfcore_dragonfly_note_p (abfd, note))
+    {
+      if (note->type == NT_PRPSINFO)
+	{
+	  elf_tdata (abfd)->core->program
+	    = _bfd_elfcore_strndup (abfd, note->descdata + 16, 17);
+	  elf_tdata (abfd)->core->command
+	    = _bfd_elfcore_strndup (abfd, note->descdata + 33, 81);
+	  return true;
+	}
+
+      /* A core's PRSTATUS identifies the ABI.  PRPSINFO alone does
+	 not.  Publish a single marker for GDB's OSABI sniffer.  */
+      if (bfd_get_section_by_name (abfd, ".note.dragonfly-core") == NULL
+	  && !elfcore_make_note_pseudosection (abfd, ".note.dragonfly-core",
+					      note))
+	return false;
+      return elfcore_grok_freebsd_prstatus (abfd, note);
+    }
+
   if (!elfcore_grok_solaris_note_impl (abfd, note))
     return false;
 
