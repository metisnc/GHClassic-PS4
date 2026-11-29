// A sampling profiler for the PS4, where no profiler runs: env.txt's
// GHC_PROFILE=1 turns it on. ITIMER_PROF raises SIGPROF a thousand times a
// second of the process's CPU time, on the thread running then; the handler
// keeps the interrupted instruction and the thread. Every five seconds
// /data/GHClassic/profile.log gets the window's busiest threads and, for
// each, its most sampled instructions, with the song's time. Runtime
// addresses: less 0x400000, they are the ELF's, for llvm-symbolizer. One
// with its top bit set was in a system library, called from there.
//
// The signal goes through libkernel's sigaction with FreeBSD's structures,
// the interrupted instruction read from the PS4's ucontext (rip at 224, as
// host/ps4_early.cpp has it).

#ifdef __PS4__

#include "host/ps4_profiler.h"

#include "dev/timing.h"

#include <pthread.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

namespace
{
    struct FreeBsdSigaction
    {
        void (*action)(int, void *, void *);
        int flags;
        uint32_t mask[4];
    };

    struct FreeBsdTimeval
    {
        long seconds;
        long microseconds;
    };

    struct FreeBsdItimerval
    {
        FreeBsdTimeval interval;
        FreeBsdTimeval value;
    };

    constexpr int kSigProf = 27;
    constexpr int kItimerProf = 2;
    constexpr int kSaRestart = 0x2, kSaSigInfo = 0x40;

    constexpr uint32_t kRing = 1u << 16;
    struct Sample
    {
        uint64_t rip;
        uint64_t thread;
    };
    Sample s_samples[kRing];
    std::atomic<uint32_t> s_written{0};

    void onSample(int, void *, void *context)
    {
        const auto *u = static_cast<const uint8_t *>(context);
        const uint32_t at = s_written.load(std::memory_order_relaxed);
        Sample &sample = s_samples[at & (kRing - 1u)];
        sample.rip = u ? *reinterpret_cast<const uint64_t *>(u + 224) : 0;
        // In a system library (above the game's code): the word at the
        // stack's top, the return into the caller for a leaf like a system
        // call's stub, kept with its top bit set to tell it apart.
        if (u && sample.rip >= 0x10000000u)
        {
            const uint64_t rsp = *reinterpret_cast<const uint64_t *>(u + 248);
            const uint64_t back = rsp ? *reinterpret_cast<const uint64_t *>(rsp) : 0u;
            if (back >= 0x400000u && back < 0x10000000u)
                sample.rip = back | (1ull << 63);
        }
        sample.thread = reinterpret_cast<uint64_t>(pthread_self());
        s_written.store(at + 1u, std::memory_order_release);
    }

    void writeWindows()
    {
        uint32_t read = 0;
        const auto start = std::chrono::steady_clock::now();
        for (;;)
        {
            std::this_thread::sleep_for(std::chrono::seconds(5));
            const uint32_t written = s_written.load(std::memory_order_acquire);
            if (written - read > kRing)
                read = written - kRing;
            std::unordered_map<uint64_t, std::unordered_map<uint64_t, uint32_t>> byThread;
            std::unordered_map<uint64_t, uint32_t> threadTotals;
            for (; read != written; ++read)
            {
                const Sample &sample = s_samples[read & (kRing - 1u)];
                ++byThread[sample.thread][sample.rip];
                ++threadTotals[sample.thread];
            }
            std::vector<std::pair<uint64_t, uint32_t>> threads(threadTotals.begin(), threadTotals.end());
            std::sort(threads.begin(), threads.end(), [](const auto &a, const auto &b) { return a.second > b.second; });
            FILE *out = std::fopen("/data/GHClassic/profile.log", "a");
            if (!out)
                continue;
            const double at =
                std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
            std::fprintf(out, "window %.0f s, song %.1f s:", at, static_cast<double>(gh2::timing::songSeconds()));
            for (const auto &[thread, total] : threads)
                std::fprintf(out, " thread %llx %u", static_cast<unsigned long long>(thread), total);
            std::fprintf(out, "\n");
            for (size_t t = 0; t < threads.size() && t < 3; ++t)
            {
                std::vector<std::pair<uint64_t, uint32_t>> rips(byThread[threads[t].first].begin(),
                                                                 byThread[threads[t].first].end());
                std::sort(rips.begin(), rips.end(), [](const auto &a, const auto &b) { return a.second > b.second; });
                for (size_t i = 0; i < rips.size() && i < 60; ++i)
                    std::fprintf(out, "  %llx %llx %u\n", static_cast<unsigned long long>(threads[t].first),
                                 static_cast<unsigned long long>(rips[i].first), rips[i].second);
            }
            std::fclose(out);
        }
    }
}

extern "C" int sigaction(int, const FreeBsdSigaction *, FreeBsdSigaction *);
extern "C" int setitimer(int, const FreeBsdItimerval *, FreeBsdItimerval *);

namespace gh2::ps4
{
    void startProfiler()
    {
        std::remove("/data/GHClassic/profile.log");
        FreeBsdSigaction action{};
        action.action = onSample;
        action.flags = kSaSigInfo | kSaRestart;
        sigaction(kSigProf, &action, nullptr);
        std::thread(writeWindows).detach();
        const FreeBsdItimerval every{{0, 1000}, {0, 1000}};
        const int set = setitimer(kItimerProf, &every, nullptr);
        if (FILE *out = std::fopen("/data/GHClassic/profile.log", "a"))
        {
            std::fprintf(out, "profiler: setitimer = %d\n", set);
            std::fclose(out);
        }
    }
}

#endif
