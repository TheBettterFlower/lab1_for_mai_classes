#ifndef SHAPES_HPP
#define SHAPES_HPP

#include "raster.hpp"

#include <optional>
#include <vector>

class IShape {
public:
    virtual ~IShape() = default;
    virtual void draw(Canvas& canvas) const = 0;
};

class Rectangle final : public IShape {
public:
    Rectangle(Point center, int width, int height, Color outline,
              int thickness, std::optional<Color> fill = std::nullopt);
    void draw(Canvas& canvas) const override;

private:
    Point center_;
    int width_;
    int height_;
    Color outline_;
    int thickness_;
    std::optional<Color> fill_;
};

class NestedSquares final : public IShape {
public:
    NestedSquares(Point center, int side, int count, int step, Color first, Color last);
    void draw(Canvas& canvas) const override;

private:
    Point center_;
    int side_;
    int count_;
    int step_;
    Color first_;
    Color last_;
};

class LineSegment final : public IShape {
public:
    enum class Algorithm { Wu, Bresenham };

    LineSegment(Point first, Point last, Color color, Algorithm algorithm, int thickness = 1);
    void draw(Canvas& canvas) const override;

private:
    Point first_;
    Point last_;
    Color color_;
    Algorithm algorithm_;
    int thickness_;
};

class Polygon final : public IShape {
public:
    Polygon(std::vector<Point> vertices, Color outline);
    void draw(Canvas& canvas) const override;

private:
    std::vector<Point> vertices_;
    Color outline_;
};

class FloodFill {
public:
    static std::size_t apply(Image& image, Point seed, Color replacement, double tolerance);
};

#endif
