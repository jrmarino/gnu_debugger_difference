--- gdb/aarch64-linux-tdep.c.orig
+++ gdb/aarch64-linux-tdep.c
@@ -2679,14 +2679,14 @@
     return;
 
   CORE_ADDR fault_addr = 0;
-  long si_code = 0, si_errno = 0;
+  long sig_code = 0, sig_errno = 0;
 
   try
     {
       /* Sigcode tells us if the segfault is actually a memory tag
 	 violation.  */
-      si_code = parse_and_eval_long ("$_siginfo.si_code");
-      si_errno = parse_and_eval_long ("$_siginfo.si_errno");
+      sig_code = parse_and_eval_long ("$_siginfo.si_code");
+      sig_errno = parse_and_eval_long ("$_siginfo.si_errno");
 
       fault_addr
 	= parse_and_eval_long ("$_siginfo._sifields._sigfault.si_addr");
@@ -2699,9 +2699,9 @@
 
   const char *meaning;
 
-  if (si_code == AARCH64_SEGV_MTEAERR || si_code == AARCH64_SEGV_MTESERR)
+  if (sig_code == AARCH64_SEGV_MTEAERR || sig_code == AARCH64_SEGV_MTESERR)
     meaning = _("Memory tag violation");
-  else if (si_code == AARCH64_SEGV_CPERR && si_errno == 0)
+  else if (sig_code == AARCH64_SEGV_CPERR && sig_errno == 0)
     meaning = _("Guarded Control Stack error");
   else
     return;
@@ -2711,7 +2711,7 @@
   uiout->field_string ("sigcode-meaning", meaning);
 
   /* For synchronous faults, show additional information.  */
-  if (si_code == AARCH64_SEGV_MTESERR)
+  if (sig_code == AARCH64_SEGV_MTESERR)
     {
       uiout->text (_(" while accessing address "));
       uiout->field_core_addr ("fault-addr", gdbarch, fault_addr);
@@ -2734,7 +2734,7 @@
 	  uiout->field_string ("logical-tag", hex_string (ltag));
 	}
     }
-  else if (si_code != AARCH64_SEGV_CPERR)
+  else if (sig_code != AARCH64_SEGV_CPERR)
     {
       uiout->text ("\n");
       uiout->text (_("Fault address unavailable"));
