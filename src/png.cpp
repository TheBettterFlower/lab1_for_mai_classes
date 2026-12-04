#include "png.hpp"
#include "raster.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <cstdint>
#include <fstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace {

using Bytes = std::vector<std::uint8_t>;

struct PnmRaster {
    std::uint32_t width;
    std::uint32_t height;
    bool grayscale;
    Bytes scanlines;
};

bool is_space(int byte) {
    return byte == ' ' || byte == '\n' || byte == '\r' || byte == '\t' ||
           byte == '\v' || byte == '\f';
}

class PnmReader {
public:
    explicit PnmReader(std::istream& input) : input_(input) {}

    bool has_token() {
        while (true) {
            const int next = input_.peek();
            if (next == '#') {
                int byte;
                do {
                    byte = input_.get();
                } while (byte != std::char_traits<char>::eof() && byte != '\n' && byte != '\r');
                continue;
            }
            if (!is_space(next)) {
                if (input_.bad()) {
                    throw std::runtime_error("Не удалось прочитать файл Netpbm.");
                }
                return next != std::char_traits<char>::eof();
            }
            input_.get();
        }
    }

    std::string token() {
        if (!has_token()) {
            throw std::invalid_argument("Файл Netpbm закончился раньше, чем ожидалось.");
        }
        std::string value;
        for (int next = input_.peek(); next != std::char_traits<char>::eof() &&
                                       next != '#' && !is_space(next); next = input_.peek()) {
            if (value.size() == 32) {
                throw std::invalid_argument("Слишком длинное значение в файле Netpbm.");
            }
            value.push_back(static_cast<char>(input_.get()));
        }
        return value;
    }

    std::uint32_t number(std::uint32_t maximum) {
        const auto text = token();
        std::uint32_t value{};
        const auto end = text.data() + text.size();
        const auto parsed = std::from_chars(text.data(), end, value);
        if (parsed.ec != std::errc{} || parsed.ptr != end || value > maximum) {
            throw std::invalid_argument("Недопустимое числовое значение в файле Netpbm.");
        }
        return value;
    }

private:
    std::istream& input_;
};

PnmRaster read_pnm(std::istream& input) {
    PnmReader reader(input);
    const auto magic = reader.token();
    if (magic != "P2" && magic != "P3") {
        throw std::invalid_argument("Для конвертации нужен текстовый PGM P2 или PPM P3.");
    }

    const auto width = reader.number(Image::max_dimension);
    const auto height = reader.number(Image::max_dimension);
    const auto max_sample = reader.number(65535);
    if (width == 0 || height == 0 || static_cast<std::size_t>(width) * height > Image::max_pixels) {
        throw std::invalid_argument("Недопустимые размеры изображения Netpbm.");
    }
    if (max_sample == 0) {
        throw std::invalid_argument("Максимум канала Netpbm должен быть положительным.");
    }

    PnmRaster raster{width, height, magic == "P2", {}};
    const auto samples_per_row = static_cast<std::size_t>(width) * (raster.grayscale ? 1 : 3);
    raster.scanlines.reserve((samples_per_row + 1) * height);
    for (std::uint32_t y = 0; y < height; ++y) {
        raster.scanlines.push_back(0); // Фильтр PNG None.
        for (std::size_t x = 0; x < samples_per_row; ++x) {
            const auto value = reader.number(max_sample);
            raster.scanlines.push_back(static_cast<std::uint8_t>((value * 255 + max_sample / 2) / max_sample));
        }
    }
    if (reader.has_token()) {
        throw std::invalid_argument("После пикселей Netpbm остались лишние данные.");
    }
    return raster;
}

std::array<std::uint8_t, 4> big_endian(std::uint32_t value) {
    return {static_cast<std::uint8_t>(value >> 24), static_cast<std::uint8_t>(value >> 16),
            static_cast<std::uint8_t>(value >> 8), static_cast<std::uint8_t>(value)};
}

std::uint32_t crc32(std::uint32_t crc, const std::uint8_t* bytes, std::size_t size) {
    for (std::size_t i = 0; i < size; ++i) {
        crc ^= bytes[i];
        for (int bit = 0; bit < 8; ++bit) {
            crc = (crc >> 1) ^ ((crc & 1) ? 0xedb88320u : 0u);
        }
    }
    return crc;
}

void write_bytes(std::ostream& output, const std::uint8_t* data, std::size_t size) {
    if (size != 0) {
        output.write(reinterpret_cast<const char*>(data), static_cast<std::streamsize>(size));
    }
}

void write_chunk(std::ostream& output, std::string_view type, const Bytes& payload) {
    const auto length = big_endian(static_cast<std::uint32_t>(payload.size()));
    const auto* type_bytes = reinterpret_cast<const std::uint8_t*>(type.data());
    auto crc = crc32(0xffffffffu, type_bytes, type.size());
    crc = crc32(crc, payload.data(), payload.size());
    const auto checksum = big_endian(crc ^ 0xffffffffu);

    write_bytes(output, length.data(), length.size());
    write_bytes(output, type_bytes, type.size());
    write_bytes(output, payload.data(), payload.size());
    write_bytes(output, checksum.data(), checksum.size());
}

Bytes stored_deflate(const Bytes& data) {
    constexpr std::size_t block_limit = 65535;
    Bytes stream{0x78, 0x01}; // Заголовок zlib с DEFLATE и без словаря.
    stream.reserve(6 + data.size() + 5 * ((data.size() + block_limit - 1) / block_limit));

    for (std::size_t start = 0; start < data.size();) {
        const auto size = std::min(block_limit, data.size() - start);
        const auto end = start + size;
        const auto complement = static_cast<std::uint16_t>(size ^ 0xffffu);
        stream.push_back(end == data.size() ? 1 : 0); // BFINAL, BTYPE=00.
        stream.push_back(static_cast<std::uint8_t>(size));
        stream.push_back(static_cast<std::uint8_t>(size >> 8));
        stream.push_back(static_cast<std::uint8_t>(complement));
        stream.push_back(static_cast<std::uint8_t>(complement >> 8));
        stream.insert(stream.end(), data.begin() + start, data.begin() + end);
        start = end;
    }

    constexpr std::uint32_t modulus = 65521;
    std::uint32_t a = 1;
    std::uint32_t b = 0;
    for (const auto byte : data) {
        a = (a + byte) % modulus;
        b = (b + a) % modulus;
    }
    const auto checksum = big_endian((b << 16) | a);
    stream.insert(stream.end(), checksum.begin(), checksum.end());
    return stream;
}

void write_png(const PnmRaster& raster, std::ostream& output) {
    constexpr std::array<std::uint8_t, 8> signature{137, 80, 78, 71, 13, 10, 26, 10};
    write_bytes(output, signature.data(), signature.size());

    const auto width = big_endian(raster.width);
    const auto height = big_endian(raster.height);
    Bytes header(width.begin(), width.end());
    header.insert(header.end(), height.begin(), height.end());
    const std::uint8_t color_type = raster.grayscale ? 0 : 2;
    header.insert(header.end(), {8, color_type, 0, 0, 0});
    write_chunk(output, "IHDR", header);
    write_chunk(output, "IDAT", stored_deflate(raster.scanlines));
    write_chunk(output, "IEND", {});
}

class TemporaryPng {
public:
    explicit TemporaryPng(const std::filesystem::path& destination) {
        for (int i = 0; i < 100; ++i) {
            auto directory = destination.parent_path() / (".raster-png-" + std::to_string(i));
            auto filename = directory / "image.png";
            std::error_code error;
            if (std::filesystem::create_directory(directory, error)) {
                directory_.swap(directory);
                filename_.swap(filename);
                return;
            }
            if (error && error != std::errc::file_exists) {
                throw std::runtime_error("Не удалось подготовить запись PNG: " + error.message());
            }
        }
        throw std::runtime_error("Не удалось выделить временный путь для PNG.");
    }

    TemporaryPng(const TemporaryPng&) = delete;
    TemporaryPng& operator=(const TemporaryPng&) = delete;

    ~TemporaryPng() {
        std::error_code error;
        std::filesystem::remove(filename_, error);
        std::filesystem::remove(directory_, error);
    }

    const std::filesystem::path& filename() const noexcept { return filename_; }

private:
    std::filesystem::path directory_;
    std::filesystem::path filename_;
};

} // namespace

void convert_pnm_to_png(const std::filesystem::path& source,
                        const std::filesystem::path& destination) {
    std::ifstream input(source, std::ios::binary);
    if (!input) {
        throw std::runtime_error("Не удалось открыть PPM/PGM: " + source.string());
    }
    std::error_code error;
    if (std::filesystem::equivalent(source, destination, error)) {
        throw std::invalid_argument("Для PNG укажите путь, отличный от исходного файла.");
    }
    const auto raster = read_pnm(input);

    TemporaryPng temporary(destination);
    std::ofstream output(temporary.filename(), std::ios::binary);
    if (!output) {
        throw std::runtime_error("Не удалось открыть файл PNG для записи.");
    }
    write_png(raster, output);
    output.close();
    if (!output) {
        throw std::runtime_error("Не удалось завершить запись файла PNG.");
    }
    std::filesystem::rename(temporary.filename(), destination, error);
    if (error) {
        throw std::runtime_error("Не удалось сохранить PNG: " + error.message());
    }
}
