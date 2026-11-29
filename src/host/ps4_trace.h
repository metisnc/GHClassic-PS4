#pragma once

// A line in /data/GHClassic/boot.log, written and closed at once with plain
// stdio, so it is on disk however the game stops next: where a start on the
// PS4 got to, before GHClassic.log (host/log.h) is open, or if it fails.
// Nothing elsewhere.

#ifdef __PS4__
#include <cstdio>
#include <sys/stat.h>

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
}
#define GHC_PS4_TRACE(...) gh2::ps4::trace(__VA_ARGS__)
#else
#define GHC_PS4_TRACE(...) ((void)0)
#endif
