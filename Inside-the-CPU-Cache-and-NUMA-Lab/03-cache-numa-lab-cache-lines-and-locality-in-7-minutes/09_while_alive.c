/* Cache Lines and Locality in 7 Minutes: Write Cache Friendly Loops - slide 9: thank you (C version of 09_while_alive.cpp) */
/* Build: make 09_while_alive_c */
#if defined(__linux__)
#define _GNU_SOURCE                  /* sched_setaffinity, CPU_SET, O_DIRECT, clock_gettime */
#endif
#if defined(_MSC_VER)
#define _CRT_SECURE_NO_WARNINGS      /* fopen, strerror: MSVC deprecates the standard names */
#endif

#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>

/* the imaginary tomjnet.h of the slide */
/* C has no std::string: the name lives inside the object, 32 bytes, two Topics per cache line */
typedef struct { char name[32]; } Topic;
static int episodes = 0;
static bool alive(void) { return episodes < 3; }             /* three episodes, then the demo ends */
static Topic next_cache_topic(void) {
    static const char *topics[] = {"Cache Coherence and MESI", "False Sharing",
                                   "TLBs, Page Walks and Huge Pages"};
    Topic t;
    snprintf(t.name, sizeof t.name, "%s", topics[episodes++]);
    return t;
}
static Topic viewer_request(void) {
    Topic t;
    snprintf(t.name, sizeof t.name, "viewer request #%d", episodes);
    return t;
}
static void subscribe(void) { printf("  subscribed to TomJNet\n"); }

int main(void) {
    Topic todo[8];                           /* contiguous on purpose */
    size_t count = 0;
    while (alive() && count + 2 <= sizeof todo / sizeof todo[0]) {
        todo[count++] = next_cache_topic();  /* next: MESI */
        todo[count++] = viewer_request();    /* same cache line */
        subscribe();                         /* lifetime benefit */
    }

    printf("next in the Cache and NUMA Lab:\n");
    for (size_t i = 0; i < count; ++i) printf("  %s\n", todo[i].name);
    printf("sizeof(Topic) = %u bytes: %u Topic object(s) per 64 byte cache line on this toolchain\n",
           (unsigned)sizeof(Topic), (unsigned)(64 / sizeof(Topic)));
    return 0;
}
