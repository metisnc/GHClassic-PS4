#include "host/ps4_frontend.h"

#include "host/audio.h"
#include "host/input.h"
#include "host/ps4_video.h"
#include "host/ps4_input.h"
#include "host/ps4_trace.h"
#include "host/vulkan_frontend.h"
#include "render/frame.h"

#include <SDL3/SDL.h>

#include <chrono>
#include <iostream>
#include <string>

namespace gh2
{
    namespace
    {
        // The first test of the picture: a colour that drifts, and a white
        // square crossing the screen, a frame at a time.
        void testPattern(uint32_t *pixels, uint64_t frame)
        {
            const uint32_t r = static_cast<uint32_t>(40 + (frame % 240) / 2);
            const uint32_t background = 0xff000000u | (r << 16) | (0x18u << 8) | 0x50u;
            for (size_t i = 0, n = size_t(ps4_video::kWidth) * ps4_video::kHeight; i < n; ++i)
                pixels[i] = background;
            const uint32_t size = 160u;
            const uint32_t x0 = static_cast<uint32_t>((frame * 8u) % (ps4_video::kWidth - size));
            const uint32_t y0 = (ps4_video::kHeight - size) / 2u;
            for (uint32_t y = y0; y < y0 + size; ++y)
                for (uint32_t x = x0; x < x0 + size; ++x)
                    pixels[size_t(y) * ps4_video::kWidth + x] = 0xffffffffu;
        }
    }

    // Nothing is drawn, so no shot is ever taken.
    void requestShot(const std::string &) {}
    bool shotPending() { return false; }

    bool Ps4Frontend::initialize(PS2Runtime &runtime, const char *)
    {
        const PS2Runtime::HostOptions &options = runtime.hostOptions();
        m_hidden = options.hidden;
        // SDL's dummy drivers, the only ones this build has, are never picked
        // unless asked for by name.
        SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
        SDL_SetHint(SDL_HINT_AUDIO_DRIVER, "dummy");
        if (!SDL_Init(SDL_INIT_VIDEO))
        {
            std::cerr << "[ps4] SDL_Init: " << SDL_GetError() << std::endl;
            return false;
        }
        GHC_PS4_TRACE("SDL up");
        // The picture, a test of it for now (testPattern), drawn each host
        // frame while the game's frames are only counted.
        if (!m_hidden)
            m_video = ps4_video::open();
        GHC_PS4_TRACE(m_video ? "picture open" : "no picture");
        std::cerr << "[ps4] no picture yet: frames are counted, not drawn" << std::endl;
        if (!m_hidden)
        {
            openInput();
            // The guitar's dongle and the DualShock 4, as SDL gamepads.
            ps4_input::start();
            GHC_PS4_TRACE("controllers started");
        }
        openAudio(options.mute);
        GHC_PS4_TRACE("audio open");
        m_lastReportNs = SDL_GetTicksNS();
        return true;
    }

    bool Ps4Frontend::frame(PS2Runtime &)
    {
        // The controllers onto their virtual gamepads first, which the pump
        // below then hands to SDL.
        bool devicesChanged = !m_hidden && ps4_input::update();
        SDL_Event event;
        while (SDL_PollEvent(&event))
        {
            if (event.type == SDL_EVENT_QUIT)
                return false;
            if (event.type == SDL_EVENT_JOYSTICK_ADDED || event.type == SDL_EVENT_JOYSTICK_REMOVED)
                devicesChanged = true;
        }
        if (!m_hidden)
            pollInput(devicesChanged);

        // The newest frame the game made, waiting up to two of its frames
        // for one, so the game sets the pace as it does with a window.
        static Frame shown;
        if (frames().latest(shown, std::chrono::microseconds(33333)) && ++m_frames == 1u)
            GHC_PS4_TRACE("the game's first frame");
        if (m_video)
        {
            testPattern(ps4_video::work(), ++m_presented);
            ps4_video::present();
        }

        // Once a second, how many frames the game made: the sign it runs.
        const uint64_t now = SDL_GetTicksNS();
        if (now - m_lastReportNs >= 1000000000u)
        {
            std::cerr << "[ps4] " << (m_frames - m_lastReportFrames) << " frames/s, " << m_frames << " in all, "
                      << shown.draws.size() << " draws in the last, " << (ps4::flexibleMemoryFree() >> 20)
                      << " MB of flexible memory free, " << (ps4::directMemoryInUse() >> 20) << " MB direct in use"
                      << std::endl;
            m_lastReportNs = now;
            m_lastReportFrames = m_frames;
        }
        return true;
    }

    void Ps4Frontend::shutdown(PS2Runtime &)
    {
        ps4_input::stop();
        if (m_video)
            ps4_video::close();
        closeAudio();
        closeInput();
        SDL_Quit();
    }
}
