/* Hardware Interrupts in 5 Minutes: From Device to Handler - slide 6: which irqs fired in the last second (C version of 06_changed_lines.cpp) */
#if defined(__linux__)
#define _GNU_SOURCE
#endif
#if defined(_MSC_VER)
#define _CRT_SECURE_NO_WARNINGS
#endif
/* Build: make 06_changed_lines_c
 * Reads /proc/interrupts twice, one second apart, and prints only the rows whose total changed.
 * Without that file (Windows, macOS) the same parser runs on two built in texts, so the output still teaches.
 * C has no std::map: Counts is a growable array of (name, total) kept sorted by name, like the map's order. */
#include <ctype.h>
#include <inttypes.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
static double now_ns(void) {
    LARGE_INTEGER f, c;
    QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&c);
    return (double)c.QuadPart * 1e9 / (double)f.QuadPart;
}
static void sleep_one_second(void) { Sleep(1000); }
#else
#include <time.h>
static double now_ns(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec * 1e9 + (double)ts.tv_nsec;
}
static void sleep_one_second(void) {
    struct timespec one = { 1, 0 };
    nanosleep(&one, NULL);
}
#endif

typedef struct { char irq[32]; uint64_t total; } Entry;   /* IRQ name -> total */
typedef struct { Entry *e; size_t n; size_t cap; } Counts;

static void counts_free(Counts *c) { free(c->e); c->e = NULL; c->n = c->cap = 0; }

static Entry *find(const Counts *c, const char *irq) {
    for (size_t i = 0; i < c->n; ++i)
        if (strcmp(c->e[i].irq, irq) == 0) return &c->e[i];
    return NULL;
}

/* total[irq] += value; returns 0 when out of memory */
static int add(Counts *c, const char *irq, uint64_t value) {
    Entry *hit = find(c, irq);
    if (hit) { hit->total += value; return 1; }
    if (c->n == c->cap) {
        size_t cap = c->cap ? c->cap * 2 : 64;
        Entry *grown = realloc(c->e, cap * sizeof *grown);
        if (grown == NULL) return 0;
        c->e = grown;
        c->cap = cap;
    }
    Entry *slot = &c->e[c->n++];
    snprintf(slot->irq, sizeof slot->irq, "%s", irq);
    slot->total = value;
    return 1;
}

static int cmp_entry(const void *a, const void *b) {
    return strcmp(((const Entry *)a)->irq, ((const Entry *)b)->irq);
}

static int is_number(const char *s) {
    if (*s == '\0') return 0;
    for (; *s; ++s) {
        if (!isdigit((unsigned char)*s)) return 0;
    }
    return 1;
}

/* one row: "43:" or "LOC:", then per CPU counts, stop at the text */
static void parse_row(Counts *total, char *line) {
    const char *ws = " \t\r\n";
    char *irq = strtok(line, ws);
    if (irq == NULL) return;
    for (char *cell = strtok(NULL, ws); cell != NULL && is_number(cell); cell = strtok(NULL, ws))
        add(total, irq, strtoull(cell, NULL, 10));
}

static Counts snapshot(void) {          /* Counts: IRQ name -> total */
    Counts total = { NULL, 0, 0 };      /* summed over every CPU */
    FILE *in = fopen("/proc/interrupts", "r");
    if (in == NULL) return total;       /* no file: empty, like an ifstream that failed */
    static char line[16384];            /* one row per IRQ; many CPUs make long rows */
    if (fgets(line, sizeof line, in)) { /* skip the CPU0 CPU1 header */
        while (fgets(line, sizeof line, in)) parse_row(&total, line);
    }
    fclose(in);                         /* C has no destructor: close by hand */
    if (total.n) qsort(total.e, total.n, sizeof total.e[0], cmp_entry);
    return total;                       /* twice, 1 s apart: subtract */
}

/* the same loop over a text in memory: used for the built in texts when /proc/interrupts does not exist */
static Counts snapshot_of(const char *text) {
    Counts total = { NULL, 0, 0 };
    char line[512];
    int first = 1;
    while (*text) {
        const char *end = strchr(text, '\n');
        size_t len = end ? (size_t)(end - text) : strlen(text);
        if (len >= sizeof line) len = sizeof line - 1;
        memcpy(line, text, len);
        line[len] = '\0';
        if (!first) parse_row(&total, line);
        first = 0;
        text = end ? end + 1 : text + len;
    }
    if (total.n) qsort(total.e, total.n, sizeof total.e[0], cmp_entry);
    return total;
}

static uint64_t grew(const Counts *before, const Counts *after, const char *irq) {
    const Entry *a = find(after, irq);
    const Entry *b = find(before, irq);
    uint64_t now = a ? a->total : 0;
    uint64_t was = b ? b->total : 0;
    return now > was ? now - was : 0;
}

static int print_changed(const Counts *before, const Counts *after, double seconds) {
    int changed = 0;
    for (size_t i = 0; i < after->n; ++i) {
        uint64_t delta = grew(before, after, after->e[i].irq);
        if (delta == 0) continue;
        ++changed;
        printf("  %s +%" PRIu64 "  (%" PRIu64 " per second)\n", after->e[i].irq, delta,
               (uint64_t)((double)delta / seconds));
    }
    return changed;
}

static const char *kBefore =
    "            CPU0     CPU1\n"
    "    1:          9        0  IO-APIC   1-edge       i8042\n"
    "   43:     120355        0  PCI-MSI 524288-edge    nvme0q1\n"
    "   57:       8812   301477  PCI-MSI 1048576-edge   eth0-rx-0\n"
    "  LOC:     914022   887310  Local timer interrupts\n";
static const char *kAfter =
    "            CPU0     CPU1\n"
    "    1:          9        0  IO-APIC   1-edge       i8042\n"
    "   43:     120355        0  PCI-MSI 524288-edge    nvme0q1\n"
    "   57:       8815   302901  PCI-MSI 1048576-edge   eth0-rx-0\n"
    "  LOC:     914272   887560  Local timer interrupts\n";

int main(void) {
    Counts warm = snapshot();            /* first read: opens the file once and warms the allocator */
    if (warm.n == 0) {
        counts_free(&warm);
        printf("no /proc/interrupts here: parsing two built in texts, one second apart (typical lines)\n");
        Counts before = snapshot_of(kBefore);
        Counts after = snapshot_of(kAfter);
        int changed = print_changed(&before, &after, 1.0);
        printf("%d of %zu rows changed: the NIC queue and the local timer\n", changed, after.n);
        int ok = changed == 2 && grew(&before, &after, "57:") == 1427 && grew(&before, &after, "LOC:") == 500;
        counts_free(&before);
        counts_free(&after);
        return ok ? 0 : 1;
    }
    counts_free(&warm);

    Counts before = snapshot();
    double t0 = now_ns();
    sleep_one_second();
    Counts after = snapshot();
    double seconds = (now_ns() - t0) / 1e9;

    printf("rows of /proc/interrupts that changed in %g s on this machine:\n", seconds);
    int changed = print_changed(&before, &after, seconds);
    printf("%d of %zu rows changed\n", changed, after.n);
    printf("LOC is the local timer; run ping or dd in another terminal and the device rows join the list\n");
    counts_free(&before);
    counts_free(&after);
    return 0;
}
