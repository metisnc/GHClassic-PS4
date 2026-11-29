// What the PS4's patched SDL takes from the game (cmake/ps4.cmake).
//
// Its video driver loads no Vulkan library, the PS4 having none: it asks for the
// vkGetInstanceProcAddr of the RADV linked into the game, with ps4-kit's surface
// and swapchain on VideoOut added (gpu/ps4_vk_wsi.h). VulkanFrontend then gets
// it from SDL, as it gets a system's loader elsewhere.

#ifdef __PS4__

#include "ps4_vk_wsi.h"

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

#endif
