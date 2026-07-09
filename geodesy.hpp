#pragma once

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <optional>

namespace geodesy {

struct ConvResult {
    double rechtswert;
    double hochwert;
    int    gk_zone;
    int    dhdn_in_grid;
    double rechtswert_etrs;
    double hochwert_etrs;
    int    gk_zone_etrs;
    double lat_wgs;
    double lon_wgs;
    double lat_etrs;
    double lon_etrs;
    double lat_dhdn;
    double lon_dhdn;
};

class CoordinateConverter {
public:
    CoordinateConverter();
    ~CoordinateConverter();

    CoordinateConverter(const CoordinateConverter&) = delete;
    CoordinateConverter& operator=(const CoordinateConverter&) = delete;

    void load_ntv2_resource(HINSTANCE hInst);

    std::optional<ConvResult> convert(int utm_zone, double easting, double northing,
                                      bool input_etrs89) const;

private:
    struct Impl;
    Impl* impl_;
};

} // namespace geodesy
