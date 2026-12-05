/* L1, L2 and L3 in 7 Minutes: The Cache Hierarchy - slide 6: the same files from c++ (C version of 06_sysfs_reader.cpp) */
/* Build: make 06_sysfs_reader_c */
#if defined(__linux__)
#define _GNU_SOURCE
#endif
#if defined(_MSC_VER)
#define _CRT_SECURE_NO_WARNINGS
#endif

#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

/* one folder per cache of cpu0: index0 L1d, index1 L1i, index2 L2 ...
   C has no std::string: the caller passes the buffer, the first line lands in it */
static const char *field(int index, const char *name, char *value, size_t cap) {
    char path[128];
    snprintf(path, sizeof path, "/sys/devices/system/cpu/cpu0/cache/index%d/%s", index, name);
    value[0] = '\0';
    FILE *f = fopen(path, "r");
    if (f != NULL) {
        if (fgets(value, (int)cap, f) == NULL) value[0] = '\0';
        value[strcspn(value, "\r\n")] = '\0';   /* getline drops the newline, so do we */
        fclose(f);
    }
    return value;                           /* stays empty: file is missing */
}
/* level, type, size, ways_of_associativity, number_of_sets,
   coherency_line_size, shared_cpu_list: who shares this cache
   size = ways x sets x line size: 12 x 64 x 64 B = 48 KiB */

/* "48K", "1024K", "16M" or a plain number of bytes; 0 when the text is empty or not a number */
static uint64_t to_bytes(const char *text) {
    uint64_t n = 0;
    size_t i = 0;
    while (text[i] >= '0' && text[i] <= '9') {
        n = n * 10 + (uint64_t)(text[i] - '0');
        ++i;
    }
    if (text[i] == 'K') n *= 1024;
    if (text[i] == 'M') n *= 1024 * 1024;
    if (text[i] == 'G') n *= 1024ull * 1024 * 1024;
    return n;
}

#if defined(__linux__)
static const char *shown(const char *value) { return value[0] == '\0' ? "?" : value; }
#endif

int main(void) {
    /* the arithmetic of the slide runs everywhere: a cache size is nothing but ways x sets x line size */
    const uint64_t ways = 12, sets = 64, line = 64;
    printf("typical L1d: %" PRIu64 " ways x %" PRIu64 " sets x %" PRIu64 " B line = %" PRIu64 " KiB\n",
           ways, sets, line, ways * sets * line / 1024);
    printf("lscpu and sysfs print that size as 48K: %" PRIu64 " B, %s\n", to_bytes("48K"),
           to_bytes("48K") == ways * sets * line ? "the same number" : "NOT the same number");

#if defined(__linux__)
    int found = 0;
    for (int index = 0; index < 16; ++index) {
        char level[64], type[64], size[64], w[64], s[64], l[64], shared[256];
        field(index, "level", level, sizeof level);
        if (level[0] == '\0') break;                     /* no more index folders (or no sysfs at all) */
        ++found;
        field(index, "type", type, sizeof type);
        field(index, "size", size, sizeof size);
        field(index, "ways_of_associativity", w, sizeof w);
        field(index, "number_of_sets", s, sizeof s);
        field(index, "coherency_line_size", l, sizeof l);
        field(index, "shared_cpu_list", shared, sizeof shared);
        printf("index%d: L%s %s, size %s, ways %s, sets %s, line %s B, shared by cpus %s\n", index, level,
               shown(type), shown(size), shown(w), shown(s), shown(l), shown(shared));
        const uint64_t product = to_bytes(w) * to_bytes(s) * to_bytes(l);
        if (product == 0)
            printf("  ways, sets or line size not reported here (a hypervisor may hide them)\n");
        else if (product == to_bytes(size))
            printf("  check: ways x sets x line = %" PRIu64 " B = size\n", product);
        else
            printf("  ways x sets x line = %" PRIu64 " B, size says %" PRIu64
                   " B: the hypervisor reports its own numbers\n", product, to_bytes(size));
    }
    if (found == 0)
        printf("no /sys/devices/system/cpu/cpu0/cache here: on real Linux hardware this prints one line per\n"
               "cache (L1d, L1i, L2, L3) with its size, ways, sets, line size and the cpus that share it\n");
    else
        printf("private caches list one core (and its hyperthread sibling); the shared L3 lists every core\n");
#else
    printf("this sample needs Linux: it would print level, type, size, ways, sets, line size and\n"
           "shared_cpu_list of every cache of cpu0 from /sys/devices/system/cpu/cpu0/cache/index*\n");
    char level[64];
    printf("probe from here: level of index0 is \"%s\" (empty: the file is missing)\n",
           field(0, "level", level, sizeof level));
#endif
    return 0;
}
