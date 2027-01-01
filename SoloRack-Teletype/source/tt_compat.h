/* Force-included (/FI or -include) into every engine C file. The AVR32 toolchain the engine was
   written for provides itoa(); MSVC provides it as a deprecated alias; glibc does not. */
#ifndef TT_COMPAT_H
#define TT_COMPAT_H
#include <stdlib.h>
#ifdef _MSC_VER
#  include <BaseTsd.h>
typedef SSIZE_T ssize_t;
#  ifndef _CRT_NONSTDC_NO_DEPRECATE
#    define _CRT_NONSTDC_NO_DEPRECATE
#  endif
#  ifndef _CRT_SECURE_NO_WARNINGS
#    define _CRT_SECURE_NO_WARNINGS
#  endif
#else
#  include <unistd.h>
#  ifdef __cplusplus
extern "C"
#  endif
char *itoa(int value, char *str, int base);
#  define TT_NEEDS_ITOA 1
#endif
#endif
