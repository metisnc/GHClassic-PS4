// Where a crash on the PS4 happened, into /data/GHClassic/boot.log: the
// faulting address, the instruction pointer, and the code addresses on the
// stack above it, each as an offset into the eboot's ELF, which
// llvm-symbolizer or llvm-addr2line on build/ps4/GHClassic turns into
// functions.
//
// The signal comes through libkernel's sigaction, whose structures are
// FreeBSD's, not those of musl's headers the rest of the build uses, so this
// file declares its own and includes no <signal.h>.

#ifdef __PS4__

#include <cstdint>
#include <cstdio>
#include <unistd.h>

// Where the eboot sits: an address inside it, whose offset in the ELF (nm's
// for ghc_crash_anchor) gives the rest.
extern "C" __attribute__((noinline, used)) void ghc_crash_anchor() { __asm__ volatile(""); }

namespace
{
    // FreeBSD's struct sigaction, and its SA_SIGINFO.
    struct FreeBsdSigaction
    {
        void (*action)(int, void *, void *);
        int flags;
        uint32_t mask[4];
    };
    constexpr int kSaSiginfo = 0x40;

    // FreeBSD amd64's siginfo_t, and the PS4's ucontext_t: FreeBSD's
    // mcontext 48 bytes further in, as a crash read word by word showed
    // (cs 0x43, rflags, rsp and ss beside the rip).
    constexpr size_t kSiAddr = 24;  // siginfo_t's si_addr
    constexpr size_t kUcRip = 224;  // mc_rip
    constexpr size_t kUcRsp = 248;  // mc_rsp


    void onCrash(int signal, void *info, void *context)
    {
        // stdio, though no call for a signal handler: open()'s flags are
        // musl's in its headers and FreeBSD's in libkernel, and the game is
        // going anyway.
        if (std::FILE *file = std::fopen("/data/GHClassic/boot.log", "a"))
        {
            const auto anchor = reinterpret_cast<uintptr_t>(&ghc_crash_anchor);
            const auto *u = static_cast<const unsigned char *>(context);
            const auto *i = static_cast<const unsigned char *>(info);
            const uintptr_t rip = u ? *reinterpret_cast<const uint64_t *>(u + kUcRip) : 0;
            const uintptr_t rsp = u ? *reinterpret_cast<const uint64_t *>(u + kUcRsp) : 0;
            const uintptr_t addr = i ? *reinterpret_cast<const uint64_t *>(i + kSiAddr) : 0;
            char text[256];
            std::snprintf(text, sizeof text,
                          "crashed on signal %d: address 0x%llx, rip 0x%llx, rsp 0x%llx, anchor 0x%llx\n", signal,
                          static_cast<unsigned long long>(addr), static_cast<unsigned long long>(rip),
                          static_cast<unsigned long long>(rsp), static_cast<unsigned long long>(anchor));
            std::fputs(text, file);
            std::fflush(file); // kept, should reading the stack fault too
            // The context and siginfo word by word, each word that falls in
            // the code marked: the layouts above are FreeBSD's, which the PS4's
            // need not keep, and these say what it does.
            // The eboot's code, from where it loads to a little past the anchor.
            const auto inCode = [&](uint64_t v) { return v >= 0x400000u && v < anchor + 0x1000000u; };
            for (int w = 0; u && w < 40; ++w)
            {
                const uint64_t v = reinterpret_cast<const uint64_t *>(u)[w];
                std::snprintf(text, sizeof text, "  context[%d] (+%d) 0x%llx%s\n", w, w * 8,
                              static_cast<unsigned long long>(v), inCode(v) ? "  <- code" : "");
                std::fputs(text, file);
            }
            for (int w = 0; i && w < 12; ++w)
            {
                const uint64_t v = reinterpret_cast<const uint64_t *>(i)[w];
                std::snprintf(text, sizeof text, "  info[%d] (+%d) 0x%llx\n", w, w * 8, static_cast<unsigned long long>(v));
                std::fputs(text, file);
            }
            std::fflush(file);
            // The stack's words that point into the code near the anchor: the
            // callers, roughly, with no frame pointers to walk.
            if (rsp)
            {
                const auto *stack = reinterpret_cast<const uint64_t *>(rsp);
                int found = 0;
                for (int w = 0; w < 512 && found < 32; ++w)
                {
                    const uint64_t v = stack[w];
                    if (inCode(v) && v != anchor)
                    {
                        std::snprintf(text, sizeof text, "  stack[%d] 0x%llx\n", w, static_cast<unsigned long long>(v));
                        std::fputs(text, file);
                        ++found;
                    }
                }
            }
            std::fclose(file);
        }
        _exit(128 + signal);
    }
}

extern "C" int sigaction(int, const FreeBsdSigaction *, FreeBsdSigaction *);

namespace gh2::ps4
{
    // After GHClassic.log's own handlers, which this replaces.
    void traceCrashAddresses()
    {
        FreeBsdSigaction action{};
        action.action = onCrash;
        action.flags = kSaSiginfo;
        for (int signal : {4 /* SIGILL */, 8 /* SIGFPE */, 10 /* SIGBUS */, 11 /* SIGSEGV */})
            sigaction(signal, &action, nullptr);
    }
}

#endif
