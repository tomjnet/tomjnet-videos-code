// FPGAs in 8 Minutes: Pipelines and Deterministic Latency - slide 3: a lut is a truth table
// Build: make 03_lut
#include <cstdint>
#include <iostream>

// A 4 input LUT is 16 bits of configuration: a truth table.
struct Lut4 {
    std::uint16_t table;                 // loaded from the bitstream
    bool eval(unsigned a, unsigned b, unsigned c, unsigned d) const {
        unsigned index = a | (b << 1) | (c << 2) | (d << 3);
        return ((table >> index) & 1u) != 0;   // a lookup, no opcode
    }
};

static void print_truth_table(const char* name, const Lut4& lut) {
    std::cout << name << " (table = 0x" << std::hex << lut.table << std::dec << ")\n";
    std::cout << "  d c b a | out\n";
    for (unsigned i = 0; i < 16; ++i) {
        unsigned a = i & 1u, b = (i >> 1) & 1u, c = (i >> 2) & 1u, d = (i >> 3) & 1u;
        std::cout << "  " << d << ' ' << c << ' ' << b << ' ' << a << " |  " << lut.eval(a, b, c, d) << '\n';
    }
}

int main() {
    Lut4 and4{0x8000};   // only index 15 is 1: a AND b AND c AND d
    Lut4 xor4{0x6996};   // parity of the four inputs
    // Same silicon, 16 other bits, another gate: "reconfigurable".

    print_truth_table("and4", and4);
    print_truth_table("xor4", xor4);

    // Check the two tables against the gates they claim to be: every one of the 16 input patterns.
    int wrong = 0;
    for (unsigned i = 0; i < 16; ++i) {
        unsigned a = i & 1u, b = (i >> 1) & 1u, c = (i >> 2) & 1u, d = (i >> 3) & 1u;
        bool want_and = (a & b & c & d) != 0;
        bool want_xor = ((a ^ b ^ c ^ d) & 1u) != 0;
        if (and4.eval(a, b, c, d) != want_and) ++wrong;
        if (xor4.eval(a, b, c, d) != want_xor) ++wrong;
    }
    std::cout << "\nmismatches against a & b & c & d and a ^ b ^ c ^ d: " << wrong << '\n';

    // "Reconfigure": build the table of any 4 input function by evaluating it once per index.
    // This is what synthesis does for every LUT of a design; the bitstream carries the results.
    Lut4 majority{0};
    for (unsigned i = 0; i < 16; ++i) {
        unsigned ones = (i & 1u) + ((i >> 1) & 1u) + ((i >> 2) & 1u) + ((i >> 3) & 1u);
        if (ones >= 3) majority.table = static_cast<std::uint16_t>(majority.table | (1u << i));
    }
    std::cout << "majority of 4 (3 or more ones) needs table = 0x" << std::hex << majority.table << std::dec << '\n';
    std::cout << "majority.eval(1, 1, 1, 0) = " << majority.eval(1, 1, 1, 0)
              << ", majority.eval(1, 0, 1, 0) = " << majority.eval(1, 0, 1, 0) << '\n';
    std::cout << "a real 6 input LUT holds 64 bits; a mid range part has hundreds of thousands of them\n";
    return wrong == 0 ? 0 : 1;
}
