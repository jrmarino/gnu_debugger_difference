--- gdb/amd64-tdep.h.orig
+++ gdb/amd64-tdep.h
@@ -151,4 +151,8 @@
 /* Variables exported from amd64-obsd-tdep.c.  */
 extern int amd64obsd_r_reg_offset[];
 
+/* Variables exported from amd64-dfly-tdep.c.  */
+extern CORE_ADDR amd64dfly_sigtramp_start_addr;
+extern CORE_ADDR amd64dfly_sigtramp_end_addr;
+
 #endif /* GDB_AMD64_TDEP_H */
