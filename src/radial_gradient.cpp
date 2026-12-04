#include "radial_gradient.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace {

constexpr double blur_band = 2.0;
constexpr int sample_grid = 4;
constexpr float sample_weight = 1.0f / (sample_grid * sample_grid);

} // namespace

RadialGradient::RadialGradient(Point center, double radius, Color center_color, Color edge_color)
    : center_(center), radius_(radius), center_color_(center_color), edge_color_(edge_color) {
    if (!std::isfinite(radius) || radius <= 0.0) {
        throw std::invalid_argument("Радиус круга должен быть конечным и положительным.");
    }
}

Color RadialGradient::supersample(Point pixel, Color background) const noexcept {
    Color result(0, 0, 0, 0);
    for (int j = 0; j < sample_grid; ++j) {
        const double y = static_cast<double>(pixel.y) - center_.y + (j + 0.5) / sample_grid - 0.5;
        for (int i = 0; i < sample_grid; ++i) {
            const double x = static_cast<double>(pixel.x) - center_.x + (i + 0.5) / sample_grid - 0.5;
            const double distance = std::hypot(x, y);
            Color sample = background;
            if (distance <= radius_) {
                const double r = std::clamp(distance / radius_, 0.0, 1.0);
                const auto t = static_cast<float>(r * r * (3.0 - 2.0 * r));
                sample = background.blend(center_color_.lerp(edge_color_, t));
            }
            result = result + sample * sample_weight;
        }
    }
    return result;
}

Color RadialGradient::gaussian_at(const Image& image, Point point) {
    constexpr int kernel[3][3] = {{1, 2, 1}, {2, 4, 2}, {1, 2, 1}};
    Color result(0, 0, 0, 0);
    for (int j = -1; j <= 1; ++j) {
        for (int i = -1; i <= 1; ++i) {
            const Point sample{std::clamp(point.x + i, 0, image.width() - 1),
                               std::clamp(point.y + j, 0, image.height() - 1)};
            result = result + image.at(sample) * (kernel[j + 1][i + 1] / 16.0f);
        }
    }
    return result;
}

void RadialGradient::apply(Image& image) const {
    const double reach = radius_ + blur_band;
    const double left = std::max(0.0, std::ceil(center_.x - reach));
    const double right = std::min(image.width() - 1.0, std::floor(center_.x + reach));
    const double top = std::max(0.0, std::ceil(center_.y - reach));
    const double bottom = std::min(image.height() - 1.0, std::floor(center_.y + reach));
    if (left > right || top > bottom) {
        return;
    }

    Image raster(image);
    for (int y = static_cast<int>(top); y <= static_cast<int>(bottom); ++y) {
        for (int x = static_cast<int>(left); x <= static_cast<int>(right); ++x) {
            raster.at({x, y}) = supersample({x, y}, image.at({x, y}));
        }
    }

    // Читаем соседей из неизменяемого растра, чтобы порядок обхода не влиял на свёртку.
    Image filtered(raster);
    for (int y = static_cast<int>(top); y <= static_cast<int>(bottom); ++y) {
        for (int x = static_cast<int>(left); x <= static_cast<int>(right); ++x) {
            const double distance = std::hypot(static_cast<double>(x) - center_.x,
                                               static_cast<double>(y) - center_.y);
            if (std::abs(distance - radius_) <= blur_band) {
                filtered.at({x, y}) = gaussian_at(raster, {x, y});
            }
        }
    }
    image.swap(filtered);
}
