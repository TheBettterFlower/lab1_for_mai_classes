#include "raster.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <utility>

namespace {

std::size_t checked_area(int width, int height) {
    if (width <= 0 || height <= 0 ||
        width > Image::max_dimension || height > Image::max_dimension) {
        throw std::invalid_argument("Размеры холста должны быть в диапазоне 1–4096.");
    }

    const auto area = static_cast<std::size_t>(width) * static_cast<std::size_t>(height);
    if (area > Image::max_pixels) {
        throw std::invalid_argument("Площадь холста превышает 4 194 304 пикселя.");
    }
    return area;
}

// После перестановки осей линия всегда идёт слева направо по главной оси.
struct LineAxes {
    LineAxes(Point start, Point end)
        : first(start), last(end),
          steep(std::abs(static_cast<double>(end.y) - start.y) >
                std::abs(static_cast<double>(end.x) - start.x)) {
        if (steep) {
            std::swap(first.x, first.y);
            std::swap(last.x, last.y);
        }
        if (first.x > last.x) {
            std::swap(first, last);
        }
    }

    Point to_image(int major, int minor) const noexcept {
        return steep ? Point{minor, major} : Point{major, minor};
    }

    Point first;
    Point last;
    bool steep;
};

} // namespace

Color::Color(float red, float green, float blue, float alpha) noexcept
    : red_(normalized(red)), green_(normalized(green)),
      blue_(normalized(blue)), alpha_(normalized(alpha)) {}

float Color::normalized(float value) noexcept {
    return std::isnan(value) ? 0.0f : std::clamp(value, 0.0f, 1.0f);
}

Color Color::from_bytes(std::uint8_t red, std::uint8_t green,
                        std::uint8_t blue, std::uint8_t alpha) noexcept {
    return {red / 255.0f, green / 255.0f, blue / 255.0f, alpha / 255.0f};
}

int Color::to_byte(float channel) noexcept {
    return static_cast<int>(std::lround(normalized(channel) * 255.0));
}

int Color::to_grayscale() const noexcept {
    return to_byte(0.299f * red_ + 0.587f * green_ + 0.114f * blue_);
}

Color Color::lerp(const Color& target, float t) const noexcept {
    t = normalized(t);
    return *this * (1.0f - t) + target * t;
}

Color Color::blend(const Color& source, float coverage) const noexcept {
    const float source_weight = source.alpha_ * normalized(coverage);
    if (source_weight == 0.0f) {
        return *this;
    }
    const float destination_weight = alpha_ * (1.0f - source_weight);
    const float alpha = source_weight + destination_weight;
    return {
        (source.red_ * source_weight + red_ * destination_weight) / alpha,
        (source.green_ * source_weight + green_ * destination_weight) / alpha,
        (source.blue_ * source_weight + blue_ * destination_weight) / alpha,
        alpha
    };
}

Color Color::operator+(const Color& other) const noexcept {
    return {red_ + other.red_, green_ + other.green_, blue_ + other.blue_,
            alpha_ + other.alpha_};
}

Color Color::operator*(float weight) const noexcept {
    return {red_ * weight, green_ * weight, blue_ * weight, alpha_ * weight};
}

double Color::rgb_distance_squared(const Color& other) const noexcept {
    const double red = static_cast<double>(red_) - other.red_;
    const double green = static_cast<double>(green_) - other.green_;
    const double blue = static_cast<double>(blue_) - other.blue_;
    return red * red + green * green + blue * blue;
}

Image::Image(int width, int height, Color background)
    : width_(width), height_(height), pixels_(checked_area(width, height), background) {}

Image& Image::operator=(Image other) noexcept {
    swap(other);
    return *this;
}

void Image::swap(Image& other) noexcept {
    std::swap(width_, other.width_);
    std::swap(height_, other.height_);
    pixels_.swap(other.pixels_);
}

bool Image::contains(Point point) const noexcept {
    return point.x >= 0 && point.x < width_ && point.y >= 0 && point.y < height_;
}

std::size_t Image::index(Point point) const {
    if (!contains(point)) {
        throw std::out_of_range("Координаты пикселя выходят за границы холста.");
    }
    return static_cast<std::size_t>(point.y) * width_ + point.x;
}

Color& Image::at(Point point) {
    return pixels_[index(point)];
}

const Color& Image::at(Point point) const {
    return pixels_[index(point)];
}

void Image::clear(Color color) noexcept {
    std::fill(pixels_.begin(), pixels_.end(), color);
}

void Image::resize(int width, int height, Color background) {
    Image replacement(width, height, background);
    swap(replacement);
}

void Canvas::plot(Point point, float coverage) noexcept {
    if (image_.contains(point) && coverage > 0.0f) {
        Color& pixel = image_.data()[static_cast<std::size_t>(point.y) * image_.width() + point.x];
        pixel = pixel.blend(pen_, coverage);
    }
}

void Canvas::line_wu(Point first, Point last) {
    const LineAxes axes(first, last);
    const int major_limit = axes.steep ? image_.height() : image_.width();
    const int minor_limit = axes.steep ? image_.width() : image_.height();
    const int start = std::max(0, axes.first.x);
    const int end = std::min(major_limit - 1, axes.last.x);
    if (start > end) {
        return;
    }
    if (axes.first.x == axes.last.x) {
        plot(first);
        return;
    }

    const auto dx = static_cast<double>(axes.last.x) - axes.first.x;
    const auto dy = static_cast<double>(axes.last.y) - axes.first.y;
    const double gradient = dy / dx;
    for (int major = start; major <= end; ++major) {
        const double minor = axes.first.y + gradient * (static_cast<double>(major) - axes.first.x);
        const double lower = std::floor(minor);
        const auto fraction = static_cast<float>(minor - lower);
        // Для целочисленных концов классический xgap равен 1/2.
        const float gap = major == axes.first.x || major == axes.last.x ? 0.5f : 1.0f;
        if (lower >= 0 && lower < minor_limit) {
            plot(axes.to_image(major, static_cast<int>(lower)), (1.0f - fraction) * gap);
        }
        const double upper = lower + 1.0;
        if (upper >= 0 && upper < minor_limit) {
            plot(axes.to_image(major, static_cast<int>(upper)), fraction * gap);
        }
    }
}

void Canvas::line_bresenham(Point first, Point last, int thickness) {
    if (thickness < 1) {
        throw std::invalid_argument("Толщина линии должна быть положительной.");
    }

    const LineAxes axes(first, last);
    const int major_limit = axes.steep ? image_.height() : image_.width();
    const int minor_limit = axes.steep ? image_.width() : image_.height();
    const auto dx = static_cast<std::int64_t>(axes.last.x) - axes.first.x;
    const auto dy = static_cast<std::int64_t>(axes.last.y) - axes.first.y;
    if (dx == 0) {
        // У отрезка нулевой длины направление отсутствует. Рисуем квадрат толщины T.
        const auto left = static_cast<std::int64_t>(first.x) - thickness / 2;
        const auto top = static_cast<std::int64_t>(first.y) - thickness / 2;
        for (auto y = std::max<std::int64_t>(0, top);
             y < std::min<std::int64_t>(image_.height(), top + thickness); ++y) {
            for (auto x = std::max<std::int64_t>(0, left);
                 x < std::min<std::int64_t>(image_.width(), left + thickness); ++x) {
                plot({static_cast<int>(x), static_cast<int>(y)});
            }
        }
        return;
    }

    if (thickness == 1) {
        const int start = std::max(0, axes.first.x);
        const int end = std::min(major_limit - 1, axes.last.x);
        if (start > end) {
            return;
        }

        const std::int64_t slope = std::abs(dy);
        const std::int64_t step = dy < 0 ? -1 : 1;
        // Вычисляем состояние Брезенхема сразу в первой видимой колонке.
        const auto offset = static_cast<std::uint64_t>(static_cast<std::int64_t>(start) - axes.first.x);
        const auto accumulated = offset * static_cast<std::uint64_t>(slope) + dx / 2;
        auto minor = axes.first.y + step * static_cast<std::int64_t>(accumulated / dx);
        auto error = static_cast<std::int64_t>(accumulated % dx);
        for (int major = start; major <= end; ++major) {
            if (minor >= 0 && minor < minor_limit) {
                plot(axes.to_image(major, static_cast<int>(minor)));
            }
            error += slope;
            if (error >= dx) {
                minor += step;
                error -= dx;
            }
        }
        return;
    }

    const double length = std::hypot(static_cast<double>(dx), static_cast<double>(dy));
    const double tangent_major = dx / length;
    const double tangent_minor = dy / length;
    const double length_squared = static_cast<double>(dx) * dx + static_cast<double>(dy) * dy;
    const double half = thickness / 2.0;
    const double extension = half * std::abs(tangent_minor);
    const double first_column = std::max(0.0, std::ceil(axes.first.x - extension));
    const double last_column = std::min(major_limit - 1.0, std::floor(axes.last.x + extension));
    if (first_column > last_column) {
        return;
    }

    // Вместо одного пикселя Брезенхема заполняем поперечный профиль полосы.
    // Нормаль к отрезку равна (-tangent_minor, tangent_major).
    const double half_span = half / tangent_major;
    const int start = static_cast<int>(first_column);
    const int end = static_cast<int>(last_column);
    for (int major = start; major <= end; ++major) {
        const double relative_major = static_cast<double>(major) - axes.first.x;
        const double center = axes.first.y + relative_major * tangent_minor / tangent_major;
        const double first_pixel = std::max(0.0, std::ceil(center - half_span));
        const double last_pixel = std::min(minor_limit - 1.0, std::ceil(center + half_span) - 1.0);
        if (first_pixel > last_pixel) {
            continue;
        }
        for (int minor = static_cast<int>(first_pixel); minor <= static_cast<int>(last_pixel); ++minor) {
            const double along = relative_major * dx +
                                 (static_cast<double>(minor) - axes.first.y) * dy;
            if (along >= 0.0 && along <= length_squared) {
                plot(axes.to_image(major, minor));
            }
        }
    }
}
