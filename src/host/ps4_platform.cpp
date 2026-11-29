// What the PS4's patched SDL takes from the game (cmake/ps4.cmake).
//
// Its video driver loads no Vulkan library, the PS4 having none: it asks for the
// vkGetInstanceProcAddr of the RADV linked into the game, with ps4-kit's surface
// and swapchain on VideoOut added (gpu/ps4_vk_wsi.h). VulkanFrontend then gets
// it from SDL, as it gets a system's loader elsewhere.

#ifdef __PS4__

#include "ps4_vk_wsi.h"

#include <cstddef>

extern "C" void *SDL_PS4_GetVkGetInstanceProcAddr(void)
{
    return ps4kit::vk_get_instance_proc_addr();
}

// ps4-kit's runtime asks libkernel for executable memory through these (its
// JIT paths and their probe), which OpenOrbis 0.5.4's libkernel stub has no
// entry for. GH Classic makes no code at run time, its game being recompiled
// ahead and RADV's shaders being the GPU's: they refuse, as libkernel does
// a process with no JIT rights, and the kit goes without.
extern "C" int sceKernelJitCreateSharedMemory(const char *, unsigned long, int, int *)
{
    return static_cast<int>(0x80020001u); // SCE_KERNEL_ERROR_EPERM
}

extern "C" int sceKernelJitCreateAliasOfSharedMemory(int, int, int *)
{
    return static_cast<int>(0x80020001u);
}

// No processes to start: Mesa's ACO asks system() whether clrxdisasm is there
// before it prints a GCN 2 shader (RADV_DEBUG=shaders), which hung the PS4.
extern "C" int __wrap_system(const char *)
{
    return -1;
}

// The wide-character functions at C++'s wchar_t, 4 bytes. OpenOrbis 0.5.4's
// libc.a has them at the PS4 SDK's 2 bytes, but libc++ calls them for its own
// 4-byte wchar_t and, through them, for any 4-byte integer: std::find over
// uint32_t is wmemchr. Searching in 2-byte steps, it found what was not there
// and missed what was, and Mesa's shader compiler (ACO), finding its blocks'
// predecessors with std::find, built a wrong control flow graph and reused
// registers still in use: every scene shader with a branch drew white. Defined
// here, the libc.a members are never pulled in.
extern "C" wchar_t *wmemchr(const wchar_t *s, wchar_t c, size_t n)
{
    for (; n; --n, ++s)
        if (*s == c)
            return const_cast<wchar_t *>(s);
    return nullptr;
}

extern "C" int wmemcmp(const wchar_t *a, const wchar_t *b, size_t n)
{
    for (; n; --n, ++a, ++b)
        if (*a != *b)
            return *a < *b ? -1 : 1;
    return 0;
}

extern "C" wchar_t *wmemcpy(wchar_t *__restrict to, const wchar_t *__restrict from, size_t n)
{
    __builtin_memcpy(to, from, n * sizeof(wchar_t));
    return to;
}

extern "C" size_t wcslen(const wchar_t *s)
{
    const wchar_t *at = s;
    while (*at)
        ++at;
    return static_cast<size_t>(at - s);
}

extern "C" size_t wcsnlen(const wchar_t *s, size_t n)
{
    size_t length = 0;
    while (length < n && s[length])
        ++length;
    return length;
}

extern "C" wchar_t *wcschr(const wchar_t *s, wchar_t c)
{
    for (;; ++s)
    {
        if (*s == c)
            return const_cast<wchar_t *>(s);
        if (!*s)
            return nullptr;
    }
}

extern "C" int wcscmp(const wchar_t *a, const wchar_t *b)
{
    for (; *a && *a == *b; ++a, ++b)
    {
    }
    return *a < *b ? -1 : *a > *b ? 1 : 0;
}

extern "C" int wcsncmp(const wchar_t *a, const wchar_t *b, size_t n)
{
    for (; n && *a && *a == *b; --n, ++a, ++b)
    {
    }
    return n == 0 ? 0 : *a < *b ? -1 : *a > *b ? 1 : 0;
}

#endif
