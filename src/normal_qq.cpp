#include "elem/normal_qq.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace elem::statistics {
namespace {

// Invert P(Z > z) for 0 < p <= 1/2. Evaluate the small tail directly so
// rounding in 1-p cannot erase it. Even for a 64-bit sample count the
// smallest plotting probability is 2^-65, well above P(Z > 10).
double upper_quantile(double p) {
    constexpr double inv_sqrt_two = 0.7071067811865475244;
    constexpr double sqrt_two_pi = 2.5066282746310005024;
    auto tail = [](double z) { return 0.5 * std::erfc(z * inv_sqrt_two); };
    double lo = 0, hi = 10;
    for (int k = 0; k < 8; ++k) {
        const double mid = (lo + hi) / 2;
        if (tail(mid) > p) lo = mid;
        else hi = mid;
    }
    // Refine the bracket midpoint with Halley's method. The normal density
    // has derivative -z times itself, so only one exponential is needed.
    double z = (lo + hi) / 2;
    for (int k = 0; k < 3; ++k) {
        double error = z < 1 ? (0.5 - p) - 0.5 * std::erf(z * inv_sqrt_two) : tail(z) - p;
        double step = error * sqrt_two_pi * std::exp(z * z / 2);
        z += step / (1 - z * step / 2);
    }
    return z;
}

// Linear sample quantile (type 7), using zero-based rank (n-1)*p.
double quartile(const std::vector<double>& values, double p) {
    const double rank = (values.size() - 1) * p;
    const auto i = static_cast<std::size_t>(rank);
    const double t = rank - i;
    return values[i] * (1 - t) + values[i + 1] * t;
}

}

bool ComputeNormalQQ(const double *samples, std::size_t size, NormalQQ& output) {
    if (!samples || size < 2) return false;
    NormalQQ qq;
    for (std::size_t i = 0; i < size; ++i)
        if (std::isfinite(samples[i])) qq.observed.push_back(samples[i]);
    const auto n = qq.observed.size();
    if (n < 2) return false;
    std::sort(qq.observed.begin(), qq.observed.end());
    qq.theoretical.resize(n); // odd-length samples have an exact zero at the median
    for (std::size_t i = 0; i < n / 2; ++i) {
        const double z = upper_quantile((i + 0.5) / n);
        qq.theoretical[i] = -z;
        qq.theoretical[n - 1 - i] = z;
    }
    const double q1 = quartile(qq.observed, 0.25), q3 = quartile(qq.observed, 0.75);
    qq.intercept = q1 / 2 + q3 / 2;
    qq.slope = (q3 / 2 - q1 / 2) / upper_quantile(0.25);
    output = std::move(qq);
    return true;
}

}
