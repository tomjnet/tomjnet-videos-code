/* Cache Coherence and MESI in 8 Minutes: How Cores Share Data - slide 7: replaying a trace: the ping pong (C version of 07_trace.cpp) */
/* Build: make 07_trace_c
   A model, not a measurement. Change the trace and watch the states. */
#if defined(__linux__)
#define _GNU_SOURCE
#endif
#if defined(_MSC_VER)
#define _CRT_SECURE_NO_WARNINGS
#endif

#include <stdio.h>

/* the model of slides 5 and 6; C has no enum class and no references, so a Line travels by pointer */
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
    printf("the walk from the state diagram\n");
    Line x = line_new();                     /* both cores start Invalid */
    show("start", &x);
    core_read(&x, 0);                        /* I to E: only copy, from RAM */
    show("read  on core 0", &x);
    core_write(&x, 0);                       /* E to M: silent, no traffic */
    show("write on core 0", &x);
    core_read(&x, 1);                        /* core 0 M to S, core 1 I to S */
    show("read  on core 1", &x);
    core_write(&x, 1);                       /* core 1 S to M, core 0 to I */
    show("write on core 1", &x);

    printf("\nthe first two rounds of the ping pong, on a copy of the line\n");
    Line peek = x;                           /* struct assignment copies the whole line */
    for (int i = 0; i < 2; ++i) {
        core_write(&peek, 0);  show("write on core 0", &peek);
        core_write(&peek, 1);  show("write on core 1", &peek);
    }

    for (int i = 0; i < 1000; ++i) {         /* ping pong: two writers */
        core_write(&x, 0);                   /* every write invalidates */
        core_write(&x, 1);                   /* the copy of the other core */
    }
    printf("\nafter 2000 writes\n");
    show("two writers", &x);

    Line y = line_new();                     /* the same 2000 writes from a single core */
    for (int i = 0; i < 2000; ++i) core_write(&y, 0);
    show("one writer", &y);

    printf("\ntwo writers: %d invalidations, one writer: %d\n"
           "same writes, same data: the only difference is who else touches the line\n",
           x.invalidations, y.invalidations);
    return (x.invalidations == 2001 && y.invalidations == 0) ? 0 : 1;
}
