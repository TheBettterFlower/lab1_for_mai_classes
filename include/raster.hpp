#ifndef RASTER_HPP
#define RASTER_HPP

#include <cstddef>
#include <cstdint>
#include <vector>

struct Point {
    int x;
    int y;
};

struct Color {
    Color() = default;
    Color(float red, float green, float blue, float alpha = 1.0f) noexcept;

    static Color from_bytes(std::uint8_t red, std::uint8_t green,
                            std::uint8_t blue, std::uint8_t alpha = 255) noexcept;
    static int to_byte(float channel) noexcept;

    float red() const noexcept { return red_; }
    float green() const noexcept { return green_; }
    float blue() const noexcept { return blue_; }
    int to_grayscale() const noexcept;

    Color lerp(const Color& target, float t) const noexcept;
    Color blend(const Color& source, float coverage = 1.0f) const noexcept;
    Color operator+(const Color& other) const noexcept;
    Color operator*(float weight) const noexcept;
    double rgb_distance_squared(const Color& other) const noexcept;

private:
    static float normalized(float value) noexcept;

    float red_ = 0.0f;
    float green_ = 0.0f;
    float blue_ = 0.0f;
    float alpha_ = 1.0f;
};

class Image {
public:
    static constexpr int max_dimension = 4096;
    static constexpr std::size_t max_pixels = 4'194'304;

    Image(int width, int height, Color background = {});
    Image(const Image&) = default;
    Image& operator=(Image other) noexcept;
    void swap(Image& other) noexcept;

    int width() const noexcept { return width_; }
    int height() const noexcept { return height_; }
    std::size_t size() const noexcept { return pixels_.size(); }

    bool contains(Point point) const noexcept;
    Color& at(Point point);
    const Color& at(Point point) const;
    Color* data() noexcept { return pixels_.data(); }
    const Color* data() const noexcept { return pixels_.data(); }

    void clear(Color color) noexcept;
    void resize(int width, int height, Color background = {});

private:
    std::size_t index(Point point) const;
    int width_;
    int height_;
    std::vector<Color> pixels_;
};

class Canvas {
public:
    Canvas(int width, int height, Color background = {})
        : image_(width, height, background) {}

    Image& image() noexcept { return image_; }
    const Image& image() const noexcept { return image_; }

    void set_pen(Color color) noexcept { pen_ = color; }
    void plot(Point point, float coverage = 1.0f) noexcept;
    void line_wu(Point first, Point last);
    void line_bresenham(Point first, Point last, int thickness);

private:
    Image image_;
    Color pen_;
};

#endif
