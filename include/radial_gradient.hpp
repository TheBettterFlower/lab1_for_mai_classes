#ifndef RADIAL_GRADIENT_HPP
#define RADIAL_GRADIENT_HPP

#include "raster.hpp"

class RadialGradient {
public:
    RadialGradient(Point center, double radius, Color center_color, Color edge_color);
    void apply(Image& image) const;

private:
    Color supersample(Point pixel, Color background) const noexcept;
    static Color gaussian_at(const Image& image, Point point);

    Point center_;
    double radius_;
    Color center_color_;
    Color edge_color_;
};

#endif
