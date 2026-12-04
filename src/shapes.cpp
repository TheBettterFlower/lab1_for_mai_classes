#include "shapes.hpp"

#include <algorithm>
#include <cmath>
#include <stack>
#include <stdexcept>
#include <utility>

Rectangle::Rectangle(Point center, int width, int height, Color outline,
                     int thickness, std::optional<Color> fill)
    : center_(center), width_(width), height_(height), outline_(outline),
      thickness_(thickness), fill_(fill) {
    if (width <= 0 || height <= 0 || thickness <= 0) {
        throw std::invalid_argument("Размеры прямоугольника и толщина контура должны быть положительными.");
    }
}

void Rectangle::draw(Canvas& canvas) const {
    // Полуоткрытые интервалы дают ровно width_ × height_ пикселей.
    const auto left = static_cast<std::int64_t>(center_.x) - width_ / 2;
    const auto top = static_cast<std::int64_t>(center_.y) - height_ / 2;
    const auto right = left + width_;
    const auto bottom = top + height_;

    const auto span = [&](std::int64_t x0, std::int64_t y0, std::int64_t x1,
                          std::int64_t y1, Color color) {
        const auto start_x = std::max<std::int64_t>(0, x0);
        const auto end_x = std::min<std::int64_t>(canvas.image().width(), x1);
        const auto start_y = std::max<std::int64_t>(0, y0);
        const auto end_y = std::min<std::int64_t>(canvas.image().height(), y1);
        if (start_x >= end_x || start_y >= end_y) {
            return;
        }

        canvas.set_pen(color);
        for (auto y = start_y; y < end_y; ++y) {
            for (auto x = start_x; x < end_x; ++x) {
                canvas.plot({static_cast<int>(x), static_cast<int>(y)});
            }
        }
    };

    const auto middle_top = std::min(top + thickness_, bottom);
    const auto middle_bottom = std::max(bottom - thickness_, middle_top);
    const auto inner_left = std::min(left + thickness_, right);
    const auto inner_right = std::max(right - thickness_, inner_left);

    span(left, top, right, middle_top, outline_);
    span(left, middle_bottom, right, bottom, outline_);
    span(left, middle_top, inner_left, middle_bottom, outline_);
    span(inner_right, middle_top, right, middle_bottom, outline_);
    if (fill_) {
        span(inner_left, middle_top, inner_right, middle_bottom, *fill_);
    }
}

NestedSquares::NestedSquares(Point center, int side, int count, int step, Color first, Color last)
    : center_(center), side_(side), count_(count), step_(step), first_(first), last_(last) {
    if (side <= 0 || count <= 0 || step <= 0) {
        throw std::invalid_argument("Сторона, число квадратов и шаг должны быть положительными.");
    }
}

void NestedSquares::draw(Canvas& canvas) const {
    auto side = static_cast<std::int64_t>(side_);
    for (int i = 0; i < count_ && side > 0; ++i, side -= 2LL * step_) {
        const float t = count_ == 1 ? 0.0f : static_cast<float>(i) / (count_ - 1);
        Rectangle(center_, static_cast<int>(side), static_cast<int>(side),
                  first_.lerp(last_, t), 1).draw(canvas);
    }
}

LineSegment::LineSegment(Point first, Point last, Color color, Algorithm algorithm, int thickness)
    : first_(first), last_(last), color_(color), algorithm_(algorithm), thickness_(thickness) {
    if (thickness < 1) {
        throw std::invalid_argument("Толщина линии должна быть положительной.");
    }
}

void LineSegment::draw(Canvas& canvas) const {
    canvas.set_pen(color_);
    if (algorithm_ == Algorithm::Wu) {
        canvas.line_wu(first_, last_);
    } else {
        canvas.line_bresenham(first_, last_, thickness_);
    }
}

Polygon::Polygon(std::vector<Point> vertices, Color outline)
    : vertices_(std::move(vertices)), outline_(outline) {
    if (vertices_.size() < 3) {
        throw std::invalid_argument("Для многоугольника нужны хотя бы три вершины.");
    }
}

void Polygon::draw(Canvas& canvas) const {
    canvas.set_pen(outline_);
    Point last = vertices_.back();
    for (const Point next : vertices_) {
        canvas.line_bresenham(last, next, 1);
        last = next;
    }
}

std::size_t FloodFill::apply(Image& image, Point seed, Color replacement, double tolerance) {
    const double max_tolerance = std::sqrt(3.0);
    if (!std::isfinite(tolerance) || tolerance < 0.0 || tolerance > max_tolerance) {
        throw std::invalid_argument("Допуск цвета должен быть от 0 до √3.");
    }
    const Color reference = image.at(seed);
    const double tolerance_squared = tolerance == max_tolerance ? 3.0 : tolerance * tolerance;
    std::vector<bool> visited(image.size(), false);
    std::stack<Point> pending;

    const auto consider = [&](Point point) {
        if (!image.contains(point)) {
            return;
        }
        const auto index = static_cast<std::size_t>(point.y) * image.width() + point.x;
        if (!visited[index]) {
            visited[index] = true;
            if (reference.rgb_distance_squared(image.data()[index]) <= tolerance_squared) {
                pending.push(point);
            }
        }
    };

    consider(seed);
    std::size_t filled = 0;
    while (!pending.empty()) {
        const Point current = pending.top();
        pending.pop();
        image.at(current) = replacement;
        ++filled;

        consider({current.x - 1, current.y});
        consider({current.x + 1, current.y});
        consider({current.x, current.y - 1});
        consider({current.x, current.y + 1});
    }
    return filled;
}
