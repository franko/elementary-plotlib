#include "elem/elem.h"
#include <random>

int main() {
    using namespace elem;
    InitializeFonts();
    std::mt19937 engine(73);
    std::normal_distribution<double> noise(0, 1);
    std::vector<double> samples(150);
    for (auto& v : samples) v = noise(engine);
    // A few positive spikes should stand out in the upper tail.
    samples.insert(samples.end(), {3.6, 4.1, 5.2});

    Plot p;
    p.SetTitle("Sensor noise: normal Q-Q plot");
    p.SetXAxisTitle("Standard normal quantile");
    p.SetYAxisTitle("Measured offset (mV)");
    p.SetGrid();
    if (!p.AddNormalQQ(samples, NormalQQOptions{}.Label("Sensor A"))) return 1;
    p.AutoLegend(LegendLocation::InsideTopLeft);
    return p.WritePng("plot-normal-qq.png", 840, 480) && p.WriteSvg("plot-normal-qq.svg", 840, 480) ? 0 : 1;
}
