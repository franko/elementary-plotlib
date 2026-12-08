#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <cstdio>
#include <vector>

#include "elem/elem.h"

namespace {

// Parameters from the GSL Shell wave-particle demo, in units where hbar = m = 1.
constexpr double wall = 24.0;
constexpr double step_height = 32.0;
constexpr double energy_cutoff = 80.0;
constexpr double duration = 22.0;
constexpr int plot_intervals = 1024; // 512
constexpr int quadrature_stride = 4;
constexpr int quadrature_intervals = plot_intervals * quadrature_stride;
constexpr double dx = 2.0 * wall / quadrature_intervals;

using Complex = std::complex<double>;

// A wall basis is sin(k*d)/k for positive kinetic energy, d at zero,
// and sinh(k*d)/k below threshold. Scale the last case by exp(-k*wall)
// throughout to keep the matching and normalization well conditioned.
class WallBasis {
public:
    explicit WallBasis(double kinetic_energy)
        : kinetic_energy_(kinetic_energy), k_(std::sqrt(2.0 * std::abs(kinetic_energy))) {}

    double value(double distance_from_wall) const {
        if (k_ == 0.0) {
            return distance_from_wall;
        }
        if (kinetic_energy_ > 0.0) {
            return std::sin(k_ * distance_from_wall) / k_;
        }
        return std::exp(-k_ * (wall - distance_from_wall)) *
               (-std::expm1(-2.0 * k_ * distance_from_wall)) / (2.0 * k_);
    }

    double slope_at_step() const {
        return kinetic_energy_ >= 0.0 ? std::cos(k_ * wall)
                                     : 0.5 * (1.0 + std::exp(-2.0 * k_ * wall));
    }

private:
    double kinetic_energy_;
    double k_;
};

double matching_determinant(double energy) {
    const WallBasis left(energy), right(energy - step_height);
    // The right basis is measured from +wall, so its x derivative is negative.
    return left.slope_at_step() * right.value(wall) + left.value(wall) * right.slope_at_step();
}

double bisect_energy(double lower, double upper) {
    const bool lower_sign = std::signbit(matching_determinant(lower));
    while (upper - lower > 1e-12) {
        const double middle = (lower + upper) / 2.0;
        const double determinant = matching_determinant(middle);
        if (determinant == 0.0) {
            return middle;
        }
        if (std::signbit(determinant) == lower_sign) {
            lower = middle;
        } else {
            upper = middle;
        }
    }
    return (lower + upper) / 2.0;
}

std::vector<double> find_energies() {
    // Bracket sign changes on a fine grid for this fixed box and energy range.
    constexpr int brackets = 80000;
    std::vector<double> energies;
    double lower = 0.0;
    double previous = matching_determinant(lower);
    for (int i = 1; i <= brackets; ++i) {
        const double upper = energy_cutoff * i / brackets;
        const double current = matching_determinant(upper);
        if (current == 0.0) {
            energies.push_back(upper);
        } else if (previous != 0.0 && std::signbit(previous) != std::signbit(current)) {
            energies.push_back(bisect_energy(lower, upper));
        }
        lower = upper;
        previous = current;
    }
    return energies;
}

Complex gaussian(double x) {
    constexpr double center = -14.0;
    constexpr double momentum = 8.0;
    constexpr double sigma = 1.5;
    const double offset = (x - center) / sigma;
    return std::polar(std::exp(-offset * offset / 4.0), momentum * x);
}

double simpson_weight(int i) {
    if (i == 0 || i == quadrature_intervals) {
        return dx / 3.0;
    }
    return (i % 2 == 0 ? 2.0 : 4.0) * dx / 3.0;
}

struct Mode {
    double energy;
    Complex coefficient;
    std::array<double, plot_intervals + 1> samples;
};

Mode project_mode(double energy, const std::array<Complex, quadrature_intervals + 1>& initial) {
    const WallBasis left(energy), right(energy - step_height);
    const double left_value = left.value(wall), left_slope = left.slope_at_step();
    const double right_value = right.value(wall), right_slope = -right.slope_at_step();
    // Match the lengths and orientation of the (value, slope) pairs. Matching
    // both components avoids dividing by a value that vanishes at the step.
    const double left_scale = 1.0 / std::hypot(left_value, left_slope);
    const double right_sign = std::copysign(1.0, left_value * right_value + left_slope * right_slope);
    const double right_scale = right_sign / std::hypot(right_value, right_slope);

    Mode mode{energy, {}, {}};
    double norm_squared = 0.0;
    Complex projection{};
    for (int i = 0; i <= quadrature_intervals; ++i) {
        const double x = -wall + i * dx;
        const double value = x < 0 ? left_scale * left.value(x + wall)
                                   : right_scale * right.value(wall - x);
        const double weight = simpson_weight(i);
        norm_squared += weight * value * value;
        projection += weight * value * initial[i];
        if (i % quadrature_stride == 0) {
            mode.samples[i / quadrature_stride] = value;
        }
    }
    const double norm = std::sqrt(norm_squared);
    mode.coefficient = projection / norm;
    for (auto& value : mode.samples) {
        value /= norm;
    }
    return mode;
}

using Wave = std::array<Complex, plot_intervals + 1>;

Wave wave_at(const std::vector<Mode>& modes, double time) {
    Wave wave{};
    for (const auto& mode : modes) {
        const Complex weight = mode.coefficient * std::polar(1.0, -mode.energy * time);
        for (std::size_t i = 0; i < wave.size(); ++i) {
            wave[i] += weight * mode.samples[i];
        }
    }
    return wave;
}

elem::Path density_path(const Wave& wave) {
    elem::Path path;
    path.MoveTo(-wall, std::norm(wave.front()));
    for (int i = 1; i <= plot_intervals; ++i) {
        const double x = -wall + i * quadrature_stride * dx;
        path.LineTo(x, std::norm(wave[i]));
    }
    return path;
}

} // namespace

ELEM_USER_MAIN() {
    using namespace elem;
    std::array<Complex, quadrature_intervals + 1> initial{};
    double norm_squared = 0.0;
    for (int i = 0; i <= quadrature_intervals; ++i) {
        initial[i] = gaussian(-wall + i * dx);
        norm_squared += simpson_weight(i) * std::norm(initial[i]);
    }
    const double norm = std::sqrt(norm_squared);
    for (auto& value : initial) {
        value /= norm;
    }

    const auto energies = find_energies();
    std::vector<Mode> modes;
    modes.reserve(energies.size());
    for (const double energy : energies) {
        modes.push_back(project_mode(energy, initial));
    }

    Wave initial_samples{};
    for (int i = 0; i <= plot_intervals; ++i) {
        initial_samples[i] = initial[i * quadrature_stride];
    }

    Plot plot(Plot::Options{Plot::ShowUnits | Plot::ClipRegion});
    plot.SetTitle("Quantum wave packet at a potential step");
    plot.SetXAxisTitle("Position x");
    plot.SetYAxisTitle("Probability density");
    constexpr float density_limit = 0.85f;
    plot.SetLimits(-wall, 0, wall, density_limit);

    const auto initial_color = color::RGB(139, 154, 174);
    const auto packet_color = color::RGB(8, 131, 109);
    const auto step_color = color::RGB(194, 107, 45);
    DashPath step{5, 4};
    step.MoveTo(0, 0);
    step.LineTo(0, density_limit);
    plot.AddStroke(std::move(step), step_color, 1.5);
    plot.AddStroke(density_path(initial_samples), initial_color, 2);
    Text step_label("Potential step: V = 32 on the right", 13);
    step_label.SetPosition(0.8, 0.80);
    plot.Add(std::move(step_label), color::None, 0, step_color, property::Fill);
    Text initial_label("Initial packet", 13);
    initial_label.SetPosition(-19, 0.285);
    plot.Add(std::move(initial_label), color::None, 0, initial_color, property::Fill);
    plot.PushLayer();

    Window window;
    const int slot = window.Attach(plot, "");
    if (slot < 0) {
        return 1;
    }
    window.Start(940, 560, WindowResize);

    // Show the spectrum separately so the density plot can keep its own scale.
    Plot spacing;
    spacing.SetTitle("How the potential step changes energy level spacing");
    spacing.SetXAxisTitle("Energy E (upper level)");
    spacing.SetYAxisTitle("Adjacent level spacing");
    Plot weights;
    weights.SetTitle("Which energy modes make up the initial packet?");
    weights.SetXAxisTitle("Energy E");
    weights.SetYAxisTitle("Mode probability");

    Markers gaps(4, MarkerSymbol(0));
    Path populations;
    double largest_gap = 0.0;
    double largest_weight = 0.0;
    for (std::size_t i = 0; i < modes.size(); ++i) {
        const double energy = modes[i].energy;
        const double weight = std::norm(modes[i].coefficient);
        populations.MoveTo(energy, 0);
        populations.LineTo(energy, weight);
        largest_weight = std::max(largest_weight, weight);
        if (i > 0) {
            const double gap = energy - modes[i - 1].energy;
            gaps.MoveTo(energy, gap);
            largest_gap = std::max(largest_gap, gap);
        }
    }
    const double gap_limit = 1.10 * largest_gap;
    const double weight_limit = 1.10 * largest_weight;
    spacing.SetLimits(0, 0, energy_cutoff, gap_limit);
    weights.SetLimits(0, 0, energy_cutoff, weight_limit);
    const auto add_threshold = [&](Plot& diagnostic, double limit) {
        DashPath threshold{5, 4};
        threshold.MoveTo(step_height, 0);
        threshold.LineTo(step_height, limit);
        diagnostic.AddStroke(std::move(threshold), step_color, 1.5);
        Text label("Step energy (32)", 11);
        label.SetPosition(step_height + 2, 0.92 * limit);
        diagnostic.Add(std::move(label), color::None, 0, step_color, property::Fill);
    };
    add_threshold(spacing, gap_limit);
    add_threshold(weights, weight_limit);
    spacing.Add(std::move(gaps), color::None, 0, color::RGB(55, 102, 168), property::Fill);
    weights.AddStroke(std::move(populations), packet_color, 2);

    Window diagnostics("v..");
    diagnostics.Attach(spacing, "1");
    diagnostics.Attach(weights, "2");
    diagnostics.Start(820, 660, WindowResize | WindowNavigation);

    bool finished = false;
    RunAnimation(window, slot, {60.0}, [&](const AnimationFrame& frame, Group& drawing) {
        if (finished) {
            return FrameAction::Stop;
        }
        const double time = std::min(frame.time.count(), duration);
        finished = time == duration;
        drawing.AddStroke(density_path(wave_at(modes, time)), packet_color, 2.5);

        char label[96];
        std::snprintf(label, sizeof(label), "t = %.2f / %.0f   |   %zu energy modes", time, duration, modes.size());
        Text status(label, 13);
        status.SetPosition(-22, 0.80);
        drawing.Add(std::move(status), color::None, 0, packet_color, property::Fill);
        return FrameAction::Present;
    });
    window.Wait();
    diagnostics.Wait();
    return 0;
}

ELEM_GUI_LOOP()
