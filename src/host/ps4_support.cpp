// What the PS4's libc lacks that the C++ runtime calls.
//
// __cxa_thread_atexit_impl: libc++abi registers each thread_local's
// destructor through it, to run when the thread ends. Here each thread keeps
// a list of them under a pthread key, whose destructor runs the list, newest
// first, as the C++ standard orders them.

#ifdef __PS4__

#include <pthread.h>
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
