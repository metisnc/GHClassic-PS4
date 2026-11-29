#pragma once

// The PS4's host frontend while it has no picture: the game runs, its
// frames are taken and counted but not drawn, and input and audio go through
// SDL as on the PC (its PS4 drivers come later). In place of VulkanFrontend.

#include "ps2_runtime.h"

#include <cstdint>

namespace gh2
{
    class Ps4Frontend final : public PS2Runtime::HostFrontend
    {
    public:
        bool initialize(PS2Runtime &runtime, const char *title) override;
        bool frame(PS2Runtime &runtime) override;
        void shutdown(PS2Runtime &runtime) override;

    private:
        bool m_hidden = false;
        bool m_video = false; // sceVideoOut's picture open (host/ps4_video.h)
        uint64_t m_presented = 0;
        uint64_t m_frames = 0;
        uint64_t m_lastReportNs = 0;
        uint64_t m_lastReportFrames = 0;
    };
}
