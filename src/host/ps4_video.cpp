#include "host/ps4_video.h"

#ifdef __PS4__

#include "host/ps4_trace.h"

#include <orbis/Sysmodule.h>
#include <orbis/SystemService.h>
#include <orbis/VideoOut.h>
#include <orbis/libkernel.h>

#include <cstdio>
#include <cstring>
#include <iostream>

namespace gh2::ps4_video
{
    namespace
    {
        int s_port = -1;
        OrbisKernelEqueue s_flips{};
        uint32_t *s_scanout[2] = {nullptr, nullptr};
        uint32_t *s_work = nullptr;
        int s_current = 0;
        int64_t s_frame = 1;
        bool s_splashHidden = false;

        constexpr size_t kBytes = static_cast<size_t>(kWidth) * kHeight * 4u;

        void say(const char *what, int code)
        {
            char hex[16];
            std::snprintf(hex, sizeof hex, "0x%x", static_cast<uint32_t>(code));
            std::cerr << "[video] " << what << ": " << hex << std::endl;
            ps4::trace(what, hex);
        }

        // Direct memory, 2 MB aligned: `type` 3 (write-combined, the GPU's
        // and the display's) for the scan-out buffers, 0 (cached) for the
        // CPU's own.
        void *directMemory(size_t bytes, int type, int protection)
        {
            const size_t size = (bytes + 0x1fffffu) & ~static_cast<size_t>(0x1fffffu);
            off_t start = 0;
            void *mapped = nullptr;
            int made = sceKernelAllocateDirectMemory(0, static_cast<off_t>(sceKernelGetDirectMemorySize()), size,
                                                     0x200000, type, &start);
            if (made < 0)
            {
                say("sceKernelAllocateDirectMemory", made);
                return nullptr;
            }
            made = sceKernelMapDirectMemory(&mapped, size, protection, 0, start, 0x200000);
            if (made < 0)
            {
                say("sceKernelMapDirectMemory", made);
                return nullptr;
            }
            return mapped;
        }
    }

    bool open()
    {
        if (s_port >= 0)
            return true;
        const int port = sceVideoOutOpen(ORBIS_VIDEO_USER_MAIN, ORBIS_VIDEO_OUT_BUS_MAIN, 0, nullptr);
        if (port < 0)
        {
            say("sceVideoOutOpen", port);
            return false;
        }
        int made = sceKernelCreateEqueue(&s_flips, "GHClassic flips");
        if (made < 0)
        {
            say("sceKernelCreateEqueue", made);
            return false;
        }
        sceVideoOutAddFlipEvent(s_flips, port, nullptr);

        auto *scanout = static_cast<uint8_t *>(directMemory(2u * kBytes, 3, 0x33 /* CPU and GPU, read and write */));
        s_work = static_cast<uint32_t *>(directMemory(kBytes, 0, 0x03 /* CPU read and write */));
        if (!scanout || !s_work)
            return false;
        s_scanout[0] = reinterpret_cast<uint32_t *>(scanout);
        s_scanout[1] = reinterpret_cast<uint32_t *>(scanout + kBytes);
        std::memset(scanout, 0, 2u * kBytes);
        std::memset(s_work, 0, kBytes);

        // A8R8G8B8 sRGB, linear (1: the CPU writes rows; 0 is the GPU's
        // tiling, which the CPU's rows come out scrambled in), 16:9.
        OrbisVideoOutBufferAttribute attribute;
        sceVideoOutSetBufferAttribute(&attribute, 0x80000000u, 1u, 0u, kWidth, kHeight, kWidth);
        made = sceVideoOutRegisterBuffers(port, 0, reinterpret_cast<void *const *>(s_scanout), 2, &attribute);
        if (made != 0)
        {
            say("sceVideoOutRegisterBuffers", made);
            return false;
        }
        sceVideoOutSetFlipRate(port, 0); // every vertical blank, 60 Hz
        s_port = port;
        std::cerr << "[video] sceVideoOut open, " << kWidth << "x" << kHeight << std::endl;
        ps4::trace("video open");
        return true;
    }

    bool isOpen() { return s_port >= 0; }

    uint32_t *work() { return s_work; }

    void present()
    {
        if (s_port < 0)
            return;
        // One burst into the write-combined buffer, then its writes flushed.
        std::memcpy(s_scanout[s_current], s_work, kBytes);
        __asm__ volatile("sfence" ::: "memory");
        sceVideoOutSubmitFlip(s_port, s_current, ORBIS_VIDEO_OUT_FLIP_VSYNC, s_frame);
        for (;;)
        {
            OrbisVideoOutFlipStatus status;
            if (sceVideoOutGetFlipStatus(s_port, &status) == 0 && static_cast<int64_t>(status.flipArg) >= s_frame)
                break;
            OrbisKernelEvent event;
            int count = 0;
            OrbisKernelUseconds timeout = 25000;
            if (sceKernelWaitEqueue(s_flips, &event, 1, &count, &timeout) != 0)
                break; // a flip event lost: on, rather than stall
        }
        ++s_frame;
        s_current ^= 1;
        if (!s_splashHidden)
        {
            sceSysmoduleLoadModuleInternal(ORBIS_SYSMODULE_INTERNAL_SYSTEM_SERVICE);
            sceSystemServiceHideSplashScreen();
            s_splashHidden = true;
            ps4::trace("first picture presented");
        }
    }

    void close()
    {
        if (s_port < 0)
            return;
        sceVideoOutClose(s_port);
        s_port = -1;
    }
}

#endif
