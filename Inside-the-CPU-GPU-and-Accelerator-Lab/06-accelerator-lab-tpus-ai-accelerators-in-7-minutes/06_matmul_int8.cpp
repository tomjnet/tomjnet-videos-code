// TPUs and AI Accelerators in 7 Minutes - slide 6: int8 matrix multiply and the error
// Build: make 06_matmul_int8
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <random>
#include <vector>

// slide 2: the float reference
static void matmul(const float* a, const float* b, float* c, int n) {
    for (int i = 0; i < n; ++i)
        for (int j = 0; j < n; ++j) {
            float acc = 0.0f;
            for (int k = 0; k < n; ++k)
                acc += a[i * n + k] * b[k * n + j];
            c[i * n + j] = acc;
        }
}

// slide 5: symmetric int8 with one scale per tensor
static float scale_of(const float* x, int n) {
    float top = 0.0f;
    for (int i = 0; i < n; ++i) top = std::max(top, std::fabs(x[i]));
    return top / 127.0f;
}
static std::int8_t quantize(float v, float scale) {
    float q = std::round(v / scale);
    return static_cast<std::int8_t>(std::clamp(q, -127.0f, 127.0f));
}

// int8 inputs, int32 accumulator: 127 * 127 * n must not overflow
// integer MAC steps, one rescale per output cell: scale_a * scale_b
void matmul_i8(const std::int8_t* a, const std::int8_t* b, float* c,
               int n, float scale_a, float scale_b) {
    for (int i = 0; i < n; ++i)
        for (int j = 0; j < n; ++j) {
            std::int32_t acc = 0;                 // as a MAC cell does
            for (int k = 0; k < n; ++k)
                acc += a[i * n + k] * b[k * n + j];
            c[i * n + j] = static_cast<float>(acc) * scale_a * scale_b;
        }
}

// the same bits on every toolchain: a float in [-1, 1) straight from the generator
static float next_unit(std::mt19937& rng) {
    return static_cast<float>(rng() >> 8) * (2.0f / 16777216.0f) - 1.0f;
}

// quantizes both inputs, multiplies both ways, prints the error; returns the relative error
static double compare(const std::vector<float>& a, const std::vector<float>& b, int n) {
    const std::size_t cells = a.size();
    const float scale_a = scale_of(a.data(), static_cast<int>(cells));
    const float scale_b = scale_of(b.data(), static_cast<int>(cells));
    std::vector<std::int8_t> qa(cells), qb(cells);
    for (std::size_t i = 0; i < cells; ++i) { qa[i] = quantize(a[i], scale_a); qb[i] = quantize(b[i], scale_b); }

    std::vector<float> ref(cells), got(cells);
    matmul(a.data(), b.data(), ref.data(), n);
    matmul_i8(qa.data(), qb.data(), got.data(), n, scale_a, scale_b);

    double max_err = 0.0, sum_err = 0.0, max_out = 0.0;
    for (std::size_t i = 0; i < cells; ++i) {
        const double err = std::fabs(static_cast<double>(got[i]) - static_cast<double>(ref[i]));
        max_err = std::max(max_err, err);
        sum_err += err;
        max_out = std::max(max_out, std::fabs(static_cast<double>(ref[i])));
    }
    std::cout << "  scale_a " << std::setprecision(6) << scale_a << ", scale_b " << scale_b << '\n';
    std::cout << "  first cell: float " << std::setprecision(4) << ref[0] << ", int8 " << got[0] << '\n';
    std::cout << "  largest output " << max_out << ", max error " << max_err << ", mean error "
              << sum_err / static_cast<double>(cells) << '\n';
    std::cout << "  max error relative to the largest output: " << std::setprecision(2)
              << 100.0 * max_err / max_out << " percent\n";
    return max_err / max_out;
}

int main() {
    std::cout << std::fixed;
    const int n = 64;
    const std::size_t cells = static_cast<std::size_t>(n) * static_cast<std::size_t>(n);
    std::cout << "accumulator headroom: 127 * 127 * " << n << " = " << 127LL * 127LL * n
              << ", int32 holds 2147483647\n\n";

    std::mt19937 rng(42);
    std::vector<float> a(cells), b(cells);
    for (std::size_t i = 0; i < cells; ++i) { a[i] = next_unit(rng); b[i] = next_unit(rng); }

    std::cout << "values in [-1, 1), n = " << n << ":\n";
    const double clean = compare(a, b, n);
    if (clean > 0.05) {
        std::cout << "the int8 product is further from float than quantization explains\n";
        return 1;
    }

    std::cout << "\nthe same inputs with one outlier (a[0] = 40.0):\n";
    a[0] = 40.0f;
    const double outlier = compare(a, b, n);
    std::cout << "\nrelative error grew " << std::setprecision(1) << outlier / clean
              << " times: one value stretched scale_a for the whole tensor\n";
    std::cout << "bytes per matrix: " << cells * sizeof(float) << " as float, " << cells * sizeof(std::int8_t)
              << " as int8\n";
    return 0;
}
