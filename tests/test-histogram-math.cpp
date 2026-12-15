#include "elem/histogram.h"
#include <cmath>
#include <stdexcept>

#define CHECK(expr) do { if (!(expr)) throw std::runtime_error(#expr); } while (false)

int main() {
    using namespace elem::statistics;
    using Status = HistogramStatus;
    Histogram h;
    const double samples[] = {NAN, -INFINITY, -1, 0, 0.5, 1, 3, 4, INFINITY};
    const double edges[] = {0, 1, 3};
    CHECK(ComputeHistogram(samples, 9, h, {0, edges, 3}) == Status::Ok);
    CHECK(h.included == 4 && h.counts == std::vector<size_t>({2, 2}));
    CHECK(h.Density(0) == 0.5 && h.Density(1) == 0.25);
    CHECK(ComputeHistogram(samples, 9, h, {2, edges, 3}) == Status::InvalidBins);
    CHECK(ComputeHistogram(samples, 2, h) == Status::NoSamples);
    CHECK(ComputeHistogram(samples + 2, 1, h, {0, edges, 3}) == Status::NoSamples);
    const double repeated[] = {7, 7, 7};
    CHECK(ComputeHistogram(samples, 9, h, {0, repeated, 3}) == Status::InvalidBins);
    CHECK(ComputeHistogram(samples, 9, h, {MaxHistogramBins + 1}) == Status::InvalidBins);
    CHECK(h.included == 4 && h.edges.back() == 3);
    CHECK(ComputeHistogram(repeated, 3, h) == Status::Ok);
    CHECK(h.counts.size() == 1 && h.counts[0] == 3 && h.edges.front() == 6.5 && h.edges.back() == 7.5);
    CHECK(ComputeHistogram(samples, 9, h) == Status::Ok);
    CHECK(h.counts.size() == 4 && h.included == 6);
    CHECK(ComputeHistogram(samples, 9, h, {5}) == Status::Ok);
    CHECK(h.counts == std::vector<size_t>({1, 2, 1, 0, 2}));
}
