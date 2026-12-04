#include "pnm.hpp"

#include <ostream>
#include <stdexcept>
#include <string>

namespace {

void write_header(std::ostream& output, const Image& image, const char* magic) {
    output << magic << '\n' << std::to_string(image.width()) << ' '
           << std::to_string(image.height()) << "\n255\n";
}

class RasterWriter {
public:
    explicit RasterWriter(std::ostream& output) : output_(output) {}

    void value(int sample) {
        const auto text = std::to_string(sample);
        if (column_ != 0 && column_ + 1 + text.size() > 70) {
            output_.put('\n');
            column_ = 0;
        }
        if (column_ != 0) {
            output_.put(' ');
            ++column_;
        }
        output_ << text;
        column_ += text.size();
    }

    void finish() {
        output_.put('\n');
        if (!output_) {
            throw std::runtime_error("Не удалось записать данные изображения.");
        }
    }

private:
    std::ostream& output_;
    std::size_t column_ = 0;
};

} // namespace

void P2Exporter::write(const Image& image, std::ostream& output) const {
    write_header(output, image, "P2");
    RasterWriter raster(output);
    for (std::size_t i = 0; i < image.size(); ++i) {
        raster.value(image.data()[i].to_grayscale());
    }
    raster.finish();
}

void P3Exporter::write(const Image& image, std::ostream& output) const {
    write_header(output, image, "P3");
    RasterWriter raster(output);
    for (std::size_t i = 0; i < image.size(); ++i) {
        const Color& pixel = image.data()[i];
        raster.value(Color::to_byte(pixel.red()));
        raster.value(Color::to_byte(pixel.green()));
        raster.value(Color::to_byte(pixel.blue()));
    }
    raster.finish();
}
