/* Interrupt Affinity in 8 Minutes: Choose Which CPU Takes the IRQ - slide 3: cpu masks: hex and list (C version of 03_mask_to_list.cpp) */
#if defined(__linux__)
#define _GNU_SOURCE
#endif
#if defined(_MSC_VER)
#define _CRT_SECURE_NO_WARNINGS
#endif
/* Build: make 03_mask_to_list_c
 * C has no std::string: every function writes into a caller buffer of LIST_MAX chars. */
#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define LIST_MAX 256   /* 64 CPUs as "0,1,2,...,63" needs under 200 chars */

/* append text to a buffer of LIST_MAX chars, never past its end */
static void append(char *out, const char *text) {
    size_t used = strlen(out);
    snprintf(out + used, LIST_MAX - used, "%s", text);
}

/* smp_affinity is a hex mask: bit n set = CPU n may take the IRQ */
static void mask_to_list(uint64_t mask, char *out) {   /* f0 -> 4,5,6,7 */
    char num[16];
    out[0] = '\0';
    for (int cpu = 0; cpu < 64; ++cpu)
        if ((mask >> cpu) & 1u) {                         /* one test per CPU */
            snprintf(num, sizeof num, "%s%d", out[0] == '\0' ? "" : ",", cpu);
            append(out, num);
        }
}

/* The kernel prints runs as ranges (4-7). Same walk, but a run of set bits becomes first-last. */
static void mask_to_ranges(uint64_t mask, char *out) {
    char num[32];
    out[0] = '\0';
    for (int cpu = 0; cpu < 64; ++cpu) {
        if (!((mask >> cpu) & 1u)) continue;
        int last = cpu;
        while (last < 63 && ((mask >> (last + 1)) & 1u)) ++last;
        if (out[0] != '\0') append(out, ",");
        if (last > cpu) snprintf(num, sizeof num, "%d-%d", cpu, last);
        else snprintf(num, sizeof num, "%d", cpu);
        append(out, num);
        cpu = last;
    }
}

/* one decimal number from [*p, end): 1 on success, 0 when no digit is there (std::stoi would throw) */
static int read_int(const char **p, const char *end, int *value) {
    const char *s = *p;
    long v = 0;
    if (s >= end || *s < '0' || *s > '9') return 0;
    while (s < end && *s >= '0' && *s <= '9' && v < 1000) v = v * 10 + (*s++ - '0');
    *value = (int)v;
    *p = s;
    return 1;
}

/* The other direction: "0,2,4-7" -> mask. Returns 0 for text that is not a CPU list. */
static uint64_t list_to_mask(const char *list) {
    uint64_t mask = 0;
    const char *pos = list;
    const char *stop = list + strlen(list);
    while (pos < stop) {
        const char *end = strchr(pos, ',');
        if (end == NULL) end = stop;
        int first = 0, last = 0;
        const char *p = pos;
        if (!read_int(&p, end, &first)) return 0;      /* C has no exceptions: a return code instead */
        last = first;
        if (p < end && *p == '-') {
            ++p;
            if (!read_int(&p, end, &last)) return 0;
        }
        if (first < 0 || last > 63 || first > last) return 0;
        for (int cpu = first; cpu <= last; ++cpu) mask |= (uint64_t)1 << cpu;
        pos = end + 1;
    }
    return mask;
}

/* Above 32 CPUs the file shows groups of 8 hex digits, highest first: "00000003,ffffffff". */
static uint64_t parse_kernel_mask(const char *text) {
    char digits[LIST_MAX];
    size_t n = 0;
    for (const char *c = text; *c != '\0' && n + 1 < sizeof digits; ++c)
        if (*c != ',') digits[n++] = *c;
    digits[n] = '\0';
    return (uint64_t)strtoull(digits, NULL, 16);
}

static void to_hex(uint64_t mask, char *out) {
    snprintf(out, LIST_MAX, "%" PRIx64, mask);
}

int main(void) {
    uint64_t mask = (uint64_t)strtoull("f0", NULL, 16);   /* 0xf0 = 1111 0000 */
    char buf[LIST_MAX];
    char hex[LIST_MAX];

    printf("smp_affinity f0 as bits, CPU7 on the left: ");
    for (int cpu = 7; cpu >= 0; --cpu) printf("%u%s", (unsigned)((mask >> cpu) & 1u), cpu == 4 ? " " : "");
    mask_to_list(mask, buf);
    printf("\n  mask_to_list   : %s", buf);
    mask_to_ranges(mask, buf);
    printf("\n  as the kernel  : %s   (smp_affinity_list)\n\n", buf);

    printf("hex mask -> list\n");
    const char *masks[] = {"1", "3", "4", "f", "f0", "55", "ff00", "00000003,ffffffff"};
    for (size_t i = 0; i < sizeof masks / sizeof masks[0]; ++i) {
        mask_to_ranges(parse_kernel_mask(masks[i]), buf);
        printf("  %s  ->  %s\n", masks[i], buf);
    }

    printf("\nlist -> hex mask (what you would echo into smp_affinity)\n");
    int failures = 0;
    const char *lists[] = {"0", "2", "0-1", "4-7", "0,2,5", "2-3,6-7", "0-33"};
    for (size_t i = 0; i < sizeof lists / sizeof lists[0]; ++i) {
        const uint64_t m = list_to_mask(lists[i]);
        mask_to_ranges(m, buf);
        const int round_trip = strcmp(buf, lists[i]) == 0;
        if (!round_trip) ++failures;
        to_hex(m, hex);
        printf("  %s  ->  %s%s\n", lists[i], hex, round_trip ? "" : "   ROUND TRIP FAILED");
    }

    to_hex(list_to_mask("2"), hex);
    printf("\nmoving IRQ 27 to CPU 2 only: echo %s into smp_affinity, or echo 2 into smp_affinity_list\n", hex);
    return failures == 0 ? 0 : 1;
}
