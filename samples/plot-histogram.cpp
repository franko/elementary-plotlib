#include "elem/elem.h"
#include <cmath>
#include <random>

int main() {
    using namespace elem;
    InitializeFonts();
    std::mt19937 engine(73);
    std::normal_distribution<double> noise(0, 1);
    std::vector<double> samples(3000);
    for (auto& v : samples) v = noise(engine);

    Plot p;
    p.SetTitle("Sensor noise");
    p.SetXAxisTitle("Offset (mV)");
    p.SetYAxisTitle("Probability density (1/mV)");
    p.SetGrid();
    if (!p.AddHistogram(samples, HistogramOptions{}.Bins(32).Density().Label("Samples"))) return 1;

    std::vector<double> x, pdf;
    for (int i = -100; i <= 100; ++i) {
        double v = i * 0.04;
        x.push_back(v);
        pdf.push_back(std::exp(-0.5 * v * v) / std::sqrt(math::Tau()));
    }
    if (!p.AddXY(x, pdf, "-", SeriesOptions{}.Width(2).Label("Normal model"))) return 1;
    p.AutoLegend();
    return p.WritePng("plot-histogram.png", 840, 480) && p.WriteSvg("plot-histogram.svg", 840, 480) ? 0 : 1;
}
