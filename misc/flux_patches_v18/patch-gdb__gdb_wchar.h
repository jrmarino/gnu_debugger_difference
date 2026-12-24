--- gdb/gdb_wchar.h.orig
+++ gdb/gdb_wchar.h
@@ -61,7 +61,8 @@
    iconvlist.  */
 #if defined (HAVE_ICONV) && defined (HAVE_BTOWC) \
   && (defined (__STDC_ISO_10646__) \
-      || (defined (_LIBICONV_VERSION) && _LIBICONV_VERSION >= 0x108) \
+      || (!defined (LIBICONV_PLUG) && defined (_LIBICONV_VERSION) \
+	  && _LIBICONV_VERSION >= 0x108) \
       || (defined (__sun__) && defined (__svr4__)))
 
 using gdb_wchar_t = wchar_t;
@@ -97,7 +98,8 @@
 #define INTERMEDIATE_ENCODING intermediate_encoding ()
 const char *intermediate_encoding (void);
 
-#elif defined (_LIBICONV_VERSION) && _LIBICONV_VERSION >= 0x108
+#elif !defined (LIBICONV_PLUG) && defined (_LIBICONV_VERSION) \
+  && _LIBICONV_VERSION >= 0x108
 #define INTERMEDIATE_ENCODING "wchar_t"
 #else
 /* This shouldn't happen, because the earlier #if should have filtered
