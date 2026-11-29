#include "host/audio.h"

#include "dev/timing.h"
#include "host/record.h"
#include "host/song_log.h"
#include "runtime/host_clock.h"

#include <SDL3/SDL.h>

#ifdef __PS4__
#include <orbis/AudioOut.h>
#include <orbis/UserService.h>
#endif

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <iostream>
#include <thread>
#include <vector>

namespace gh2
{
    namespace
    {
        std::atomic<AudioSource> s_source{nullptr};
        std::atomic<AudioSource> s_movieSource{nullptr};
        SDL_AudioStream *s_stream = nullptr;
        std::thread s_timer;
        std::atomic<bool> s_timerRunning{false};
        std::string s_deviceName;
        float s_periodMs = 0.0f; // the device's buffer

        void render(std::vector<float> &buffer, size_t frames)
        {
            buffer.assign(frames * 2u, 0.0f);
            if (AudioSource source = s_source.load(std::memory_order_acquire))
                source(buffer.data(), frames);
            if (AudioSource movie = s_movieSource.load(std::memory_order_acquire))
                movie(buffer.data(), frames);
        }

        // SDL asks for bytes as the device drains, and gets exactly that many.
        void pull(void *, SDL_AudioStream *stream, int additional, int)
        {
            static std::vector<float> buffer;
            const size_t frames = static_cast<size_t>(additional) / (2u * sizeof(float));
            if (frames == 0u)
                return;
            static std::chrono::steady_clock::time_point lastPull;
            const auto pulled = std::chrono::steady_clock::now();
            if (lastPull != std::chrono::steady_clock::time_point{})
                song_log::audioPull(std::chrono::duration<float, std::milli>(pulled - lastPull).count(), s_periodMs);
            lastPull = pulled;
            if (timing::on())
            {
                static uint64_t last = 0;
                const uint64_t now = timing::now();
                if (last != 0u)
                    timing::span(timing::kPullInterval, last, now);
                last = now;
                timing::sample(timing::kPullFrames, static_cast<double>(frames));
                timing::sample(timing::kPullQueued, SDL_GetAudioStreamQueued(stream) / (2.0 * sizeof(float)) * 1000.0 / kAudioRate);
            }
            render(buffer, frames);
            record::audio(buffer.data(), frames);
            SDL_PutAudioStreamData(stream, buffer.data(), static_cast<int>(frames * 2u * sizeof(float)));
        }

#ifdef __PS4__
        // The PS4's own output, which SDL has no driver for: the mix as 16-bit
        // stereo into sceAudioOut's main port, 512 frames (10.7 ms) at a
        // time, as SDL's device takes it elsewhere. sceAudioOutOutput blocks
        // until the block before has played, which paces the thread; two
        // blocks take turns, so the one playing is never written over.
        constexpr size_t kPs4Frames = 512u;
        int s_ps4Port = -1;
        std::thread s_ps4Thread;
        std::atomic<bool> s_ps4Running{false};

        void runPs4()
        {
            std::vector<float> mix;
            static int16_t out[2][kPs4Frames * 2u];
            int which = 0;
            bool told = false;
            // In the log, at most every 10 s and only when there were any:
            // the blocks whose mix took longer than one plays (the port ran
            // dry, the sound falling that much behind the song's clock).
            using Clock = std::chrono::steady_clock;
            const double periodMs = 1000.0 * kPs4Frames / kAudioRate;
            uint32_t blocks = 0, late = 0;
            double renderSum = 0.0, renderMost = 0.0, lateMs = 0.0;
            Clock::time_point reported = Clock::now();
            while (s_ps4Running.load(std::memory_order_relaxed))
            {
                const Clock::time_point renderStart = Clock::now();
                render(mix, kPs4Frames);
                const double renderMs = std::chrono::duration<double, std::milli>(Clock::now() - renderStart).count();
                ++blocks;
                renderSum += renderMs;
                renderMost = std::max(renderMost, renderMs);
                if (renderMs > periodMs)
                {
                    ++late;
                    lateMs += renderMs - periodMs;
                }
                if (Clock::now() - reported >= std::chrono::seconds(10))
                {
                    if (late != 0u)
                        std::cerr << "[audio] last 10 s: " << blocks << " blocks, mix " << renderSum / blocks << " ms mean, "
                              << renderMost << " ms most, " << late << " over " << periodMs << " ms (" << lateMs
                              << " ms behind)" << std::endl;
                    blocks = late = 0;
                    renderSum = renderMost = lateMs = 0.0;
                    reported = Clock::now();
                }
                record::audio(mix.data(), kPs4Frames);
                for (size_t i = 0; i < kPs4Frames * 2u; ++i)
                    out[which][i] = static_cast<int16_t>(std::clamp(mix[i], -1.0f, 1.0f) * 32767.0f);
                const int played = sceAudioOutOutput(s_ps4Port, out[which]);
                if (played < 0)
                {
                    if (!told)
                        std::cerr << "[audio] sceAudioOutOutput: 0x" << std::hex << static_cast<uint32_t>(played)
                                  << std::dec << std::endl;
                    told = true;
                    std::this_thread::sleep_for(std::chrono::milliseconds(10));
                }
                which ^= 1;
            }
            sceAudioOutOutput(s_ps4Port, nullptr); // the last block played out
        }

        bool openPs4()
        {
            sceUserServiceInitialize(nullptr);
            const int init = sceAudioOutInit();
            if (init != 0 && static_cast<uint32_t>(init) != 0x8026000Eu) // already initialised
            {
                std::cerr << "[audio] sceAudioOutInit: 0x" << std::hex << static_cast<uint32_t>(init) << std::dec
                          << std::endl;
                return false;
            }
            s_ps4Port = sceAudioOutOpen(0xFF /* the system user */, ORBIS_AUDIO_OUT_PORT_TYPE_MAIN, 0, kPs4Frames,
                                        kAudioRate, ORBIS_AUDIO_OUT_PARAM_FORMAT_S16_STEREO);
            if (s_ps4Port <= 0)
            {
                std::cerr << "[audio] sceAudioOutOpen: 0x" << std::hex << static_cast<uint32_t>(s_ps4Port) << std::dec
                          << std::endl;
                s_ps4Port = -1;
                return false;
            }
            s_periodMs = static_cast<float>(kPs4Frames) * 1000.0f / static_cast<float>(kAudioRate);
            s_ps4Running = true;
            s_ps4Thread = std::thread(runPs4);
            std::cerr << "[audio] PS4 audio out, port " << s_ps4Port << ", " << kAudioRate << " Hz, 2 ch, buffer "
                      << kPs4Frames << " frames (" << s_periodMs << " ms)" << std::endl;
            return true;
        }
#endif

        // Muted: 10 ms at a time against the host clock, as a device would.
        void runTimer()
        {
            constexpr size_t kFrames = kAudioRate / 100u;
            std::vector<float> buffer;
            auto next = ps2x::host_clock::now();
            while (s_timerRunning.load(std::memory_order_relaxed))
            {
                next += std::chrono::milliseconds(10);
                std::this_thread::sleep_until(ps2x::host_clock::real(next));
                render(buffer, kFrames);
                record::audio(buffer.data(), kFrames);
            }
        }
    }

    void setAudioDevice(const std::string &name) { s_deviceName = name; }

    void mixAudioTo(std::chrono::steady_clock::time_point to)
    {
        static std::vector<float> buffer;
        static const auto from = ps2x::host_clock::now();
        static uint64_t mixed = 0;
        // Counted from the first, so the sound never drifts from the clock.
        const auto wanted = static_cast<uint64_t>(
            std::chrono::duration_cast<std::chrono::nanoseconds>(to - from).count() * kAudioRate / 1000000000);
        if (wanted <= mixed)
            return;
        render(buffer, wanted - mixed);
        record::audio(buffer.data(), wanted - mixed);
        mixed = wanted;
    }

    void openAudio(bool mute)
    {
        if (mute && ps2x::host_clock::stepped())
        {
            mixAudioTo(ps2x::host_clock::now());
            return;
        }
#ifdef __PS4__
        // The console's own output; failing that, the game runs on muted.
        if (!mute && openPs4())
            return;
        mute = true;
#endif
        if (mute)
        {
            s_timerRunning = true;
            s_timer = std::thread(runTimer);
            return;
        }
        // About 10 ms a device period: the note chart is timed against it.
        SDL_SetHint(SDL_HINT_AUDIO_DEVICE_SAMPLE_FRAMES, "512");
        if (!SDL_InitSubSystem(SDL_INIT_AUDIO))
        {
            std::cerr << "[audio] init: " << SDL_GetError() << std::endl;
            return;
        }
        const SDL_AudioSpec spec{SDL_AUDIO_F32, 2, static_cast<int>(kAudioRate)};
        SDL_AudioDeviceID wanted = SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK;
        if (!s_deviceName.empty())
        {
            int count = 0;
            SDL_AudioDeviceID *devices = SDL_GetAudioPlaybackDevices(&count);
            for (int i = 0; devices && i < count; ++i)
            {
                const char *name = SDL_GetAudioDeviceName(devices[i]);
                if (name && std::string(name).find(s_deviceName) != std::string::npos)
                    wanted = devices[i];
            }
            SDL_free(devices);
            if (wanted == SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK)
                std::cerr << "[audio] no playback device named " << s_deviceName << ", using the default" << std::endl;
        }
        s_stream = SDL_OpenAudioDeviceStream(wanted, &spec, pull, nullptr);
        if (!s_stream)
        {
            std::cerr << "[audio] open: " << SDL_GetError() << std::endl;
            SDL_QuitSubSystem(SDL_INIT_AUDIO);
            return;
        }
        SDL_ResumeAudioStreamDevice(s_stream);
        SDL_AudioSpec got{};
        int frames = 0;
        const SDL_AudioDeviceID device = SDL_GetAudioStreamDevice(s_stream);
        SDL_GetAudioDeviceFormat(device, &got, &frames);
        const char *name = SDL_GetAudioDeviceName(device);
        s_periodMs = static_cast<float>(frames) * 1000.0f / static_cast<float>(std::max(got.freq, 1));
        std::cerr << "[audio] " << SDL_GetCurrentAudioDriver() << ", \"" << (name ? name : "?") << "\", " << got.freq
                  << " Hz, " << got.channels << " ch, buffer " << frames << " frames (" << s_periodMs << " ms)"
                  << std::endl;
    }

    void closeAudio()
    {
#ifdef __PS4__
        if (s_ps4Thread.joinable())
        {
            s_ps4Running = false;
            s_ps4Thread.join();
            sceAudioOutClose(s_ps4Port);
            s_ps4Port = -1;
        }
#endif
        if (s_timer.joinable())
        {
            s_timerRunning = false;
            s_timer.join();
        }
        if (s_stream)
        {
            SDL_DestroyAudioStream(s_stream);
            s_stream = nullptr;
            SDL_QuitSubSystem(SDL_INIT_AUDIO);
        }
    }

    void setAudioSource(AudioSource source)
    {
        s_source.store(source, std::memory_order_release);
    }

    void setMovieAudioSource(AudioSource source)
    {
        s_movieSource.store(source, std::memory_order_release);
    }
}
