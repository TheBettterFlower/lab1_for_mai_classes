#ifndef PNG_HPP
#define PNG_HPP

#include <filesystem>

void convert_pnm_to_png(const std::filesystem::path& source,
                        const std::filesystem::path& destination);

#endif
