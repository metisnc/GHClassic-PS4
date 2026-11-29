#pragma once

// A line in /data/GHClassic/boot.log, written and closed at once with plain
// stdio, so it is on disk however the game stops next: where a start on the
// PS4 got to, before GHClassic.log (host/log.h) is open, or if it fails.
// Nothing elsewhere.

#ifdef __PS4__
#include <csignal>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <sys/stat.h>
#include <unistd.h>

namespace gh2::ps4
{
    inline void trace(const char *what, const char *detail = nullptr)
    {
        mkdir("/data/GHClassic", 0777);
        if (std::FILE *file = std::fopen("/data/GHClassic/boot.log", "a"))
        {
            std::fprintf(file, "%s%s%s\n", what, detail ? ": " : "", detail ? detail : "");
            std::fclose(file);
        }
    }

    // A crash's address and the code around it (host/ps4_crash.cpp). Again
    // after GHClassic.log opens, whose own handlers would replace it.
    void traceCrashAddresses();

    // host/ps4_support.cpp's: the flexible memory left, and the main thread
    // (and so every thread it starts) put on all of a game's cores.
    size_t flexibleMemoryFree();
    // The direct memory host/ps4_support.cpp has mapped for malloc.
    size_t directMemoryInUse();
    void spreadThreads();

    // A crash, and an exception nothing caught, named in boot.log before the
    // game goes.
    inline void traceCrashes()
    {
        traceCrashAddresses();
        std::set_terminate([] {
            const char *what = "not a std::exception";
            if (std::exception_ptr caught = std::current_exception())
            {
                try
                {
                    std::rethrow_exception(caught);
                }
                catch (const std::exception &e)
                {
                    what = e.what();
                }
                catch (...)
                {
                }
            }
            else
                what = "no exception";
            trace("terminated", what);
            std::abort();
        });
    }
}
#define GHC_PS4_TRACE(...) gh2::ps4::trace(__VA_ARGS__)
#else
#define GHC_PS4_TRACE(...) ((void)0)
#endif
