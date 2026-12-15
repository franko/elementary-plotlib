#include "elem/histogram.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

namespace elem::statistics {

HistogramStatus ComputeHistogram(const double *samples, std::size_t size,
                                 Histogram& output, HistogramBins bins) {
    using Status = HistogramStatus;
    if (!samples || !size) return Status::NoSamples;
    if (bins.count > MaxHistogramBins || bins.edge_count > MaxHistogramBins + 1 ||
        (bins.edges ? (bins.count || bins.edge_count < 2) : bins.edge_count != 0))
        return Status::InvalidBins;

    Histogram h;
    if (bins.edges) {
        h.edges.assign(bins.edges, bins.edges + bins.edge_count);
    } else {
        double low = std::numeric_limits<double>::infinity(), high = -low;
        std::size_t finite = 0;
        for (std::size_t i = 0; i < size; ++i) {
            if (!std::isfinite(samples[i])) continue;
            low = std::min(low, samples[i]);
            high = std::max(high, samples[i]);
            ++finite;
        }
        if (!finite) return Status::NoSamples;
        auto n = bins.count;
        if (low == high) {
            low -= 0.5;
            high += 0.5;
            if (!n) n = 1;
        }
        if (!n) {
            // 1 + ceil(log2(finite)), without rounding near powers of two.
            n = 1;
            for (auto v = finite - 1; v; v >>= 1) ++n;
        }
        h.edges.resize(n + 1);
        h.edges.front() = low;
        h.edges.back() = high;
        for (std::size_t i = 1; i < n; ++i) {
            const double t = double(i) / n;
            // Avoid overflowing the difference for opposite extreme values.
            h.edges[i] = low < 0 && high > 0 ? low * (1 - t) + high * t : low + (high - low) * t;
        }
    }
    for (std::size_t i = 0; i < h.edges.size(); ++i) {
        if (!std::isfinite(h.edges[i]) || (i && h.edges[i] <= h.edges[i - 1]))
            return Status::InvalidBins;
    }
    h.counts.resize(h.edges.size() - 1);
    for (std::size_t i = 0; i < size; ++i) {
        const double x = samples[i];
        if (!(x >= h.edges.front() && x <= h.edges.back())) continue;
        const auto first = h.edges.begin() + 1;
        const auto bin = std::upper_bound(first, h.edges.end() - 1, x) - first;
        ++h.counts[bin];
        ++h.included;
    }
    if (!h.included) return Status::NoSamples;
    output = std::move(h);
    return Status::Ok;
}

}
