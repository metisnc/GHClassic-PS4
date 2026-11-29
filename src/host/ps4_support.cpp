// What the PS4's libc lacks that the C++ runtime calls.
//
// __cxa_thread_atexit_impl: libc++abi registers each thread_local's
// destructor through it, to run when the thread ends. Here each thread keeps
// a list of them under a pthread key, whose destructor runs the list, newest
// first, as the C++ standard orders them.

#ifdef __PS4__

#include "host/ps4_trace.h"

#include <pthread.h>
#include <sched.h>

#include <atomic>
#include <cstdint>
#include <cerrno>
#include <cstdio>
#include <cstdlib>

namespace
{
    struct Destructor
    {
        void (*run)(void *);
        void *object;
        Destructor *next;
    };

    pthread_key_t s_key;
    pthread_once_t s_once = PTHREAD_ONCE_INIT;

    void runAll(void *head)
    {
        for (Destructor *at = static_cast<Destructor *>(head); at;)
        {
            Destructor *next = at->next;
            at->run(at->object);
            std::free(at);
            at = next;
        }
    }

    void makeKey() { pthread_key_create(&s_key, runAll); }
}

// A thread started with no attributes (std::thread's, the game's own among
// them, where every recompiled call nests) gets libkernel's small default
// stack. pthread_create is wrapped (-Wl,--wrap=pthread_create, CMakeLists.txt)
// to give those 1 MB, what Windows gives (macOS gives 512 KB, and the game
// runs there). With 8 MB each a PS4 refused a thread before the game ran. A
// thread that asks for a size keeps it. A refusal is named in boot.log.
extern "C" int __real_pthread_create(pthread_t *thread, const pthread_attr_t *attr, void *(*run)(void *), void *arg);

extern "C" int __wrap_pthread_create(pthread_t *thread, const pthread_attr_t *attr, void *(*run)(void *), void *arg)
{
    static std::atomic<int> s_made{0};
    int made;
    if (attr)
        made = __real_pthread_create(thread, attr, run, arg);
    else
    {
        pthread_attr_t sized;
        pthread_attr_init(&sized);
        pthread_attr_setstacksize(&sized, 1u << 20);
        made = __real_pthread_create(thread, &sized, run, arg);
        pthread_attr_destroy(&sized);
    }
    char what[96];
    std::snprintf(what, sizeof what, "error %d (0x%x), %s, after %d made", made, static_cast<unsigned>(made),
                  attr ? "its own attributes" : "1 MB stack", s_made.load());
    if (made != 0)
        gh2::ps4::trace("pthread_create refused", what);
    else
        ++s_made;
    return made;
}

// The headers are musl's, the pthreads libkernel's, which is FreeBSD's: a
// mutex attribute is 4 bytes to musl and an 8-byte pointer to libkernel, a
// once flag 4 bytes and 16. libkernel's pthread_mutexattr_init writing its
// pointer into musl's 4 bytes overwrote what sat next to it, and the first
// start on a PS4 crashed on that pointer half overwritten. So these are
// wrapped (-Wl,--wrap=..., CMakeLists.txt): musl's 4 bytes keep the mutex's
// type, and libkernel's own attribute is made where the mutex is; a once
// flag runs on musl's 4 bytes alone.
namespace
{
    // A musl attribute this made, so one never initialised reads as default.
    constexpr unsigned kMadeAttr = 0x80000000u;
}

extern "C" int __real_pthread_mutexattr_init(void **attr);
extern "C" int __real_pthread_mutexattr_settype(void **attr, int type);
extern "C" int __real_pthread_mutexattr_destroy(void **attr);
extern "C" int __real_pthread_mutex_init(pthread_mutex_t *mutex, void **attr);

extern "C" int __wrap_pthread_mutexattr_init(pthread_mutexattr_t *attr)
{
    attr->__attr = kMadeAttr | PTHREAD_MUTEX_DEFAULT;
    return 0;
}

extern "C" int __wrap_pthread_mutexattr_settype(pthread_mutexattr_t *attr, int type)
{
    if (type < PTHREAD_MUTEX_ERRORCHECK || type > PTHREAD_MUTEX_NORMAL)
        return EINVAL;
    attr->__attr = kMadeAttr | static_cast<unsigned>(type);
    return 0;
}

extern "C" int __wrap_pthread_mutexattr_destroy(pthread_mutexattr_t *) { return 0; }

extern "C" int __wrap_pthread_mutex_init(pthread_mutex_t *mutex, const pthread_mutexattr_t *attr)
{
    if (!attr || !(attr->__attr & kMadeAttr))
        return __real_pthread_mutex_init(mutex, nullptr);
    void *real = nullptr;
    __real_pthread_mutexattr_init(&real);
    __real_pthread_mutexattr_settype(&real, static_cast<int>(attr->__attr & 0xffu));
    const int made = __real_pthread_mutex_init(mutex, &real);
    __real_pthread_mutexattr_destroy(&real);
    return made;
}

extern "C" int __wrap_pthread_once(pthread_once_t *once, void (*run)())
{
    // 0 not run, 1 running, 2 done.
    auto *state = reinterpret_cast<std::atomic<int> *>(once);
    int expected = 0;
    if (state->compare_exchange_strong(expected, 1, std::memory_order_acq_rel))
    {
        run();
        state->store(2, std::memory_order_release);
        return 0;
    }
    while (state->load(std::memory_order_acquire) != 2)
        sched_yield();
    return 0;
}

// sysconf is libkernel's, numbered as FreeBSD numbers its names, but called
// with musl's numbers: _SC_NPROCESSORS_ONLN asked for _POSIX_VERSION
// (200112) cores. Wrapped (-Wl,--wrap=sysconf) to number the names the code
// asks for FreeBSD's way; any other is refused.
extern "C" long __real_sysconf(int name);

extern "C" long __wrap_sysconf(int name)
{
    // musl's number, FreeBSD's.
    static const int kNames[][2] = {
        {0, 1},    // _SC_ARG_MAX
        {1, 2},    // _SC_CHILD_MAX
        {2, 3},    // _SC_CLK_TCK
        {3, 4},    // _SC_NGROUPS_MAX
        {4, 5},    // _SC_OPEN_MAX
        {30, 47},  // _SC_PAGESIZE
        {60, 56},  // _SC_IOV_MAX
        {69, 70},  // _SC_GETGR_R_SIZE_MAX
        {70, 71},  // _SC_GETPW_R_SIZE_MAX
        {75, 93},  // _SC_THREAD_STACK_MIN
        {83, 57},  // _SC_NPROCESSORS_CONF
        {84, 58},  // _SC_NPROCESSORS_ONLN
        {85, 121}, // _SC_PHYS_PAGES
        {180, 72}, // _SC_HOST_NAME_MAX
    };
    for (const auto &pair : kNames)
        if (pair[0] == name)
        {
            const long value = __real_sysconf(pair[1]);
            // A game gets six or seven of the PS4's eight cores.
            if ((name == 83 || name == 84) && (value < 1 || value > 8))
                return 6;
            return value;
        }
    errno = EINVAL;
    return -1;
}

// libc++'s pthread_cond_timedwait (cmake/ps4.cmake renames its call to this):
// libc++.a was built with Linux's ETIMEDOUT, 110, where libkernel returns
// FreeBSD's, 60.
extern "C" int ghc_ps4_libcxx_cond_timedwait(pthread_cond_t *cond, pthread_mutex_t *mutex, const timespec *until)
{
    const int waited = pthread_cond_timedwait(cond, mutex, until);
    return waited == ETIMEDOUT ? 110 : waited;
}

// libkernel's own, declared here as libkernel has them (OpenOrbis' headers
// have some of these wrong).
extern "C" int sceKernelAvailableFlexibleMemorySize(size_t *size);
extern "C" void *scePthreadSelf();
extern "C" int scePthreadGetaffinity(void *thread, uint64_t *mask);
extern "C" int scePthreadSetaffinity(void *thread, uint64_t mask);

namespace gh2::ps4
{
    size_t flexibleMemoryFree()
    {
        size_t size = 0;
        return sceKernelAvailableFlexibleMemorySize(&size) == 0 ? size : 0;
    }

    // A thread starts on its maker's cores: the main thread's, all of them
    // otherwise on one, where the game's thread left the host's none. Cores 0
    // to 5 are a game's.
    void spreadThreads()
    {
        uint64_t before = 0;
        scePthreadGetaffinity(scePthreadSelf(), &before);
        const int set = scePthreadSetaffinity(scePthreadSelf(), 0x3f);
        uint64_t after = 0;
        scePthreadGetaffinity(scePthreadSelf(), &after);
        char what[96];
        std::snprintf(what, sizeof what, "0x%llx, set to 0x3f (%d): 0x%llx", static_cast<unsigned long long>(before), set,
                      static_cast<unsigned long long>(after));
        trace("main thread's cores", what);
    }
}

// malloc, wrapped (-Wl,--wrap=malloc) to name its first refusal in boot.log:
// the size, and the flexible memory left.
extern "C" void *__real_malloc(size_t size);

extern "C" void *__wrap_malloc(size_t size)
{
    void *made = __real_malloc(size);
    static std::atomic<bool> s_told{false};
    static thread_local bool s_inside = false;
    if (!made && !s_inside && !s_told.exchange(true))
    {
        s_inside = true;
        char what[96];
        std::snprintf(what, sizeof what, "%zu bytes, %zu MB of flexible memory free", size,
                      gh2::ps4::flexibleMemoryFree() >> 20);
        gh2::ps4::trace("malloc refused", what);
        s_inside = false;
    }
    return made;
}

// Sony's libc reads these to size its heap: extended, with no limit, as the
// game's 128 MB of PS2 memory and its frames need far more than the default.
// Unread, they do nothing.
extern "C"
{
    unsigned int sceLibcHeapExtendedAlloc = 1;
    unsigned long sceLibcHeapSize = 0xffffffffffffffffUL;
}

extern "C" int __cxa_thread_atexit_impl(void (*run)(void *), void *object, void *)
{
    pthread_once(&s_once, makeKey);
    auto *added = static_cast<Destructor *>(std::malloc(sizeof(Destructor)));
    if (!added)
        return -1;
    added->run = run;
    added->object = object;
    added->next = static_cast<Destructor *>(pthread_getspecific(s_key));
    pthread_setspecific(s_key, added);
    return 0;
}

#endif
