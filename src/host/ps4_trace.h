#pragma once

// A line in /data/GHClassic/boot.log, written and closed at once with plain
// stdio, so it is on disk however the game stops next: where a start on the
// PS4 got to, before GHClassic.log (host/log.h) is open, or if it fails.
// Nothing elsewhere.

#ifdef __PS4__
#include <csignal>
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

    // A crash, and an exception nothing caught, named in boot.log before the
    // game goes: until GHClassic.log's own handlers take over, and after.
    inline void traceCrashes()
    {
        for (int signal : {SIGSEGV, SIGBUS, SIGILL, SIGFPE, SIGABRT})
            std::signal(signal, [](int signal) {
                char what[32];
                std::snprintf(what, sizeof what, "%d", signal);
                trace("crashed on signal", what);
                _exit(128 + signal);
            });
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
