/* TSC, HPET and Hardware Time Sources in 8 Minutes - slide 8: from cycles to nanoseconds (C version of 08_cycles_to_ns.cpp) */
/* Build: make 08_cycles_to_ns_c */
#if defined(__linux__)
#define _GNU_SOURCE                  /* sched_setaffinity, CPU_SET, O_DIRECT, clock_gettime */
#endif
#if defined(_MSC_VER)
#define _CRT_SECURE_NO_WARNINGS      /* fopen, strerror: MSVC deprecates the standard names */
#endif

#include <inttypes.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

/* the kernel's trick: no division when you ask for the time */
/* ns = (cycles * mult) >> shift, mult computed once per clocksource */
typedef struct { uint64_t hz, mult; unsigned shift; } Clocksource;

static Clocksource make(uint64_t hz, unsigned shift) {
    Clocksource c = { hz, (UINT64_C(1000000000) << shift) / hz, shift };
    return c;
}
static uint64_t to_ns(const Clocksource *c, uint64_t delta) {
    return (delta * c->mult) >> c->shift;  /* one multiply, one shift */
}
/* tsc at 3 GHz: 3000 cycles, about 1000 ns; a tick is 1/3 ns */
/* hpet at 14.3 MHz: one tick is 69 ns, acpi_pm: one tick is 279 ns */

typedef struct { const char *name; uint64_t hz; } Source;

int main(void) {
    const Source sources[] = {{"tsc (3 GHz model)", UINT64_C(3000000000)}, {"hpet", UINT64_C(14318180)}, {"acpi_pm", UINT64_C(3579545)}};
    const uint64_t max64 = UINT64_MAX;
    bool ok = true;

    printf("model of a clocksource: ns = (cycles * mult) >> shift, shift = 24\n\n");
    printf("%-20s%14s%14s%14s%16s%16s\n", "clocksource", "hz", "mult", "ns per tick", "1 s of cycles", "overflow after");
    for (size_t i = 0; i < sizeof sources / sizeof sources[0]; ++i) {
        const Source *s = &sources[i];
        const Clocksource c = make(s->hz, 24);
        const uint64_t one_second = to_ns(&c, c.hz);            /* a whole second of cycles, converted */
        const uint64_t safe_cycles = max64 / c.mult;            /* beyond this delta * mult wraps around */
        printf("%-20s%14" PRIu64 "%14" PRIu64 "%14.2f%13" PRIu64 " ns%14" PRIu64 " s\n",
               s->name, c.hz, c.mult, 1e9 / (double)c.hz, one_second, safe_cycles / c.hz);
        /* mult is rounded down, so the model may lose a little but must never run ahead */
        if (one_second > UINT64_C(1000000000) || UINT64_C(1000000000) - one_second > 1000) ok = false;
    }

    const Clocksource tsc = make(UINT64_C(3000000000), 24);
    printf("\ntsc: 3000 cycles = %" PRIu64 " ns (mult is rounded down, so 999 and not 1000)\n", to_ns(&tsc, 3000));
    printf("tsc: 1 cycle     = %" PRIu64 " ns (a tick is a third of a nanosecond)\n", to_ns(&tsc, 1));

    /* the trade the kernel makes when it picks shift: precision against the largest delta it can convert */
    printf("\nshift   lost per second   delta * mult overflows after (tsc at 3 GHz)\n");
    const unsigned shifts[] = {16u, 24u, 32u};
    for (size_t i = 0; i < sizeof shifts / sizeof shifts[0]; ++i) {
        const Clocksource c = make(UINT64_C(3000000000), shifts[i]);
        printf("%5u%15" PRIu64 " ns%20" PRIu64 " s\n", shifts[i], UINT64_C(1000000000) - to_ns(&c, c.hz),
               (max64 / c.mult) / c.hz);
    }
    printf("\nthe kernel converts only the delta since its last update, so the product stays small;\n"
           "NTP corrects a clock that runs fast or slow by trimming mult, not the hardware\n");

    if (!ok) {
        printf("FAIL: one second of cycles did not convert to one second\n");
        return 1;
    }
    return 0;
}
