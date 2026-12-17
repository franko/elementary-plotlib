#pragma once

#include <cstddef>
#include <vector>

namespace elem::statistics {

struct NormalQQ {
    std::vector<double> theoretical;
    std::vector<double> observed;
    // Reference through the first and third quartiles: y = intercept + slope * x.
    double intercept = 0;
    double slope = 0;
};

// Pair sorted finite observations with standard normal quantiles at (i+0.5)/n.
// Fewer than two finite observations returns false without changing output.
bool ComputeNormalQQ(const double *samples, std::size_t size, NormalQQ& output);

}
