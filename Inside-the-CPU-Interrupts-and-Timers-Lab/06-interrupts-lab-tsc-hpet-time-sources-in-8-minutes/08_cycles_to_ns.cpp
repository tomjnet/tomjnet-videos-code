// TSC, HPET and Hardware Time Sources in 8 Minutes - slide 8: from cycles to nanoseconds
// Build: make 08_cycles_to_ns
#include <cstdint>
#include <initializer_list>
#include <iomanip>
#include <iostream>
#include <limits>

// the kernel's trick: no division when you ask for the time
// ns = (cycles * mult) >> shift, mult computed once per clocksource
struct Clocksource { std::uint64_t hz, mult; unsigned shift; };

Clocksource make(std::uint64_t hz, unsigned shift) {
    return {hz, (std::uint64_t{1'000'000'000} << shift) / hz, shift};
}
std::uint64_t to_ns(const Clocksource& c, std::uint64_t delta) {
    return (delta * c.mult) >> c.shift;  // one multiply, one shift
}
// tsc at 3 GHz: 3000 cycles, about 1000 ns; a tick is 1/3 ns
// hpet at 14.3 MHz: one tick is 69 ns, acpi_pm: one tick is 279 ns

struct Source { const char* name; std::uint64_t hz; };

int main() {
    const Source sources[] = {{"tsc (3 GHz model)", 3'000'000'000ULL}, {"hpet", 14'318'180ULL}, {"acpi_pm", 3'579'545ULL}};
    const std::uint64_t max64 = std::numeric_limits<std::uint64_t>::max();
    bool ok = true;

    std::cout << "model of a clocksource: ns = (cycles * mult) >> shift, shift = 24\n\n";
    std::cout << std::left << std::setw(20) << "clocksource" << std::right << std::setw(14) << "hz" << std::setw(14) << "mult"
              << std::setw(14) << "ns per tick" << std::setw(16) << "1 s of cycles" << std::setw(16) << "overflow after" << '\n';
    for (const Source& s : sources) {
        const Clocksource c = make(s.hz, 24);
        const std::uint64_t one_second = to_ns(c, c.hz);              // a whole second of cycles, converted
        const std::uint64_t safe_cycles = max64 / c.mult;             // beyond this delta * mult wraps around
        std::cout << std::left << std::setw(20) << s.name << std::right << std::setw(14) << c.hz << std::setw(14) << c.mult
                  << std::setw(14) << std::fixed << std::setprecision(2) << 1e9 / static_cast<double>(c.hz)
                  << std::setw(13) << one_second << " ns" << std::setw(14) << safe_cycles / c.hz << " s" << '\n';
        // mult is rounded down, so the model may lose a little but must never run ahead
        if (one_second > 1'000'000'000ULL || 1'000'000'000ULL - one_second > 1000) ok = false;
    }

    const Clocksource tsc = make(3'000'000'000ULL, 24);
    std::cout << "\ntsc: 3000 cycles = " << to_ns(tsc, 3000) << " ns (mult is rounded down, so 999 and not 1000)\n";
    std::cout << "tsc: 1 cycle     = " << to_ns(tsc, 1) << " ns (a tick is a third of a nanosecond)\n";

    // the trade the kernel makes when it picks shift: precision against the largest delta it can convert
    std::cout << "\nshift   lost per second   delta * mult overflows after (tsc at 3 GHz)\n";
    for (unsigned shift : {16u, 24u, 32u}) {
        const Clocksource c = make(3'000'000'000ULL, shift);
        std::cout << std::setw(5) << shift << std::setw(15) << 1'000'000'000ULL - to_ns(c, c.hz) << " ns" << std::setw(20)
                  << (max64 / c.mult) / c.hz << " s\n";
    }
    std::cout << "\nthe kernel converts only the delta since its last update, so the product stays small;\n"
                 "NTP corrects a clock that runs fast or slow by trimming mult, not the hardware\n";

    if (!ok) {
        std::cout << "FAIL: one second of cycles did not convert to one second\n";
        return 1;
    }
    return 0;
}
