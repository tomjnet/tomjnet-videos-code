/* NUMA Topology and Memory Placement in 9 Minutes - slide 6: the topology from c++: sysfs (C version of 06_read_nodes.cpp) */
/* Build: make 06_read_nodes_c */
#if defined(__linux__)
#define _GNU_SOURCE                  /* sched_setaffinity, CPU_SET, O_DIRECT, clock_gettime */
#endif
#if defined(_MSC_VER)
#define _CRT_SECURE_NO_WARNINGS      /* fopen, strerror: MSVC deprecates the standard names */
#endif

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* "0-15,32-47" is 32 logical CPUs: the range notation of cpulist and of lscpu (portable, no Linux needed) */
static int count_cpus(const char *list) {
    int total = 0;
    const char *p = list;
    while (*p != '\0' && *p != '\n') {
        char *end = NULL;
        const long first = strtol(p, &end, 10);
        if (end == p) break;                   /* not a number: stop */
        long last = first;
        p = end;
        if (*p == '-') {
            last = strtol(p + 1, &end, 10);
            p = end;
        }
        total += (int)(last - first + 1);
        if (*p == ',') ++p;
    }
    return total;
}

#if defined(__linux__)
/* reads the first line of a sysfs file without the newline; 0 when the file is missing */
static int read_line(const char *path, char *out, size_t cap) {
    FILE *f = fopen(path, "r");
    if (f == NULL) return 0;
    if (fgets(out, (int)cap, f) == NULL) out[0] = '\0';
    fclose(f);
    out[strcspn(out, "\n")] = '\0';
    return 1;
}

static int count_nodes(const char *base) {
    int nodes = 0;
    char path[256];
    for (; nodes < 64; ++nodes) {
        snprintf(path, sizeof path, "%s%d/cpulist", base, nodes);
        FILE *f = fopen(path, "r");
        if (f == NULL) break;
        fclose(f);
    }
    return nodes;
}
#endif

int main(void) {
    printf("typical two socket server: node0 cpulist 0-15,32-47 = %d"
           " logical CPUs, distance row \"10 21\" = local 10, remote 21\n\n", count_cpus("0-15,32-47"));

#if defined(__linux__)
    /* sysfs: one folder per NUMA node, plain text files inside */
    const char *base = "/sys/devices/system/node/node";
    char path[256], c[512], d[256];
    for (int n = 0; n < 64; ++n) {
        snprintf(path, sizeof path, "%s%d/cpulist", base, n);
        if (!read_line(path, c, sizeof c)) break;   /* no more nodes; c = "0-15,32-47" */
        snprintf(path, sizeof path, "%s%d/distance", base, n);
        if (!read_line(path, d, sizeof d)) d[0] = '\0';   /* "10 21": local, remote */
        printf("node %d cpus %s distance %s\n", n, c, d);
        printf("  = %d logical CPUs on this node\n", count_cpus(c));
    }

    const int nodes = count_nodes(base);
    if (nodes == 0) {
        printf("no %s0 folder: this kernel exposes no NUMA information\n"
               "on a two socket server you would see node 0 and node 1 with distances 10 and 21\n", base);
    } else if (nodes == 1) {
        printf("\none node: every access is local, nothing to place\n"
               "(WSL, laptops and most virtual machines report this; a two socket server shows two rows)\n");
    } else {
        printf("\n%d nodes: placement matters here, run 07 and 08 next\n", nodes);
    }
#else
    printf("this sample needs Linux: it would list /sys/devices/system/node/nodeN with the cpulist\n"
           "and the distance row of every NUMA node\n");
#endif
    return 0;
}
