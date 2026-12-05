/* Interrupt Affinity in 8 Minutes: Choose Which CPU Takes the IRQ - slide 7: which cpu counter moved? (C version of 07_counter_delta.cpp) */
#if defined(__linux__)
#define _GNU_SOURCE
#endif
#if defined(_MSC_VER)
#define _CRT_SECURE_NO_WARNINGS
#endif
/* Build: make 07_counter_delta_c
 * Usage: ./07_counter_delta_c [irq]      irq is the row label of /proc/interrupts: 27, LOC, RES ...
 *
 * /proc/interrupts is plain text behind fopen, so there is no Linux only call to guard. Where the
 * file does not exist the program says so and runs the same code over two typical snapshots.
 * C has no std::vector: a table is a malloc'd array of rows, freed by free_table on every path. */
#include <ctype.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
static void sleep_ms(unsigned ms) { Sleep(ms); }
#else
#include <time.h>
static void sleep_ms(unsigned ms) {
    struct timespec ts = { (time_t)(ms / 1000u), (long)(ms % 1000u) * 1000000L };
    nanosleep(&ts, NULL);
}
#endif

typedef struct {                /* row label, one counter per CPU */
    char label[64];
    long long *counts;
    size_t n;
} Row;

typedef struct {
    Row *rows;
    size_t n;
} Table;

static void free_table(Table *t) {
    for (size_t i = 0; i < t->n; ++i) free(t->rows[i].counts);
    free(t->rows);
    t->rows = NULL;
    t->n = 0;
}

static bool all_digits(const char *s, size_t len) {
    for (size_t i = 0; i < len; ++i)
        if (s[i] < '0' || s[i] > '9') return false;
    return true;
}

/* Header line "CPU0 CPU1 ..." gives the column count; every row is "label: n n n n description". */
static Table parse_interrupts(const char *text) {
    Table t = { NULL, 0 };
    const char *line = text;
    const char *eol = strchr(line, '\n');
    if (eol == NULL) eol = line + strlen(line);
    if (line == eol) return t;
    size_t cpus = 0;
    for (const char *p = line; p < eol;) {                     /* count the words of the header */
        while (p < eol && isspace((unsigned char)*p)) ++p;
        if (p == eol) break;
        ++cpus;
        while (p < eol && !isspace((unsigned char)*p)) ++p;
    }
    size_t cap = 0;
    while (*eol != '\0') {
        line = eol + 1;
        eol = strchr(line, '\n');
        if (eol == NULL) eol = line + strlen(line);
        const char *colon = memchr(line, ':', (size_t)(eol - line));
        if (colon == NULL) continue;
        const char *start = line;
        while (start < colon && *start == ' ') ++start;
        if (t.n == cap) {
            size_t ncap = cap == 0 ? 64 : cap * 2;
            Row *grown = realloc(t.rows, ncap * sizeof *grown);
            if (grown == NULL) break;                           /* keep what was parsed */
            t.rows = grown;
            cap = ncap;
        }
        Row *row = &t.rows[t.n];
        size_t len = (size_t)(colon - start);
        if (len >= sizeof row->label) len = sizeof row->label - 1;
        memcpy(row->label, start, len);
        row->label[len] = '\0';
        row->n = 0;
        row->counts = cpus > 0 ? malloc(cpus * sizeof *row->counts) : NULL;
        if (row->counts == NULL && cpus > 0) break;
        for (const char *p = colon + 1; p < eol && row->n < cpus;) {
            while (p < eol && isspace((unsigned char)*p)) ++p;
            if (p == eol) break;
            const char *w = p;
            while (p < eol && !isspace((unsigned char)*p)) ++p;
            if (!all_digits(w, (size_t)(p - w))) break;        /* the description began */
            row->counts[row->n++] = strtoll(w, NULL, 10);
        }
        ++t.n;
    }
    return t;
}

/* Two typical snapshots, one second apart, after IRQ 27 was moved to CPU 2. */
static const char *typical[2] = {
    "           CPU0       CPU1       CPU2       CPU3\n"
    "  1:         9          0          0          0   IO-APIC   1-edge      i8042\n"
    " 27:     90210          0       1200          0   PCI-MSI 524288-edge   eth0-rx-0\n"
    " 45:      3100          0          0          0   PCI-MSI 1048577-edge  nvme0q1\n"
    "LOC:    501200     498800     120400     119900   Local timer interrupts\n",
    "           CPU0       CPU1       CPU2       CPU3\n"
    "  1:         9          0          0          0   IO-APIC   1-edge      i8042\n"
    " 27:     90210          0       2050          0   PCI-MSI 524288-edge   eth0-rx-0\n"
    " 45:      3140          0          0          0   PCI-MSI 1048577-edge  nvme0q1\n"
    "LOC:    501450     499050     120650     120150   Local timer interrupts\n"};

static bool g_real = false;   /* true when /proc/interrupts could be read */
static int g_reads = 0;       /* which typical snapshot comes next */

/* the whole file into one malloc'd string; /proc files report size 0, so read until EOF */
static char *slurp(FILE *f) {
    size_t cap = 4096, len = 0;
    char *buf = malloc(cap);
    if (buf == NULL) return NULL;
    for (;;) {
        if (len + 1 == cap) {
            char *grown = realloc(buf, cap * 2);
            if (grown == NULL) break;
            buf = grown;
            cap *= 2;
        }
        size_t got = fread(buf + len, 1, cap - 1 - len, f);
        if (got == 0) break;
        len += got;
    }
    buf[len] = '\0';
    return buf;
}

static Table read_table(void) {
    FILE *file = fopen("/proc/interrupts", "r");
    if (file != NULL) {
        g_real = true;
        char *text = slurp(file);
        fclose(file);
        Table t = { NULL, 0 };
        if (text != NULL) t = parse_interrupts(text);
        free(text);
        return t;
    }
    return parse_interrupts(typical[g_reads++ % 2]);
}

/* the counters of one row as a malloc'd copy (caller frees), or NULL with *n = 0 */
static long long *counts_of(const char *irq, size_t *n) {
    Table t = read_table();
    long long *out = NULL;
    *n = 0;
    for (size_t i = 0; i < t.n; ++i)
        if (strcmp(t.rows[i].label, irq) == 0) {
            out = t.rows[i].counts;             /* take ownership: C has no std::move, just a pointer */
            *n = t.rows[i].n;
            t.rows[i].counts = NULL;
            break;
        }
    free_table(&t);
    if (*n == 0) { free(out); out = NULL; }
    return out;
}

static long long total(const Row *row) {
    long long sum = 0;
    for (size_t i = 0; i < row->n; ++i) sum += row->counts[i];
    return sum;
}

int main(int argc, char **argv) {
    Table warm = read_table();                  /* warm up read: the first read of a /proc file can itself */
    g_reads = 0;                                /* cause a little activity, so no baseline comes from it */
    const size_t warm_rows = warm.n;
    free_table(&warm);
    if (!g_real)
        printf("this sample needs Linux: it would read /proc/interrupts twice and name the CPUs whose\n"
               "counter grew. Same code over two typical snapshots (IRQ 27 already moved to CPU 2):\n");

    char irq[64];
    snprintf(irq, sizeof irq, "%s", argc > 1 ? argv[1] : "");
    if (irq[0] == '\0') {                       /* no argument: take the row that changes the most */
        Table a = read_table();
        if (g_real) sleep_ms(200);
        Table b = read_table();
        g_reads = 0;
        long long best_device = 0;              /* device rows have a number as label: prefer them */
        long long best_any = 0;
        char any_row[64] = "";
        for (size_t i = 0; i < a.n && i < b.n; ++i) {
            if (strcmp(a.rows[i].label, b.rows[i].label) != 0) continue;
            const bool device_row = all_digits(a.rows[i].label, strlen(a.rows[i].label));
            const long long grew = total(&b.rows[i]) - total(&a.rows[i]);
            if (device_row && grew > best_device) { best_device = grew; snprintf(irq, sizeof irq, "%s", a.rows[i].label); }
            if (grew > best_any) { best_any = grew; snprintf(any_row, sizeof any_row, "%s", a.rows[i].label); }
        }
        if (irq[0] == '\0') snprintf(irq, sizeof irq, "%s", any_row);   /* WSL: often only LOC, RES or a Hyper-V row moves */
        if (irq[0] == '\0' && a.n > 0) snprintf(irq, sizeof irq, "%s", a.rows[0].label);
        free_table(&a);
        free_table(&b);
    }
    size_t probe_n = 0;
    free(counts_of(irq, &probe_n));
    if (irq[0] == '\0' || probe_n == 0) {
        printf("no row named '%s' with per CPU counters in /proc/interrupts (%zu rows read)\n", irq, warm_rows);
        return 0;
    }
    g_reads = 0;
    printf("watching row %s for one second\n", irq);

    /* /proc/interrupts: one row per IRQ, one column per CPU
     * cost: two reads of one small file, one second apart */
    size_t before_n = 0, after_n = 0;
    long long *before = counts_of(irq, &before_n);      /* irq = "27" */
    sleep_ms(1000);
    long long *after = counts_of(irq, &after_n);
    bool any = false;
    for (size_t cpu = 0; cpu < after_n; ++cpu) {
        long long was = cpu < before_n ? before[cpu] : 0;   /* a CPU that came online in between */
        long long delta = after[cpu] - was;
        if (delta > 0)                      /* this CPU took the IRQ */
            printf("CPU%zu  +%lld interrupts per second\n", cpu, delta);
        any = any || delta > 0;
    }
    free(before);
    free(after);

    if (!any) printf("no CPU counter grew: a quiet IRQ, make it fire (ping, disk read) and run again\n");
    printf("move the IRQ with 06_move_irq.sh, run this again: another CPU is named, the old one is gone\n");
    return 0;
}
