/* Interrupt Affinity in 8 Minutes: Choose Which CPU Takes the IRQ - slide 5: list every irq with its affinity (C version of 05_list_irq_affinity.cpp) */
#if defined(__linux__)
#define _GNU_SOURCE
#endif
#if defined(_MSC_VER)
#define _CRT_SECURE_NO_WARNINGS
#endif
/* Build: make 05_list_irq_affinity_c
 *
 * C has no std::filesystem: walking /proc/irq needs opendir, readdir and stat, which are POSIX, so the
 * walk sits inside __linux__. Elsewhere, or without /proc/irq, it shows a typical listing and exits 0. */
#include <stdio.h>
#include <string.h>

#if defined(__linux__)
#include <dirent.h>
#include <errno.h>
#include <sys/stat.h>

/* First line of a small text file, or "-" when the file is missing or unreadable
 * (effective_affinity_list needs a recent kernel; WSL and virtual machines miss more). */
static void first_line(const char *file, char *out, size_t size) {
    FILE *in = fopen(file, "r");
    snprintf(out, size, "-");
    if (in == NULL) return;
    if (fgets(out, (int)size, in) == NULL) snprintf(out, size, "-");
    fclose(in);                                  /* no destructor in C: close by hand */
    out[strcspn(out, "\n")] = '\0';
    if (out[0] == '\0') snprintf(out, size, "-");
}
#endif

static void needs_linux(void) {
    printf("this sample needs Linux: it would list every IRQ of /proc/irq with its allowed\n"
           "and effective CPU lists. Typical lines on a 4 CPU machine with one NIC and one NVMe:\n"
           "IRQ 1  allowed 0-3  effective 0          (keyboard controller, legacy)\n"
           "IRQ 27  allowed 0-3  effective 2         (eth0-rx-0, movable)\n"
           "IRQ 45  allowed 0  effective 0           (nvme0q1, managed: one queue per CPU)\n"
           "IRQ 46  allowed 1  effective 1           (nvme0q2, managed)\n");
}

int main(void) {
#if defined(__linux__)
    struct stat st;
    if (stat("/proc/irq", &st) != 0 || !S_ISDIR(st.st_mode)) {
        needs_linux();
        return 0;
    }

    char line[512];
    first_line("/proc/irq/default_smp_affinity", line, sizeof line);
    printf("default for new IRQs (hex mask): %s\n\n", line);
    int irqs = 0;
    int narrowed = 0;

    /* one directory per IRQ under /proc/irq, plain text files inside
     * cost: open, read, close per file = 3 system calls, not hot path */
    DIR *dir = opendir("/proc/irq");
    if (dir == NULL) {
        printf("stopped early: /proc/irq: %s\n", strerror(errno));
    } else {
        struct dirent *e;
        char path[512];
        char allowed[512];
        char lands[512];
        while ((e = readdir(dir)) != NULL) {
            if (strcmp(e->d_name, ".") == 0 || strcmp(e->d_name, "..") == 0) continue;
            snprintf(path, sizeof path, "/proc/irq/%s", e->d_name);
            if (stat(path, &st) != 0 || !S_ISDIR(st.st_mode)) continue;   /* default_smp_affinity */
            snprintf(path, sizeof path, "/proc/irq/%s/smp_affinity_list", e->d_name);
            first_line(path, allowed, sizeof allowed);
            snprintf(path, sizeof path, "/proc/irq/%s/effective_affinity_list", e->d_name);
            first_line(path, lands, sizeof lands);
            printf("IRQ %s  allowed %s  effective %s\n", e->d_name, allowed, lands);
            ++irqs;
            if (strcmp(lands, "-") != 0 && strcmp(lands, allowed) != 0) ++narrowed;
        }
        closedir(dir);
    }

    printf("\n%d IRQ directories, %d where the effective list is narrower than the allowed list\n",
           irqs, narrowed);
    if (irqs < 8)
        printf("few IRQs: this looks like WSL or a virtual machine; a real machine shows one line per\n"
               "NIC and NVMe queue, usually allowed on many CPUs and effective on exactly one\n");
    return 0;
#else
    needs_linux();
    return 0;
#endif
}
