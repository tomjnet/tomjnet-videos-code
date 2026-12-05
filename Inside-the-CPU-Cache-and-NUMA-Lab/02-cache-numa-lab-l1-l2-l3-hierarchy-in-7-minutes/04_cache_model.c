/* L1, L2 and L3 in 7 Minutes: The Cache Hierarchy - slide 4: a tiny cache model (C version of 04_cache_model.cpp) */
/* Build: make 04_cache_model_c */
#if defined(__linux__)
#define _GNU_SOURCE
#endif
#if defined(_MSC_VER)
#define _CRT_SECURE_NO_WARNINGS
#endif

#include <stddef.h>
#include <stdio.h>

/* C has no std::deque: each set is a fixed array, slot 0 = most recent, plus a fill count */
#define MAX_SETS 8
#define MAX_WAYS 8

typedef struct {
    int blocks[MAX_SETS][MAX_WAYS];
    int size[MAX_SETS];
} Cache;

/* remove block from set s if present (the std::erase of the C++ version); returns 1 when it was there */
static int erase_block(Cache *c, int s, int block) {
    for (int i = 0; i < c->size[s]; ++i) {
        if (c->blocks[s][i] == block) {
            for (int j = i; j + 1 < c->size[s]; ++j) c->blocks[s][j] = c->blocks[s][j + 1];
            --c->size[s];
            return 1;
        }
    }
    return 0;
}

/* shift the set one slot down and put block at the front: now the youngest */
static void push_front(Cache *c, int s, int block) {
    for (int j = c->size[s]; j > 0; --j) c->blocks[s][j] = c->blocks[s][j - 1];
    c->blocks[s][0] = block;
    ++c->size[s];
}

/* one access: returns 1 on a hit; *evicted gets the LRU block pushed out, or -1 */
static int access_block(Cache *c, int block, int sets, int ways, int *evicted) {
    const int s = block % sets;                 /* index bits pick a set */
    const int hit = erase_block(c, s, block);   /* not in the set: a miss */
    *evicted = -1;
    if (c->size[s] == ways) {                   /* evict the LRU */
        *evicted = c->blocks[s][c->size[s] - 1];
        --c->size[s];
    }
    push_front(c, s, block);
    return hit;
}

/* 4 entries: misses(t, n, 4, 1) direct mapped, misses(t, n, 2, 2) 2 way */
static int misses(const int *trace, size_t len, int sets, int ways) {
    Cache c = {{{0}}, {0}};
    int n = 0;
    for (size_t i = 0; i < len; ++i) {
        int evicted;
        if (!access_block(&c, trace[i], sets, ways, &evicted)) ++n;
    }
    return n;                                   /* miss: one level down */
}

/* The same replay, one line per access, so the evictions can be followed by eye. */
static void replay(const int *trace, size_t len, int sets, int ways) {
    Cache c = {{{0}}, {0}};
    for (size_t i = 0; i < len; ++i) {
        const int block = trace[i];
        int evicted;
        const int hit = access_block(&c, block, sets, ways, &evicted);
        printf("    block %d -> set %d: %s", block, block % sets, hit ? "hit" : "miss");
        if (evicted >= 0) printf(", evicts block %d", evicted);
        printf("\n");
    }
}

static void compare(const char *name, const int *t, size_t len) {
    printf("%s:", name);
    for (size_t i = 0; i < len; ++i) printf(" %d", t[i]);
    printf("\n");
    const int direct = misses(t, len, 4, 1);
    const int two_way = misses(t, len, 2, 2);
    printf("  direct mapped, 4 sets x 1 way : %d misses of %zu\n", direct, len);
    replay(t, len, 4, 1);
    printf("  2 way, 2 sets x 2 ways        : %d misses of %zu\n", two_way, len);
    replay(t, len, 2, 2);
}

int main(void) {
    /* the trace of the slide: blocks 0 and 4 share set 0 of the direct mapped cache and keep evicting each other */
    static const int slide_trace[] = {0, 4, 0, 4, 1, 1, 0, 4};
    const size_t slide_len = sizeof slide_trace / sizeof slide_trace[0];
    compare("trace of the slide", slide_trace, slide_len);

    /* associativity is a trade: with 2 sets, blocks 0, 2 and 4 all land in set 0 and two ways are not enough,
       while the direct mapped cache keeps block 2 alone in set 2 */
    static const int unlucky[] = {0, 2, 4, 0, 2, 4};
    compare("a trace where 2 way loses", unlucky, sizeof unlucky / sizeof unlucky[0]);

    printf("same 4 entries in both shapes: what changes is which blocks compete for the same set\n");
    const int ok = misses(slide_trace, slide_len, 4, 1) == 7 && misses(slide_trace, slide_len, 2, 2) == 3;
    printf("%s", ok ? "check: 7 misses against 3, as on the slide\n" : "check FAILED: expected 7 misses against 3\n");
    return ok ? 0 : 1;
}
