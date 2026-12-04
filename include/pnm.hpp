#ifndef PNM_HPP
#define PNM_HPP

#include "raster.hpp"

#include <iosfwd>

class IPNMExporter {
public:
    virtual ~IPNMExporter() = default;
    virtual void write(const Image& image, std::ostream& output) const = 0;
};

class P2Exporter final : public IPNMExporter {
public:
    void write(const Image& image, std::ostream& output) const override;
};

class P3Exporter final : public IPNMExporter {
public:
    void write(const Image& image, std::ostream& output) const override;
};

#endif
