// TPUs and AI Accelerators in 7 Minutes - slide 5: quantize with a scale factor
// Build: make 05_quantize
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <vector>

// symmetric int8: real value = scale * q, with q in -127..127
// 4 bytes become 1: a quarter of the memory traffic per weight
float scale_of(const float* x, int n) {
    float top = 0.0f;
    for (int i = 0; i < n; ++i) top = std::max(top, std::fabs(x[i]));
    return top / 127.0f;                  // largest value maps to 127
}
std::int8_t quantize(float v, float scale) {
    float q = std::round(v / scale);      // nearest step: the error
    return static_cast<std::int8_t>(std::clamp(q, -127.0f, 127.0f));
}

// prints the round trip of every value and returns the worst error
static float round_trip(const std::vector<float>& x) {
    const float scale = scale_of(x.data(), static_cast<int>(x.size()));
    std::cout << "  scale = " << std::setprecision(6) << scale << "  (half a step = " << scale / 2.0f << ")\n";
    std::cout << "      value     q   scale * q      error\n";
    float worst = 0.0f;
    for (float v : x) {
        const std::int8_t q = quantize(v, scale);
        const float back = scale * static_cast<float>(q);
        const float err = std::fabs(back - v);
        worst = std::max(worst, err);
        std::cout << "  " << std::setw(9) << std::setprecision(4) << v << std::setw(6) << static_cast<int>(q)
                  << std::setw(12) << back << std::setw(11) << err << '\n';
    }
    std::cout << "  worst error " << worst << ", bytes: " << x.size() * sizeof(float) << " as float, "
              << x.size() * sizeof(std::int8_t) << " as int8\n";
    return worst;
}

int main() {
    std::cout << std::fixed;
    std::vector<float> weights = {0.0123f, -0.4410f, 0.2505f, 0.9800f, -0.7731f, 0.0042f, -0.1199f, 0.5555f};

    std::cout << "well behaved tensor:\n";
    const float scale = scale_of(weights.data(), static_cast<int>(weights.size()));
    const float worst = round_trip(weights);
    if (worst > scale / 2.0f + 1e-6f) {
        std::cout << "the round trip lost more than half a step\n";
        return 1;
    }

    std::cout << "\nthe same tensor with one outlier (20.0): the scale stretches\n";
    weights.push_back(20.0f);
    const float worst_outlier = round_trip(weights);
    std::cout << "\nworst error grew " << std::setprecision(1) << worst_outlier / worst
              << " times: the small values now share a few levels\n";
    std::cout << "production stacks answer with one scale per channel and calibration data\n";
    return 0;
}
