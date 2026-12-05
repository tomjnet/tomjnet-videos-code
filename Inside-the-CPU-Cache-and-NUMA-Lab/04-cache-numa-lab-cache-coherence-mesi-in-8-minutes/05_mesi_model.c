/* Cache Coherence and MESI in 8 Minutes: How Cores Share Data - slide 5: mesi as a model in c (C version of 05_mesi_model.cpp) */
/* Build: make 05_mesi_model_c
   A model, not a measurement: the real state bits live inside the CPU and no program can read them. */
#if defined(__linux__)
#define _GNU_SOURCE
#endif
#if defined(_MSC_VER)
#define _CRT_SECURE_NO_WARNINGS
#endif

#include <stdio.h>

/* C has no enum class: plain enumerators, and a Line passed by pointer instead of by reference */
typedef enum { M, E, S, I } St;          /* one state per core, per line */
typedef struct { St core[2]; int invalidations; int transfers; } Line;

static Line line_new(void) {            /* no default member initializers in C */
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
    printf("MESI model: two cores, one cache line, reads only\n");
    Line x = line_new();
    show("start", &x);
    core_read(&x, 0);  show("read  on core 0", &x);   /* Invalid to Exclusive: loaded from RAM, the only copy */
    core_read(&x, 0);  show("read  on core 0", &x);   /* a hit: nothing changes */
    core_read(&x, 1);  show("read  on core 1", &x);   /* core 0 supplies the data: both Shared, one transfer */
    for (int i = 0; i < 1000; ++i) { core_read(&x, 0); core_read(&x, 1); }
    show("2000 more reads", &x);

    printf("\nreads never invalidate anybody: %d invalidations, %d transfer in total\n"
           "that is why read mostly data scales across cores\n",
           x.invalidations, x.transfers);
    return (x.invalidations == 0 && x.transfers == 1) ? 0 : 1;
}
