// What the PS4's libc lacks that the C++ runtime calls.
//
// __cxa_thread_atexit_impl: libc++abi registers each thread_local's
// destructor through it, to run when the thread ends. Here each thread keeps
// a list of them under a pthread key, whose destructor runs the list, newest
// first, as the C++ standard orders them.

#ifdef __PS4__

#include <pthread.h>
#include <sched.h>

#include <atomic>
#include <cerrno>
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
// to give those 8 MB, as Linux does; a thread that asks for a size keeps it.
extern "C" int __real_pthread_create(pthread_t *thread, const pthread_attr_t *attr, void *(*run)(void *), void *arg);

extern "C" int __wrap_pthread_create(pthread_t *thread, const pthread_attr_t *attr, void *(*run)(void *), void *arg)
{
    if (attr)
        return __real_pthread_create(thread, attr, run, arg);
    pthread_attr_t sized;
    pthread_attr_init(&sized);
    pthread_attr_setstacksize(&sized, 8u << 20);
    const int made = __real_pthread_create(thread, &sized, run, arg);
    pthread_attr_destroy(&sized);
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
