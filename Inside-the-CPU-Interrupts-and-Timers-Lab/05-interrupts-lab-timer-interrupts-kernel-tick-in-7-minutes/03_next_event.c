/* Timer Interrupts and the Kernel Tick in 7 Minutes - slide 3: one shot timers: hrtimers and the timer wheel (C version of 03_next_event.cpp) */
/* Build: make 03_next_event_c
 *
 * A portable model, not kernel code: a queue of timers served two ways.
 *   periodic: an interrupt every tick, whether a timer is due or not
 *   one shot: the hardware is programmed for the next expiry only
 */
#if defined(__linux__)
#define _GNU_SOURCE
#endif
#if defined(_MSC_VER)
#define _CRT_SECURE_NO_WARNINGS
#endif

#include <inttypes.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* One shot mode: program the hardware for the NEXT expiry only */
typedef struct { uint64_t expires_ns; const char *what; } Timer;

enum { MAX_TIMERS = 8 };

/* C has no std::vector: a fixed array plus an explicit count */
typedef struct { Timer t[MAX_TIMERS]; size_t n; } TimerQueue;

static int by_expiry(const void *a, const void *b) {
    uint64_t x = ((const Timer *)a)->expires_ns, y = ((const Timer *)b)->expires_ns;
    return (x > y) - (x < y);
}

static uint64_t next_event(TimerQueue *q, uint64_t now) {
    qsort(q->t, q->n, sizeof q->t[0], by_expiry);  /* kernel: rbtree */
    while (q->n > 0 && q->t[0].expires_ns <= now) {
        printf("  fire %s\n", q->t[0].what);
        memmove(&q->t[0], &q->t[1], (q->n - 1) * sizeof q->t[0]);  /* handler ran: gone */
        --q->n;
    }
    return q->n == 0 ? 0 : q->t[0].expires_ns;  /* 0: no interrupt */
}

static void make_timers(TimerQueue *q) {
    static const Timer init[] = {
        {7300000, "nanosleep of thread A (7.3 ms)"},
        {50000, "nanosleep of thread B (50 us)"},
        {12000000, "timerfd of the event loop (12 ms)"},
    };
    q->n = sizeof init / sizeof init[0];
    memcpy(q->t, init, sizeof init);
}

int main(void) {
    const uint64_t window_ns = 20000000;  /* 20 ms of simulated time */
    const uint64_t tick_ns = 4000000;     /* CONFIG_HZ=250: one tick every 4 ms */
    TimerQueue q;

    /* Periodic: the timer fires every tick and timers are only checked then. */
    printf("periodic tick, CONFIG_HZ=250, 20 ms window\n");
    make_timers(&q);
    int periodic_irqs = 0;
    uint64_t worst_late_ns = 0;
    for (uint64_t now = tick_ns; now <= window_ns; now += tick_ns) {
        ++periodic_irqs;
        for (size_t i = 0; i < q.n; ++i) {
            if (q.t[i].expires_ns <= now && now - q.t[i].expires_ns > worst_late_ns)
                worst_late_ns = now - q.t[i].expires_ns;
        }
        printf(" tick at %" PRIu64 " us\n", now / 1000);
        next_event(&q, now);
    }
    printf(" interrupts: %d, worst timer lateness: %" PRIu64
           " us (a 50 us sleep waits for the next tick)\n\n", periodic_irqs, worst_late_ns / 1000);

    /* One shot: ask for the next deadline, jump there, fire, ask again. */
    printf("one shot hrtimers, same three timers\n");
    make_timers(&q);
    int oneshot_irqs = 0;
    uint64_t now = 0;
    for (uint64_t next = next_event(&q, now); next != 0 && next <= window_ns; next = next_event(&q, now)) {
        now = next;  /* the hardware fires exactly at the programmed expiry */
        ++oneshot_irqs;
        printf(" interrupt at %" PRIu64 " us\n", now / 1000);
    }
    printf(" interrupts: %d, lateness: 0 us in the model, queue empty: next_event returns %" PRIu64
           " (no interrupt armed)\n\n", oneshot_irqs, next_event(&q, now));

    printf("periodic %d interrupts against one shot %d: fewer interruptions and exact expiry.\n"
           "On a real kernel the tick itself is one more hrtimer in this queue.\n",
           periodic_irqs, oneshot_irqs);
    return 0;
}
