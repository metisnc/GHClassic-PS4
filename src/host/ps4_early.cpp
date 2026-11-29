// The PS4's earliest start, in /data/GHClassic/early.log: milestones through
// the static constructors, and a crash's place if one comes before ps4-kit's
// own crash handler is in (its first constructor allocates, from its heap,
// before it installs that handler).
//
// Nothing here allocates or uses stdio: the file is written with libkernel's
// calls, the signal taken with libkernel's sigaction and FreeBSD's
// structures, read through the PS4's ucontext (FreeBSD's mcontext 48 bytes
// on: rip at 224, rsp at 248).

#ifdef __PS4__

#include <cstddef>
#include <cstdint>

extern "C" int sceKernelOpen(const char *path, int flags, int mode);
extern "C" long sceKernelWrite(int fd, const void *data, size_t size);
extern "C" int sceKernelClose(int fd);
extern "C" int sceKernelMkdir(const char *path, int mode);

struct FreeBsdSigaction
{
    void (*action)(int, void *, void *);
    int flags;
    uint32_t mask[4];
};
extern "C" int sigaction(int, const FreeBsdSigaction *, FreeBsdSigaction *);

namespace
{
    // FreeBSD's open flags.
    constexpr int kWrite = 0x1, kAppend = 0x8, kCreate = 0x200, kTruncate = 0x400;


    void put(char *&at, const char *text)
    {
        while (*text)
            *at++ = *text++;
    }

    void putHex(char *&at, uint64_t value)
    {
        put(at, "0x");
        bool started = false;
        for (int shift = 60; shift >= 0; shift -= 4)
        {
            const unsigned digit = static_cast<unsigned>(value >> shift) & 0xfu;
            if (digit || started || shift == 0)
            {
                *at++ = "0123456789abcdef"[digit];
                started = true;
            }
        }
    }

    void line(const char *text, bool truncate = false)
    {
        const int fd = sceKernelOpen("/data/GHClassic/early.log", kWrite | kCreate | (truncate ? kTruncate : kAppend), 0666);
        if (fd < 0)
            return;
        size_t n = 0;
        while (text[n])
            ++n;
        sceKernelWrite(fd, text, n);
        sceKernelClose(fd);
    }

    void onCrash(int signal, void *info, void *context)
    {
        char text[2048];
        char *at = text;
        const auto *u = static_cast<const uint8_t *>(context);
        const auto *i = static_cast<const uint8_t *>(info);
        put(at, "crashed on signal ");
        putHex(at, static_cast<uint64_t>(signal));
        put(at, ": address ");
        putHex(at, i ? *reinterpret_cast<const uint64_t *>(i + 24) : 0);
        put(at, ", rip ");
        const uint64_t rip = u ? *reinterpret_cast<const uint64_t *>(u + 224) : 0;
        putHex(at, rip);
        put(at, ", rsp ");
        const uint64_t rsp = u ? *reinterpret_cast<const uint64_t *>(u + 248) : 0;
        putHex(at, rsp);
        put(at, " (ELF addresses are these less 0x400000)\n");
        // The code addresses on the stack: the callers, roughly.
        if (rsp)
        {
            const auto *stack = reinterpret_cast<const uint64_t *>(rsp);
            int found = 0;
            for (int w = 0; w < 256 && found < 24 && at < text + sizeof text - 40; ++w)
                if (stack[w] >= 0x400000u && stack[w] < 0x10000000u)
                {
                    put(at, "  stack ");
                    putHex(at, stack[w]);
                    put(at, "\n");
                    ++found;
                }
        }
        *at = 0;
        line(text);
        // On to the system's own end of the app.
        FreeBsdSigaction none{};
        sigaction(signal, &none, nullptr);
    }
}

namespace
{
    // Before ps4-kit's earlyInit (101): our handler, and the file started.
    __attribute__((constructor(100))) void earliest()
    {
        sceKernelMkdir("/data/GHClassic", 0777);
        line("constructors: 100, before ps4-kit\n", true);
        FreeBsdSigaction action{};
        action.action = onCrash;
        action.flags = 0x40; // SA_SIGINFO
        for (int signal : {4 /* SIGILL */, 5 /* SIGTRAP */, 6 /* SIGABRT */, 8 /* SIGFPE */, 10 /* SIGBUS */,
                           11 /* SIGSEGV */})
            sigaction(signal, &action, nullptr);
    }

    // Each a milestone: after ps4-kit's own at that priority, this object
    // being linked after its runtime's.
    __attribute__((constructor(101))) void after101() { line("constructors: 101 done (ps4-kit's earlyInit)\n"); }
    __attribute__((constructor(102))) void after102() { line("constructors: 102 done (system modules)\n"); }
    __attribute__((constructor(103))) void after103() { line("constructors: 103\n"); }
}

#endif
