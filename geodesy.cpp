#include "geodesy.hpp"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <vector>
#include <optional>
#include <cstring>
#include <cstdio>
#include <cmath>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

namespace geodesy {

namespace detail {

constexpr double A_WGS = 6378137.0;
constexpr double F_WGS = 1.0 / 298.257223563;
constexpr double A_BES = 6377397.155;
constexpr double F_BES = 1.0 / 299.1528128;

constexpr double H_TX = 598.1;
constexpr double H_TY = 73.7;
constexpr double H_TZ = 418.2;
constexpr double H_RX_SEC = 0.202;
constexpr double H_RY_SEC = 0.045;
constexpr double H_RZ_SEC = -2.455;
constexpr double H_SCALE = 6.7e-6;

inline double seconds_to_radians(double s) { return s * M_PI / (180.0 * 3600.0); }

inline void utm_to_wgs84(int zone, double easting, double northing,
                         double* out_lat, double* out_lon)
{
    const double k0 = 0.9996;
    double e2 = 2.0 * F_WGS - F_WGS * F_WGS;
    double e1sq = e2 / (1.0 - e2);

    double x = easting - 500000.0;
    double y = northing;

    double m = y / k0;
    double mu = m / (A_WGS * (1.0 - e2 / 4.0 - 3.0 * e2 * e2 / 64.0
                     - 5.0 * std::pow(e2, 3) / 256.0));

    double e1 = (1.0 - std::sqrt(1.0 - e2)) / (1.0 + std::sqrt(1.0 - e2));
    double phi1 = mu
        + (3.0 * e1 / 2.0 - 27.0 * std::pow(e1, 3) / 32.0) * std::sin(2.0 * mu)
        + (21.0 * e1 * e1 / 16.0 - 55.0 * std::pow(e1, 4) / 32.0) * std::sin(4.0 * mu)
        + (151.0 * std::pow(e1, 3) / 96.0) * std::sin(6.0 * mu)
        + (1097.0 * std::pow(e1, 4) / 512.0) * std::sin(8.0 * mu);

    double sp = std::sin(phi1), cp = std::cos(phi1), tp = std::tan(phi1);
    double n1 = A_WGS / std::sqrt(1.0 - e2 * sp * sp);
    double t1 = tp * tp;
    double c1 = e1sq * cp * cp;
    double r1 = A_WGS * (1.0 - e2) / std::pow(1.0 - e2 * sp * sp, 1.5);
    double d = x / (n1 * k0);

    double lat = phi1 - (n1 * tp / r1) * (
        d * d / 2.0
        - (5.0 + 3.0 * t1 + 10.0 * c1 - 4.0 * c1 * c1 - 9.0 * e1sq) * std::pow(d, 4) / 24.0
        + (61.0 + 90.0 * t1 + 298.0 * c1 + 45.0 * t1 * t1 - 252.0 * e1sq - 3.0 * c1 * c1)
          * std::pow(d, 6) / 720.0);

    double lon0 = (zone * 6.0 - 183.0) * M_PI / 180.0;
    double lon = lon0 + (
        d
        - (1.0 + 2.0 * t1 + c1) * std::pow(d, 3) / 6.0
        + (5.0 - 2.0 * c1 + 28.0 * t1 - 3.0 * c1 * c1 + 8.0 * e1sq + 24.0 * t1 * t1)
          * std::pow(d, 5) / 120.0) / cp;

    *out_lat = lat * 180.0 / M_PI;
    *out_lon = lon * 180.0 / M_PI;
}

inline void geodetic_to_ecef(double lat_deg, double lon_deg, double h,
                             double a, double e2,
                             double* x, double* y, double* z)
{
    double lat = lat_deg * M_PI / 180.0;
    double lon = lon_deg * M_PI / 180.0;
    double sl = std::sin(lat), cl = std::cos(lat);
    double n = a / std::sqrt(1.0 - e2 * sl * sl);
    *x = (n + h) * cl * std::cos(lon);
    *y = (n + h) * cl * std::sin(lon);
    *z = (n * (1.0 - e2) + h) * sl;
}

inline void ecef_to_geodetic(double x, double y, double z, double a, double e2,
                             double* lat_deg, double* lon_deg)
{
    double lon = std::atan2(y, x);
    double p = std::sqrt(x * x + y * y);
    double b = a * std::sqrt(1.0 - e2);
    double ep2 = (a * a - b * b) / (b * b);
    double theta = std::atan2(a * z, b * p);
    double st = std::sin(theta), ct = std::cos(theta);
    double lat = std::atan2(z + ep2 * b * st * st * st,
                            p - e2 * a * ct * ct * ct);
    *lat_deg = lat * 180.0 / M_PI;
    *lon_deg = lon * 180.0 / M_PI;
}

inline double current_decimal_year()
{
    SYSTEMTIME st;
    GetLocalTime(&st);
    return static_cast<double>(st.wYear)
        + (static_cast<double>(st.wMonth) - 1.0) / 12.0
        + (static_cast<double>(st.wDay) - 1.0) / 365.25;
}

inline void itrf2020_to_etrf2020_ecef(double x, double y, double z, double epoch,
                                      double* ox, double* oy, double* oz)
{
    const double t0 = 2015.0;
    double dt = epoch - t0;
    double mas2rad = M_PI / (180.0 * 3600.0 * 1000.0);
    double r1 = (2.236 + 0.086 * dt) * mas2rad;
    double r2 = (13.494 + 0.519 * dt) * mas2rad;
    double r3 = (-19.578 - 0.753 * dt) * mas2rad;
    double cx = -r3 * y + r2 * z;
    double cy =  r3 * x - r1 * z;
    double cz = -r2 * x + r1 * y;
    *ox = x + cx;
    *oy = y + cy;
    *oz = z + cz;
}

inline void wgs84_to_etrs89(double lat_deg, double lon_deg,
                            double* lat_e, double* lon_e)
{
    double e2 = 2.0 * F_WGS - F_WGS * F_WGS;
    double x, y, z, xe, ye, ze;
    geodetic_to_ecef(lat_deg, lon_deg, 0.0, A_WGS, e2, &x, &y, &z);
    itrf2020_to_etrf2020_ecef(x, y, z, current_decimal_year(), &xe, &ye, &ze);
    ecef_to_geodetic(xe, ye, ze, A_WGS, e2, lat_e, lon_e);
}

inline void helmert7_directional(double x, double y, double z, int direction,
                                   double* x2, double* y2, double* z2)
{
    double rx = seconds_to_radians(H_RX_SEC) * direction;
    double ry = seconds_to_radians(H_RY_SEC) * direction;
    double rz = seconds_to_radians(H_RZ_SEC) * direction;
    double s = 1.0 + H_SCALE * direction;
    double tx = H_TX * direction, ty = H_TY * direction, tz = H_TZ * direction;
    *x2 = tx + s * (x - rz * y + ry * z);
    *y2 = ty + s * (rz * x + y - rx * z);
    *z2 = tz + s * (-ry * x + rx * y + z);
}

inline void wgs84_to_dhdn_helmert(double lat, double lon, double* dlat, double* dlon)
{
    double e2w = 2.0 * F_WGS - F_WGS * F_WGS;
    double e2b = 2.0 * F_BES - F_BES * F_BES;
    double x, y, z, x2, y2, z2;
    geodetic_to_ecef(lat, lon, 0.0, A_WGS, e2w, &x, &y, &z);
    helmert7_directional(x, y, z, -1, &x2, &y2, &z2);
    ecef_to_geodetic(x2, y2, z2, A_BES, e2b, dlat, dlon);
}

inline int select_gk_zone(double lon)
{
    int zone = static_cast<int>(std::floor(lon / 3.0 + 0.5));
    if (zone < 2) zone = 2;
    if (zone > 8) zone = 8;
    return zone;
}

inline void gk_forward_ellipsoid(double lat_deg, double lon_deg, int gk_zone,
                                 double a, double f,
                                 double* R, double* H)
{
    const double k0 = 1.0;
    double e2 = 2.0 * f - f * f;
    double lon0 = (gk_zone * 3.0) * M_PI / 180.0;
    double fe = gk_zone * 1000000.0 + 500000.0;

    double lat = lat_deg * M_PI / 180.0;
    double lon = lon_deg * M_PI / 180.0;
    double dl = lon - lon0;

    double sl = std::sin(lat), cl = std::cos(lat), t = std::tan(lat);
    double eta2 = e2 / (1.0 - e2) * cl * cl;
    double n = a / std::sqrt(1.0 - e2 * sl * sl);
    double m = a * (
        (1.0 - e2 / 4.0 - 3.0 * e2 * e2 / 64.0 - 5.0 * std::pow(e2, 3) / 256.0) * lat
        - (3.0 * e2 / 8.0 + 3.0 * e2 * e2 / 32.0 + 45.0 * std::pow(e2, 3) / 1024.0) * std::sin(2.0 * lat)
        + (15.0 * e2 * e2 / 256.0 + 45.0 * std::pow(e2, 3) / 1024.0) * std::sin(4.0 * lat)
        - (35.0 * std::pow(e2, 3) / 3072.0) * std::sin(6.0 * lat));

    double t2 = t * t;
    double e2p = e2 / (1.0 - e2);

    double A = dl * cl;
    double A2 = A * A, A3 = A2 * A, A4 = A2 * A2, A5 = A4 * A, A6 = A3 * A3;

    *R = k0 * n * (
            A
            + A3 / 6.0 * (1.0 - t2 + eta2)
            + A5 / 120.0 * (5.0 - 18.0 * t2 + t2 * t2 + 72.0 * eta2 - 58.0 * e2p))
         + fe;

    *H = k0 * (
            m
            + n * t * (
                A2 / 2.0
                + A4 / 24.0 * (5.0 - t2 + 9.0 * eta2 + 4.0 * eta2 * eta2)
                + A6 / 720.0 * (61.0 - 58.0 * t2 + t2 * t2 + 600.0 * eta2 - 330.0 * e2p)));
}

inline void gk_forward(double lat_deg, double lon_deg, int gk_zone,
                       double* R, double* H)
{
    gk_forward_ellipsoid(lat_deg, lon_deg, gk_zone, A_BES, F_BES, R, H);
}

} // namespace detail

class Ntv2Grid {
public:
    bool load_from_bytes(const unsigned char* buf, size_t len)
    {
        owned_.clear();
        return parse(buf, len);
    }

    bool load_from_resource(HINSTANCE hInst)
    {
        owned_.clear();
        HRSRC hr = FindResourceW(hInst, MAKEINTRESOURCEW(101), RT_RCDATA);
        if (!hr) return false;
        HGLOBAL hg = LoadResource(hInst, hr);
        if (!hg) return false;
        const unsigned char* p = static_cast<const unsigned char*>(LockResource(hg));
        DWORD sz = SizeofResource(hInst, hr);
        if (!p || !sz) return false;
        return parse(p, static_cast<size_t>(sz));
    }

#ifdef TEST_BUILD
    bool load_from_file(const char* path)
    {
        owned_.clear();
        FILE* f = std::fopen(path, "rb");
        if (!f) return false;
        std::fseek(f, 0, SEEK_END);
        long n = std::ftell(f);
        std::fseek(f, 0, SEEK_SET);
        if (n <= 0) { std::fclose(f); return false; }
        owned_.resize(static_cast<size_t>(n));
        size_t rd = std::fread(owned_.data(), 1, owned_.size(), f);
        std::fclose(f);
        if (rd != owned_.size()) { owned_.clear(); return false; }
        return parse(owned_.data(), owned_.size());
    }
#endif

    bool shift(double lat_deg, double lon_deg, double* dlat_sec, double* dlon_sec) const
    {
        if (!ok_) return false;
        double lat_s = lat_deg * 3600.0;
        double lonpw = -lon_deg * 3600.0;
        double fi = (lat_s - s_lat_) / lat_inc_;
        double fj = (lonpw - e_long_) / long_inc_;
        if (fi < 0.0 || fi > nrows_ - 1 || fj < 0.0 || fj > ncols_ - 1) return false;
        int i0 = static_cast<int>(std::floor(fi)), j0 = static_cast<int>(std::floor(fj));
        if (i0 > nrows_ - 2) i0 = nrows_ - 2;
        if (j0 > ncols_ - 2) j0 = ncols_ - 2;
        double di = fi - i0, dj = fj - j0;
        double a_ls, a_lo, b_ls, b_lo, c_ls, c_lo, d_ls, d_lo;
        node(i0,     j0,     &a_ls, &a_lo);
        node(i0,     j0 + 1, &b_ls, &b_lo);
        node(i0 + 1, j0,     &c_ls, &c_lo);
        node(i0 + 1, j0 + 1, &d_ls, &d_lo);
        *dlat_sec = a_ls + (b_ls - a_ls) * dj + (c_ls - a_ls) * di
                  + (a_ls + d_ls - b_ls - c_ls) * di * dj;
        *dlon_sec = a_lo + (b_lo - a_lo) * dj + (c_lo - a_lo) * di
                  + (a_lo + d_lo - b_lo - c_lo) * di * dj;
        return true;
    }

    bool etrs_to_dhdn(double lat_e, double lon_e, double* lat_d, double* lon_d) const
    {
        if (!ok_) return false;
        double la = lat_e, lo = lon_e;
        for (int it = 0; it < 8; it++) {
            double ds, dl;
            if (!shift(la, lo, &ds, &dl)) return false;
            double la_new = lat_e - ds / 3600.0;
            double lo_new = lon_e + dl / 3600.0;
            double delta = std::fabs(la_new - la) + std::fabs(lo_new - lo);
            la = la_new; lo = lo_new;
            if (delta < 1e-11) break;
        }
        *lat_d = la; *lon_d = lo;
        return true;
    }

    bool ok() const { return ok_; }
    int nrows() const { return nrows_; }
    int ncols() const { return ncols_; }
    double south_lat_deg() const { return s_lat_ / 3600.0; }
    double north_lat_deg() const { return n_lat_ / 3600.0; }
    double west_lon_deg() const { return -w_long_ / 3600.0; }
    double east_lon_deg() const { return -e_long_ / 3600.0; }

private:
    bool ok_ = false;
    double s_lat_ = 0, n_lat_ = 0, e_long_ = 0, w_long_ = 0, lat_inc_ = 0, long_inc_ = 0;
    int nrows_ = 0, ncols_ = 0;
    const unsigned char* base_ = nullptr;
    std::vector<unsigned char> owned_;

    static double read_double(const unsigned char* p)
    {
        double v;
        std::memcpy(&v, p, 8);
        return v;
    }

    static int read_int(const unsigned char* p)
    {
        int v;
        std::memcpy(&v, p, 4);
        return v;
    }

    static float read_float(const unsigned char* p)
    {
        float v;
        std::memcpy(&v, p, 4);
        return v;
    }

    bool parse(const unsigned char* buf, size_t len)
    {
        ok_ = false;
        base_ = nullptr;
        if (!buf || len < 352) return false;
        if (std::memcmp(buf, "NUM_OREC", 8) != 0) return false;
        const unsigned char* sh = buf + 176;
        s_lat_    = read_double(sh + 4 * 16 + 8);
        n_lat_    = read_double(sh + 5 * 16 + 8);
        e_long_   = read_double(sh + 6 * 16 + 8);
        w_long_   = read_double(sh + 7 * 16 + 8);
        lat_inc_  = read_double(sh + 8 * 16 + 8);
        long_inc_ = read_double(sh + 9 * 16 + 8);
        int count = read_int(sh + 10 * 16 + 8);
        if (lat_inc_ <= 0.0 || long_inc_ <= 0.0) return false;
        nrows_ = static_cast<int>((n_lat_ - s_lat_) / lat_inc_ + 0.5) + 1;
        ncols_ = static_cast<int>((w_long_ - e_long_) / long_inc_ + 0.5) + 1;
        if (nrows_ < 2 || ncols_ < 2) return false;
        if (static_cast<size_t>(nrows_) * static_cast<size_t>(ncols_) != static_cast<size_t>(count)) return false;
        if (352 + static_cast<size_t>(count) * 16 > len) return false;
        base_ = buf + 352;
        ok_ = true;
        return true;
    }

    void node(int i, int j, double* ls, double* lo) const
    {
        const unsigned char* p = base_ + (static_cast<size_t>(i) * ncols_ + j) * 16;
        *ls = read_float(p);
        *lo = read_float(p + 4);
    }
};

struct CoordinateConverter::Impl {
    Ntv2Grid grid;

    int wgs84_to_dhdn(double lat, double lon, double* dlat, double* dlon) const
    {
        if (grid.etrs_to_dhdn(lat, lon, dlat, dlon)) return 1;
        detail::wgs84_to_dhdn_helmert(lat, lon, dlat, dlon);
        return 0;
    }
};

CoordinateConverter::CoordinateConverter() : impl_(new Impl()) {}
CoordinateConverter::~CoordinateConverter() { delete impl_; }

void CoordinateConverter::load_ntv2_resource(HINSTANCE hInst)
{
    impl_->grid.load_from_resource(hInst);
}

std::optional<ConvResult> CoordinateConverter::convert(int utm_zone, double easting, double northing,
                                                         bool input_etrs89) const
{
    if (utm_zone < 31 || utm_zone > 35) return std::nullopt;

    ConvResult res{};
    double lat_in, lon_in, lat_e, lon_e, lat_d, lon_d, r, h, r_e, h_e;

    detail::utm_to_wgs84(utm_zone, easting, northing, &lat_in, &lon_in);
    if (input_etrs89) {
        lat_e = lat_in;
        lon_e = lon_in;
    } else {
        detail::wgs84_to_etrs89(lat_in, lon_in, &lat_e, &lon_e);
    }

    res.dhdn_in_grid = impl_->wgs84_to_dhdn(lat_e, lon_e, &lat_d, &lon_d);
    int gk = detail::select_gk_zone(lon_d);
    int gk_e = detail::select_gk_zone(lon_e);
    detail::gk_forward(lat_d, lon_d, gk, &r, &h);
    detail::gk_forward_ellipsoid(lat_e, lon_e, gk_e, detail::A_WGS, detail::F_WGS, &r_e, &h_e);

    res.rechtswert = r;
    res.hochwert = h;
    res.gk_zone = gk;
    res.rechtswert_etrs = r_e;
    res.hochwert_etrs = h_e;
    res.gk_zone_etrs = gk_e;
    res.lat_wgs = lat_in;
    res.lon_wgs = lon_in;
    res.lat_etrs = lat_e;
    res.lon_etrs = lon_e;
    res.lat_dhdn = lat_d;
    res.lon_dhdn = lon_d;
    return res;
}

} // namespace geodesy

