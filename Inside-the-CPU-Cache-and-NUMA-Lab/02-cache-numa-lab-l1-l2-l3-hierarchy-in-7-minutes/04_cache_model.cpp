// L1, L2 and L3 in 7 Minutes: The Cache Hierarchy - slide 4: a tiny cache model
// Build: make 04_cache_model
#include <cstddef>
#include <deque>
#include <iostream>
#include <string>
#include <vector>

// 4 entries: misses(t, 4, 1) direct mapped, misses(t, 2, 2) 2 way
int misses(const std::vector<int>& trace, int sets, int ways) {
    std::vector<std::deque<int>> cache(sets);  // front = most recent
    int n = 0;
    for (int block : trace) {
        auto& set = cache[block % sets];       // index bits pick a set
        if (std::erase(set, block) == 0) ++n;  // not in the set: a miss
        if (int(set.size()) == ways) set.pop_back();  // evict the LRU
        set.push_front(block);                 // now the youngest
    }
    return n;                                  // miss: one level down
}

// The same replay, one line per access, so the evictions can be followed by eye.
static void replay(const std::vector<int>& trace, int sets, int ways) {
    std::vector<std::deque<int>> cache(static_cast<std::size_t>(sets));
    for (int block : trace) {
        auto& set = cache[static_cast<std::size_t>(block % sets)];
        const bool hit = std::erase(set, block) != 0;
        std::string evicted = "";
        if (static_cast<int>(set.size()) == ways) {
            evicted = ", evicts block " + std::to_string(set.back());
            set.pop_back();
        }
        set.push_front(block);
        std::cout << "    block " << block << " -> set " << block % sets << ": " << (hit ? "hit" : "miss") << evicted << '\n';
    }
}

static void compare(const char* name, const std::vector<int>& t) {
    std::cout << name << ":";
    for (int block : t) std::cout << ' ' << block;
    std::cout << '\n';
    const int direct = misses(t, 4, 1);
    const int two_way = misses(t, 2, 2);
    std::cout << "  direct mapped, 4 sets x 1 way : " << direct << " misses of " << t.size() << '\n';
    replay(t, 4, 1);
    std::cout << "  2 way, 2 sets x 2 ways        : " << two_way << " misses of " << t.size() << '\n';
    replay(t, 2, 2);
}

int main() {
    // the trace of the slide: blocks 0 and 4 share set 0 of the direct mapped cache and keep evicting each other
    const std::vector<int> slide_trace{0, 4, 0, 4, 1, 1, 0, 4};
    compare("trace of the slide", slide_trace);

    // associativity is a trade: with 2 sets, blocks 0, 2 and 4 all land in set 0 and two ways are not enough,
    // while the direct mapped cache keeps block 2 alone in set 2
    const std::vector<int> unlucky{0, 2, 4, 0, 2, 4};
    compare("a trace where 2 way loses", unlucky);

    std::cout << "same 4 entries in both shapes: what changes is which blocks compete for the same set\n";
    const bool ok = misses(slide_trace, 4, 1) == 7 && misses(slide_trace, 2, 2) == 3;
    std::cout << (ok ? "check: 7 misses against 3, as on the slide\n" : "check FAILED: expected 7 misses against 3\n");
    return ok ? 0 : 1;
}
