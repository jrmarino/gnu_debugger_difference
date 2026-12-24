--- gdb/arch-utils.c.orig
+++ gdb/arch-utils.c
@@ -687,6 +687,13 @@
 {
   arches = gdbarch_printable_names ();
 
+#ifdef GDB_OSABI_DEFAULT
+  /* BFD's default x86 architecture is i386, but DragonFly supports
+     only amd64.  Start in that mode even before loading a file.  */
+  if (GDB_OSABI_DEFAULT == GDB_OSABI_DRAGONFLY)
+    default_bfd_arch = bfd_scan_arch ("i386:x86-64");
+#endif
+
   /* Find a default architecture.  */
   if (default_bfd_arch == NULL)
     {
