#include "png.hpp"
#include "pnm.hpp"
#include "radial_gradient.hpp"
#include "shapes.hpp"

#include <cmath>
#include <fstream>
#include <iostream>
#include <memory>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace {

class EndOfInput {};

std::string read_line(const char* prompt) {
    std::cout << prompt;
    std::string line;
    if (!std::getline(std::cin, line)) {
        if (std::cin.eof()) {
            throw EndOfInput{};
        }
        throw std::runtime_error("Не удалось прочитать консольный ввод.");
    }
    return line;
}

template <typename... Values>
void read_values(const char* prompt, Values&... values) {
    std::istringstream input(read_line(prompt));
    if (!(input >> ... >> values) || !(input >> std::ws).eof()) {
        throw std::invalid_argument("Введите указанное число значений в правильном формате.");
    }
}

int read_int(const char* prompt, int minimum, int maximum) {
    int value;
    read_values(prompt, value);
    if (value < minimum || value > maximum) {
        throw std::invalid_argument("Ожидается целое число от " + std::to_string(minimum) +
                                    " до " + std::to_string(maximum) + ".");
    }
    return value;
}

double read_real(const char* prompt, double minimum, double maximum) {
    double value;
    read_values(prompt, value);
    if (!std::isfinite(value) || value < minimum || value > maximum) {
        throw std::invalid_argument("Число выходит за допустимый диапазон.");
    }
    return value;
}

Point read_point(const char* prompt) {
    Point result{};
    read_values(prompt, result.x, result.y);
    return result;
}

Color read_color(const char* prompt) {
    int r, g, b;
    read_values(prompt, r, g, b);
    if (r < 0 || r > 255 || g < 0 || g > 255 || b < 0 || b > 255) {
        throw std::invalid_argument("Каждый канал RGB должен быть целым числом от 0 до 255.");
    }
    return Color::from_bytes(static_cast<std::uint8_t>(r), static_cast<std::uint8_t>(g),
                             static_cast<std::uint8_t>(b));
}

void draw_rectangles(Canvas& canvas) {
    const Point center = read_point("Центр прямоугольника (x y): ");
    const int width = read_int("Ширина прямоугольника: ", 1, Image::max_dimension);
    const int height = read_int("Высота прямоугольника: ", 1, Image::max_dimension);
    const Color outline = read_color("Цвет контура RGB: ");
    const int thickness = read_int("Толщина контура: ", 1, Image::max_dimension);
    std::optional<Color> fill;
    if (read_int("Заливка прямоугольника (0 — нет, 1 — да): ", 0, 1) == 1) {
        fill = read_color("Цвет заливки RGB: ");
    }

    const Point square_center = read_point("Центр вложенных квадратов (x y): ");
    const int side = read_int("Начальная сторона квадрата: ", 1, Image::max_dimension);
    const int count = read_int("Число квадратов: ", 1, Image::max_dimension);
    const int step = read_int("Отступ между квадратами: ", 1, Image::max_dimension);
    const Color first = read_color("Начальный цвет RGB: ");
    const Color last = read_color("Конечный цвет RGB: ");

    std::vector<std::unique_ptr<IShape>> shapes;
    shapes.push_back(std::make_unique<Rectangle>(center, width, height, outline, thickness, fill));
    shapes.push_back(std::make_unique<NestedSquares>(square_center, side, count, step, first, last));
    for (const auto& shape : shapes) {
        shape->draw(canvas);
    }
}

void draw_line(Canvas& canvas) {
    const Point first = read_point("Точка A (x y): ");
    const Point last = read_point("Точка B (x y): ");
    const int mode = read_int("Алгоритм (1 — Ву, 2 — Брезенхем): ", 1, 2);
    const int thickness = mode == 2 ? read_int("Толщина: ", 1, Image::max_dimension) : 1;
    const Color color = read_color("Цвет линии RGB: ");
    const auto algorithm = mode == 1 ? LineSegment::Algorithm::Wu : LineSegment::Algorithm::Bresenham;
    LineSegment(first, last, color, algorithm, thickness).draw(canvas);
}

std::size_t draw_and_fill_polygon(Canvas& canvas) {
    const int count = read_int("Число вершин многоугольника: ", 3, 10'000);
    std::vector<Point> vertices;
    vertices.reserve(static_cast<std::size_t>(count));
    for (int i = 0; i < count; ++i) {
        std::cout << "Вершина " << i + 1 << ". ";
        vertices.push_back(read_point("Координаты (x y): "));
    }
    const Color outline = read_color("Цвет контура RGB: ");
    const Point seed = read_point("Затравочная точка (x y): ");
    const Color replacement = read_color("Цвет заливки RGB: ");
    const double tolerance = read_real("Допуск цвета (0..√3, дробь через точку): ", 0.0, std::sqrt(3.0));

    Polygon(std::move(vertices), outline).draw(canvas);
    return FloodFill::apply(canvas.image(), seed, replacement, tolerance);
}

void draw_radial_gradient(Canvas& canvas) {
    const Point center = read_point("Центр круга (x y): ");
    const double radius = read_real("Радиус: ", 0.0, Image::max_dimension);
    const Color center_color = read_color("Цвет центра RGB: ");
    const Color edge_color = read_color("Цвет края RGB: ");
    RadialGradient(center, radius, center_color, edge_color).apply(canvas.image());
}

std::string read_path(const char* prompt) {
    const std::string path = read_line(prompt);
    const auto first = path.find_first_not_of(" \t\r");
    if (first == std::string::npos) {
        throw std::invalid_argument("Имя файла не должно быть пустым.");
    }
    return path.substr(first, path.find_last_not_of(" \t\r") - first + 1);
}

void save_image(const Image& image) {
    const int format = read_int("Формат (1 — PPM P3, 2 — PGM P2): ", 1, 2);
    const auto path = read_path("Путь к файлу (например, result.ppm или result.pgm): ");

    const P3Exporter ppm;
    const P2Exporter pgm;
    const IPNMExporter& exporter = format == 1 ? static_cast<const IPNMExporter&>(ppm) : pgm;
    std::ofstream output(path, std::ios::binary);
    if (!output) {
        throw std::runtime_error("Не удалось открыть файл для записи: " + path);
    }
    exporter.write(image, output);
    output.close();
    if (!output) {
        throw std::runtime_error("Не удалось завершить запись файла: " + path);
    }
    std::cout << "Сохранено: " << path << " (" << image.width() << "×" << image.height() << ").\n";
}

void convert_image() {
    const auto source = read_path("Путь к исходному PPM или PGM: ");
    const auto destination = read_path("Путь к выходному PNG: ");
    convert_pnm_to_png(source, destination);
    std::cout << "Сохранено: " << destination << '\n';
}

} // namespace

int main() {
    while (true) {
        try {
            std::cout << "\nГрафический генератор Netpbm\n"
                         "1. Прямоугольник и вложенные квадраты\n"
                         "2. Отрезок по алгоритму Ву или Брезенхема\n"
                         "3. Многоугольник и Flood Fill\n"
                         "4. Вариант 3. Радиальный градиент и размытие Гаусса\n"
                         "5. Конвертация PPM или PGM в PNG\n"
                         "0. Выход\n";
            const int choice = read_int("Пункт меню: ", 0, 5);
            if (choice == 0) {
                return 0;
            }
            if (choice == 5) {
                convert_image();
                continue;
            }

            const int width = read_int("Ширина холста: ", 1, Image::max_dimension);
            const int height = read_int("Высота холста: ", 1, Image::max_dimension);
            const Color background = read_color("Цвет фона RGB: ");
            Canvas canvas(width, height, background);

            switch (choice) {
                case 1: draw_rectangles(canvas); break;
                case 2: draw_line(canvas); break;
                case 3: {
                    const auto filled = draw_and_fill_polygon(canvas);
                    std::cout << "Залито пикселей: " << filled << ".\n";
                    break;
                }
                case 4: draw_radial_gradient(canvas); break;
            }
            save_image(canvas.image());
        } catch (const EndOfInput&) {
            std::cout << '\n';
            return 0;
        } catch (const std::exception& error) {
            std::cerr << "Ошибка: " << error.what() << '\n';
            if (std::cin.bad()) {
                return 1;
            }
        }
    }
}
