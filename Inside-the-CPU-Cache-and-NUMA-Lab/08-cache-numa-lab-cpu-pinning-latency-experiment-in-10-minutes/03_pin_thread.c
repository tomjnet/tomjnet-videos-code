/* CPU Pinning and a Complete Latency Experiment - slide 3: sched_setaffinity: pin the thread (C version of 03_pin_thread.cpp) */
/* Build: make 03_pin_thread_c */
#if defined(__linux__)
#define _GNU_SOURCE                  /* sched_setaffinity, CPU_SET, O_DIRECT, clock_gettime */
#endif
#if defined(_MSC_VER)
#define _CRT_SECURE_NO_WARNINGS      /* fopen, strerror: MSVC deprecates the standard names */
#endif

#include <stdio.h>

#if defined(__linux__)
#include <sched.h>
#include <unistd.h>

/* how many CPUs the affinity mask of the calling thread allows right now */
static int allowed_cpus(void) {
    cpu_set_t mask;
    CPU_ZERO(&mask);
    if (sched_getaffinity(0, sizeof(mask), &mask) != 0) return -1;
    return CPU_COUNT(&mask);
}
#elif defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

/* C has no std::thread::hardware_concurrency: ask the OS; 0 means unknown, as in C++ */
static long logical_cpus(void) {
#if defined(__linux__)
    long n = sysconf(_SC_NPROCESSORS_ONLN);
    return n > 0 ? n : 0;
#elif defined(_WIN32)
    SYSTEM_INFO info;
    GetSystemInfo(&info);
    return (long)info.dwNumberOfProcessors;
#else
    return 0;
#endif
}

int main(void) {
    printf("logical CPUs reported by the OS: %ld\n", logical_cpus());

#if defined(__linux__)
    printf("before: the mask allows %d CPUs, running on CPU %d\n", allowed_cpus(), sched_getcpu());

    /* Pin the calling thread to one CPU: one system call, made once. */
    cpu_set_t set;
    CPU_ZERO(&set);                        /* empty mask */
    CPU_SET(2, &set);                      /* allow CPU 2 only */
    if (sched_setaffinity(0, sizeof(set), &set) != 0) {   /* 0 = me */
        perror("sched_setaffinity");       /* refused: print, keep going */
    }
    /* From here on: no migrations, the L1 and L2 of CPU 2 stay warm. */
    printf("running on CPU %d\n", sched_getcpu());

    printf("after:  the mask allows %d CPU(s)\n", allowed_cpus());
    printf("a refused call (fewer than 3 CPUs, a cgroup, a container) leaves the old mask in place:\n"
           "the program keeps running, only unpinned\n");
#else
    printf("this sample needs Linux: it would pin the calling thread to CPU 2 with sched_setaffinity\n"
           "and print the CPU count of the affinity mask before (all of them) and after (one)\n");
#endif
    return 0;
}
