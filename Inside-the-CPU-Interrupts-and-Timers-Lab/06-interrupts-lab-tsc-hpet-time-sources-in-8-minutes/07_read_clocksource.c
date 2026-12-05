/* TSC, HPET and Hardware Time Sources in 8 Minutes - slide 7: reading the clocksource from c++ (C version of 07_read_clocksource.cpp) */
/* Build: make 07_read_clocksource_c */
#if defined(__linux__)
#define _GNU_SOURCE                  /* sched_setaffinity, CPU_SET, O_DIRECT, clock_gettime */
#endif
#if defined(_MSC_VER)
#define _CRT_SECURE_NO_WARNINGS      /* fopen, strerror: MSVC deprecates the standard names */
#endif

#include <stdbool.h>
#include <stdio.h>
#include <string.h>

/* sysfs: one small text file per question, no root needed */
#define DIR_PATH "/sys/devices/system/clocksource/clocksource0/"

/* one open, one read; not Linux: the file is missing and out stays empty */
static void read_line(const char *path, char *out, size_t size) {
    out[0] = '\0';
    FILE *in = fopen(path, "r");
    if (in == NULL) return;
    if (fgets(out, (int)size, in) == NULL) out[0] = '\0';
    fclose(in);
    out[strcspn(out, "\r\n")] = '\0';
}
/* current_clocksource:   tsc               bare metal, healthy */
/* available_clocksource: tsc hpet acpi_pm */
/* in a VM: kvm-clock or hyperv_clocksource_tsc_page */

/* what the name means for the cost of a timestamp (x86 Linux names) */
static const char *verdict(const char *name) {
    if (strcmp(name, "tsc") == 0) return "fast path: the vDSO reads the TSC, no system call";
    if (strcmp(name, "kvm-clock") == 0 || strcmp(name, "hyperv_clocksource_tsc_page") == 0)
        return "fast path: a paravirtual clock, the vDSO reads the TSC plus a page of scale data";
    if (strcmp(name, "hpet") == 0 || strcmp(name, "acpi_pm") == 0)
        return "SLOW PATH: every timestamp is a system call plus a read on the chipset";
    return "not a name this sample knows: measure it with 09_back_to_back";
}

/* the TSC flags of the first CPU in /proc/cpuinfo (empty when the file is missing) */
static bool has_flag(const char *flags, const char *flag) {
    size_t len = strlen(flag);
    const char *p = flags;
    while (*p != '\0') {
        p += strspn(p, " \t:");                 /* skip separators */
        size_t w = strcspn(p, " \t");           /* length of the next word */
        if (w == len && strncmp(p, flag, len) == 0) return true;
        p += w;
    }
    return false;
}

static char g_line[8192];                       /* a flags line is a few hundred words */

static bool cpu_flags(char *out, size_t size) {
    out[0] = '\0';
    FILE *in = fopen("/proc/cpuinfo", "r");
    if (in == NULL) return false;
    bool found = false;
    while (fgets(g_line, (int)sizeof g_line, in) != NULL) {
        if (strncmp(g_line, "flags", 5) == 0) {
            g_line[strcspn(g_line, "\r\n")] = '\0';
            snprintf(out, size, "%s", g_line);
            found = true;
            break;
        }
    }
    fclose(in);
    return found;
}

static char g_flags[8192];

int main(void) {
    char current[256], available[256];
    read_line(DIR_PATH "current_clocksource", current, sizeof current);
    read_line(DIR_PATH "available_clocksource", available, sizeof available);

    if (current[0] == '\0') {
        printf("this sample needs Linux: it would print the active clocksource (tsc, hpet, acpi_pm,\n"
               "kvm-clock, hyperv_clocksource_tsc_page), the candidates and the TSC flags of the CPU\n");
        printf("checked: %scurrent_clocksource\n", DIR_PATH);
        return 0;
    }

    printf("current_clocksource:   %s\n", current);
    printf("available_clocksource: %s\n", available);
    printf("verdict: %s\n", verdict(current));

    if (!cpu_flags(g_flags, sizeof g_flags)) {
        printf("/proc/cpuinfo has no flags line here\n");
        return 0;
    }
    const char *names[] = {"tsc", "constant_tsc", "nonstop_tsc", "rdtscp", "tsc_reliable", "tsc_known_freq"};
    printf("TSC flags of this CPU:\n");
    for (size_t i = 0; i < sizeof names / sizeof names[0]; ++i)
        printf("  %s: %s\n", names[i], has_flag(g_flags, names[i]) ? "yes" : "no");
    const bool invariant = has_flag(g_flags, "constant_tsc") && has_flag(g_flags, "nonstop_tsc");
    printf("%s", invariant ? "invariant TSC: constant rate, never stops\n"
                           : "no invariant TSC reported (a virtual machine may hide the flags)\n");
    return 0;
}
