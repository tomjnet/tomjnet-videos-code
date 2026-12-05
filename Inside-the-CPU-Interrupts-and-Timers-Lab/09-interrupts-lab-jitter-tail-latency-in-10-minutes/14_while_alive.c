/* Jitter and Tail Latency: A Measurement Lab in 10 Minutes - slide 14: thank you (C version of 14_while_alive.cpp) */
/* Build: make 14_while_alive_c */
#if defined(__linux__)
#define _GNU_SOURCE
#endif
#if defined(_MSC_VER)
#define _CRT_SECURE_NO_WARNINGS
#endif

#include <stdio.h>

/* the imaginary tomjnet.h of the slide; C has no std::string, so a fixed char buffer */
typedef struct { char name[48]; } Topic;
static int episodes = 0;
static int alive(void) { return episodes < 3; }             /* three episodes, then the demo ends */
static Topic next_cpp_topic(void) {
    static const char *topics[] = {"PCIe and DMA Lab", "GPU and Accelerator Lab", "GPU Architecture Lab"};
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
    Topic tail[8];                           /* p99.9 of ideas; no std::vector: a fixed array and a count */
    size_t count = 0;
    while (alive() && count + 2 <= sizeof tail / sizeof tail[0]) {
        tail[count++] = next_cpp_topic();    /* PCIe and DMA Lab is next */
        tail[count++] = viewer_request();    /* measured, not guessed */
        subscribe();                         /* zero jitter */
    }

    printf("this playlist is complete; the next labs of the channel:\n");
    for (size_t i = 0; i < count; ++i) printf("  %s\n", tail[i].name);
    printf("%zu topics queued\n", count);
    return 0;
}
