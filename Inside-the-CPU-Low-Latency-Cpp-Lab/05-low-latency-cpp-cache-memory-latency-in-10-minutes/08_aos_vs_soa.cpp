// Cache, Memory and Latency in 10 Minutes: Why Data Layout Wins - slide 8: array of structs versus struct of arrays
// Build: make 08_aos_vs_soa
#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <vector>

static volatile std::uint64_t g_sink = 0;
static void sink(std::uint64_t x) { g_sink = g_sink + x; }   // keeps the result alive: the loop cannot be deleted

struct BenchResult { double min_ns; double median_ns; };

template <class F>
static BenchResult bench_ns(F&& f, int warmup = 3, int repeats = 21) {
    for (int i = 0; i < warmup; ++i) f();                     // warm up: caches, branch predictor, page faults
    std::vector<double> samples;
    samples.reserve(static_cast<std::size_t>(repeats));
    for (int i = 0; i < repeats; ++i) {
        auto t0 = std::chrono::steady_clock::now();
        f();
        auto t1 = std::chrono::steady_clock::now();
        samples.push_back(std::chrono::duration<double, std::nano>(t1 - t0).count());
    }
    std::sort(samples.begin(), samples.end());
    return BenchResult{samples.front(), samples[samples.size() / 2]};
}

int main() {
    const std::size_t n = 500000;       // 30 MB as an array of structs

    struct Order { double price; int qty; int id; char note[48]; };
    std::vector<Order> aos(n);          // 64 bytes each: one price
                                        // per cache line
    struct Orders { std::vector<double> price; std::vector<int> qty; };
    Orders soa;                         // prices packed: 8 per line
    soa.price.resize(n);
    soa.qty.resize(n);
    for (std::size_t i = 0; i < n; ++i) {                     // the same data in both layouts
        const double price = static_cast<double>(i % 100);    // small whole numbers: the sums are exact
        const int qty = static_cast<int>(i % 10);
        aos[i].price = price;
        aos[i].qty = qty;
        aos[i].id = static_cast<int>(i);
        aos[i].note[0] = 'x';
        soa.price[i] = price;
        soa.qty[i] = qty;
    }

    double a = 0, b = 0;
    BenchResult ta = bench_ns([&] {
        a = 0;
        for (const Order& o : aos) a += o.price;   // drags cold bytes in
        sink(static_cast<std::uint64_t>(a));
    });
    BenchResult tb = bench_ns([&] {
        b = 0;
        for (double p : soa.price) b += p;         // only hot data
        sink(static_cast<std::uint64_t>(b));
    });

    long long qa = 0, qb = 0;                                 // a cold field: both layouts hold the same data
    for (const Order& o : aos) qa += o.qty;
    for (int q : soa.qty) qb += q;

    std::cout << "sizeof(Order): " << sizeof(Order) << " bytes, sizeof(double): " << sizeof(double) << " bytes\n";
    std::cout << "prices per 64 byte cache line: array of structs " << (sizeof(Order) >= 64 ? 1 : 64 / sizeof(Order))
              << ", struct of arrays " << 64 / sizeof(double) << "\n";
    std::cout << "memory the price loop walks: " << n * sizeof(Order) / (1024 * 1024) << " MB against "
              << n * sizeof(double) / (1024 * 1024) << " MB\n";
    std::cout << "array of structs: sum " << a << ", " << ta.median_ns / 1e6 << " ms median (this machine)\n";
    std::cout << "struct of arrays: sum " << b << ", " << tb.median_ns / 1e6 << " ms median (this machine)\n";
    if (tb.median_ns > 0.0)
        std::cout << "array of structs / struct of arrays: " << ta.median_ns / tb.median_ns << " times\n";
    std::cout << "quantity sums match: " << (qa == qb ? "true" : "false") << "\n";
    return (a == b && qa == qb) ? 0 : 1;    // the only thing we assert
}
