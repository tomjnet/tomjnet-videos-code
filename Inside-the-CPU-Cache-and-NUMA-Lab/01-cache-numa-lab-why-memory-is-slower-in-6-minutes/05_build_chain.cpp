// Why Memory Is Slower Than Your CPU: The Memory Wall in 6 Minutes - slide 5: pointer chasing: build the chain
// Build: make 05_build_chain
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <numeric>
#include <random>
#include <utility>
#include <vector>

// one cycle through every slot, in random order (Sattolo shuffle)
// next[i] is the slot to visit after i: 4 bytes per slot
std::vector<std::uint32_t> make_chain(std::size_t slots) {
    std::vector<std::uint32_t> next(slots);
    std::iota(next.begin(), next.end(), 0u);
    std::mt19937 rng(42);                   // fixed seed: same work
    for (std::size_t i = slots - 1; i > 0; --i) {
        std::size_t j = rng() % i;          // j < i: one single cycle
        std::swap(next[i], next[j]);
    }
    return next;                            // no pattern to prefetch
}

// the ordinary shuffle, for contrast: j <= i allows a slot to keep itself, so the result has several cycles
static std::vector<std::uint32_t> make_plain_shuffle(std::size_t slots) {
    std::vector<std::uint32_t> next(slots);
    std::iota(next.begin(), next.end(), 0u);
    std::mt19937 rng(42);
    for (std::size_t i = slots - 1; i > 0; --i) {
        std::size_t j = rng() % (i + 1);
        std::swap(next[i], next[j]);
    }
    return next;
}

struct Cycles { std::size_t count; std::size_t shortest; std::size_t from_zero; };

static Cycles count_cycles(const std::vector<std::uint32_t>& next) {
    std::vector<char> seen(next.size(), 0);
    Cycles c{0, next.size(), 0};
    for (std::size_t start = 0; start < next.size(); ++start) {
        if (seen[start]) continue;
        std::size_t len = 0;
        for (std::size_t i = start; !seen[i]; i = next[i]) {
            seen[i] = 1;
            ++len;
        }
        ++c.count;
        c.shortest = std::min(c.shortest, len);
        if (start == 0) c.from_zero = len;
    }
    return c;
}

int main() {
    const std::size_t slots = (std::size_t{16} << 10) / sizeof(std::uint32_t);   // 16 KiB of 4 byte slots
    std::vector<std::uint32_t> next = make_chain(slots);

    std::cout << "chain of " << slots << " slots, " << slots * sizeof(std::uint32_t) / 1024 << " KiB\n";
    std::cout << "first hops from slot 0:";
    std::uint32_t i = 0;
    for (int h = 0; h < 8; ++h) {
        std::cout << ' ' << i << " ->";
        i = next[i];
    }
    std::cout << ' ' << i << "\n";

    Cycles sattolo = count_cycles(next);
    std::cout << "Sattolo shuffle (j < i):  " << sattolo.count << " cycle, the walk from slot 0 visits "
              << sattolo.from_zero << " of " << slots << " slots\n";

    Cycles plain = count_cycles(make_plain_shuffle(slots));
    std::cout << "plain shuffle  (j <= i): " << plain.count << " cycles, shortest " << plain.shortest
              << ", the walk from slot 0 visits only " << plain.from_zero << " slots\n";
    std::cout << "a short cycle fits in the cache by accident and hides the level we want to measure\n";

    std::vector<std::uint32_t> again = make_chain(slots);
    std::cout << "fixed seed: a second build is " << (again == next ? "identical" : "DIFFERENT") << "\n";

    bool ok = sattolo.count == 1 && sattolo.from_zero == slots && again == next;
    if (!ok) std::cout << "FAIL: the chain is not one single cycle\n";
    return ok ? 0 : 1;
}
