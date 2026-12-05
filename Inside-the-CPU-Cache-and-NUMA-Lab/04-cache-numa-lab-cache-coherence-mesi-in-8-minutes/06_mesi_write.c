/* Cache Coherence and MESI in 8 Minutes: How Cores Share Data - slide 6: writes invalidate the other copy (C version of 06_mesi_write.cpp) */
/* Build: make 06_mesi_write_c
   A model, not a measurement: it counts the messages real cores would exchange for the same accesses. */
#if defined(__linux__)
#define _GNU_SOURCE
#endif
#if defined(_MSC_VER)
#define _CRT_SECURE_NO_WARNINGS
#endif

#include <stdbool.h>
#include <stdio.h>

/* the model of slide 5; C has no enum class and no references, so a Line travels by pointer */
typedef enum { M, E, S, I } St;          /* one state per core, per line */
typedef struct { St core[2]; int invalidations; int transfers; } Line;

static Line line_new(void) {
    Line l = { { I, I }, 0, 0 };
    return l;
}

static void core_read(Line *l, int c) { /* a read on core c */
    int o = 1 - c;                      /* the other core */
    if (l->core[c] != I) return;        /* M, E or S: L1 hit, no traffic */
    if (l->core[o] == I) { l->core[c] = E; return; }  /* from RAM */
    l->core[o] = S;                     /* M or E over there: now Shared */
    l->core[c] = S;                     /* one cache to cache transfer */
    ++l->transfers;
}

/* write on core c: needs ownership, the line must end in Modified */
static void core_write(Line *l, int c) {
    int o = 1 - c;                      /* the other core */
    if (l->core[c] == I && l->core[o] != I)
        ++l->transfers;                 /* read for ownership: fetch it */
    if (l->core[o] != I) {              /* another valid copy exists */
        l->core[o] = I;                 /* invalidate it, wait for ack */
        ++l->invalidations;
    }
    l->core[c] = M;                     /* from M or E: no traffic */
}

static const char *name(St s) {
    switch (s) {
        case M:  return "Modified ";
        case E:  return "Exclusive";
        case S:  return "Shared   ";
        default: return "Invalid  ";
    }
}

static void show(const char *what, const Line *l) {
    printf("  %-16s core 0: %s  core 1: %s  transfers %d  invalidations %d\n",
           what, name(l->core[0]), name(l->core[1]), l->transfers, l->invalidations);
}

int main(void) {
    printf("the cheap paths: the line is already ours\n");
    Line a = line_new();
    core_read(&a, 0);   show("read  on core 0", &a);   /* Exclusive */
    core_write(&a, 0);  show("write on core 0", &a);   /* Exclusive to Modified: silent */
    core_write(&a, 0);  show("write on core 0", &a);   /* Modified stays Modified: free */
    const bool cheap_ok = a.invalidations == 0 && a.transfers == 0;

    printf("\nthe expensive path from Shared: invalidate the other copy\n");
    Line b = line_new();
    core_read(&b, 0);
    core_read(&b, 1);   show("both cores read", &b);
    core_write(&b, 1);  show("write on core 1", &b);   /* Shared to Modified, core 0 goes to Invalid */
    const bool shared_ok = b.invalidations == 1 && b.transfers == 1;

    printf("\nthe expensive path from Invalid: read for ownership\n");
    core_write(&b, 0);  show("write on core 0", &b);   /* fetch the line and invalidate core 1 in one request */
    const bool rfo_ok = b.invalidations == 2 && b.transfers == 2;

    printf("\ncheap paths without traffic: %s\nShared costs one invalidation: %s\n"
           "Invalid costs a transfer plus an invalidation: %s\n",
           cheap_ok ? "yes" : "NO", shared_ok ? "yes" : "NO", rfo_ok ? "yes" : "NO");
    return (cheap_ok && shared_ok && rfo_ok) ? 0 : 1;
}
