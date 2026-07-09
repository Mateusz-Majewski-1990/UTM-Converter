#pragma once

#include "layout_config.hpp"

#include <windows.h>

namespace ui {

// Obliczone pozycje formularza (piksele ekranu po skalowaniu DPI).
struct FormLayout {
    int content_width = 0;
    int field_x = 0;
    int value_x = 0;
    int value_width = 0;
    int copy_x = 0;
    int copy_y_offset = 0;

    int y_title = 0;
    int y_zone = 0;
    int y_east = 0;
    int y_north = 0;
    int y_datum = 0;
    int y_convert = 0;
    int y_utm_result = 0;

    int gk_dhdn_y = 0;
    int gk_dhdn_h = 0;
    int gk_etrs_y = 0;
    int gk_etrs_h = 0;
    int geo_y = 0;
    int geo_h = 0;
    int y_error = 0;

    int gk_dhdn_row = 0;
    int gk_etrs_row = 0;
    int geo_row = 0;

    RECT east_field_box{};
    RECT north_field_box{};
    RECT error_box{};
};

class Layout {
public:
    explicit Layout(int screen_dpi = 96);

    int dpi() const { return dpi_; }
    int dp(int logical_px) const;

    int client_width() const { return dp(cfg::window_width); }
    int client_height() const { return dp(cfg::window_height); }

    int separator_x() const;
    RECT map_rect() const;
    RECT map_reset_button_rect(const RECT& map) const;

    FormLayout form(int edit_inner_height) const;

private:
    int dpi_;
};

} // namespace ui
