#include "elem/normal_qq.h"
#include <cmath>
#include <stdexcept>

#define CHECK(expr) do { if (!(expr)) throw std::runtime_error(#expr); } while (false)

int main() {
    using namespace elem::statistics;
    NormalQQ q;
    const double data[] = {5, NAN, 3, -INFINITY, 4, 1, 2, INFINITY};
    CHECK(ComputeNormalQQ(data, 8, q));
    CHECK(q.observed == std::vector<double>({1, 2, 3, 4, 5}));
    CHECK(q.theoretical.size() == 5 && q.theoretical[2] == 0);
    CHECK(std::abs(q.theoretical[0] + 1.2815515655446004) < 1e-14);
    CHECK(std::abs(q.theoretical[3] - 0.5244005127080409) < 1e-14);
    CHECK(q.intercept == 3 && std::abs(q.slope - 1.482602218505602) < 1e-14);
    CHECK(!ComputeNormalQQ(data, 2, q));
    CHECK(!ComputeNormalQQ(nullptr, 10, q));
    CHECK(q.observed.size() == 5);
    const double pair[] = {0, 4};
    CHECK(ComputeNormalQQ(pair, 2, q));
    CHECK(std::abs(q.intercept + q.slope * q.theoretical[0] - 1) < 1e-14);
    CHECK(std::abs(q.intercept + q.slope * q.theoretical[1] - 3) < 1e-14);

    std::vector<double> tied(100000, 2.5);
    CHECK(ComputeNormalQQ(tied.data(), tied.size(), q));
    CHECK(q.slope == 0 && q.intercept == 2.5);
    for (size_t i = 0; i < tied.size() / 2; ++i) {
        const double z = q.theoretical[i];
        CHECK(z == -q.theoretical[tied.size() - 1 - i]);
        CHECK(z < q.theoretical[i + 1]);
        const double p = (i + 0.5) / tied.size();
        CHECK(std::abs(0.5 * std::erfc(-z / std::sqrt(2.0)) / p - 1) < 1e-13);
    }
}
