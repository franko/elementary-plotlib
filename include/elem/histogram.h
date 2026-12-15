#pragma once

#include <cstddef>
#include <vector>

namespace elem::statistics {

// Zero bins selects Sturges' rule. Alternatively supply increasing finite edges.
struct HistogramBins {
    std::size_t count = 0;
    const double *edges = nullptr;
    std::size_t edge_count = 0;
};

struct Histogram {
    std::vector<double> edges;
    std::vector<std::size_t> counts;
    std::size_t included = 0;

    // Probability per unit of the horizontal axis, for a valid bin index.
    double Density(std::size_t i) const {
        return (double(counts[i]) / included) / (edges[i + 1] - edges[i]);
    }
};

enum class HistogramStatus { Ok, NoSamples, InvalidBins };
inline constexpr std::size_t MaxHistogramBins = 1000000;

// Counts [left,right), with the last right edge included. Skips nonfinite
// and out-of-range samples. On failure, leaves output unchanged.
HistogramStatus ComputeHistogram(const double *samples, std::size_t size,
                                 Histogram& output, HistogramBins bins = {});

}
