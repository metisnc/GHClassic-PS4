/* GH Classic's PS4 build: wchar_t in C as the compiler makes L"" strings (__WCHAR_TYPE__, an int for
   the FreeBSD target), which it already is in C++, rather than OpenOrbis' musl headers' unsigned short.
   With both, C that writes L"" into a wchar_t (raylib's miniaudio and dr_libs, SDL's size check) does
   not compile. Ahead of ps4-kit's libc overlay and OpenOrbis' headers (cmake/ps4.toolchain.cmake). */
#if !defined(__cplusplus) && !defined(__DEFINED_wchar_t)
typedef __WCHAR_TYPE__ wchar_t;
#define __DEFINED_wchar_t
#endif
#include_next <bits/alltypes.h>
