#include "layout.hpp"

namespace ui {

Layout::Layout(int screen_dpi) : dpi_(screen_dpi < 96 ? 96 : screen_dpi) {}

int Layout::dp(int logical_px) const
{
    return MulDiv(logical_px, dpi_, 96);
}

int Layout::separator_x() const
{
    return dp(cfg::form_panel_width);
}

RECT Layout::map_rect() const
{
    using namespace cfg;
    const int x = dp(form_panel_width + separator_width + map_margin_left);
    const int y = dp(map_margin_top);
    const int w = dp(map_width);
    const int h = dp(map_height);
    return RECT{x, y, x + w, y + h};
}

RECT Layout::map_reset_button_rect(const RECT& map) const
{
    using namespace cfg;
    const int w = dp(map_reset_button_width);
    const int h = dp(map_reset_button_height);
    const int m = dp(map_reset_button_margin);
    return RECT{map.right - m - w, map.top + m, map.right - m, map.top + m + h};
}

FormLayout Layout::form(int edit_inner_height) const
{
    using namespace cfg;

    FormLayout f{};

    f.content_width = form_panel_width - form_margin_left - form_margin_right;
    f.field_x = form_margin_left + label_width + label_field_gap;
    f.value_x = form_margin_left + group_inner_pad + result_label_width;
    f.value_width = f.content_width - group_inner_pad * 2 - result_label_width
                    - copy_button_width - copy_gap;
    f.copy_x = form_margin_left + f.content_width - group_inner_pad - copy_button_width;
    f.copy_y_offset = (result_row_height - copy_button_height) / 2;

    f.y_title = title_y;
    f.y_zone = fields_top_y;
    f.y_east = fields_top_y + row_height;
    f.y_north = fields_top_y + row_height * 2;
    f.y_datum = f.y_north + row_height;
    f.y_convert = f.y_datum + datum_group_height + convert_button_gap;
    f.y_utm_result = f.y_convert + convert_button_height + convert_result_gap;

    f.gk_dhdn_y = f.y_utm_result + result_row_height + group_gap;
    f.gk_dhdn_h = group_title_height + result_row_height * 3 + group_inner_pad;
    f.gk_dhdn_row = f.gk_dhdn_y + group_title_height;

    f.gk_etrs_y = f.gk_dhdn_y + f.gk_dhdn_h + group_gap;
    f.gk_etrs_h = group_title_height + result_row_height * 3 + group_inner_pad;
    f.gk_etrs_row = f.gk_etrs_y + group_title_height;

    f.geo_y = f.gk_etrs_y + f.gk_etrs_h + group_gap;
    f.geo_h = group_title_height + result_row_height * 2 + group_inner_pad;
    f.geo_row = f.geo_y + group_title_height;

    f.y_error = f.geo_y + f.geo_h + error_box_gap;

    const int box_l = dp(f.field_x);
    const int box_w = dp(field_width);
    const int box_h = dp(field_height);
    const int edit_h = edit_inner_height > 0 ? edit_inner_height : box_h;

    const int east_top = dp(f.y_east);
    f.east_field_box = {box_l, east_top, box_l + box_w, east_top + box_h};

    const int north_top = dp(f.y_north);
    f.north_field_box = {box_l, north_top, box_l + box_w, north_top + box_h};
    (void)edit_h;

    const int err_l = dp(form_margin_left);
    const int err_t = dp(f.y_error);
    const int err_w = dp(f.content_width);
    const int err_h = dp(error_box_height);
    f.error_box = {err_l, err_t, err_l + err_w, err_t + err_h};
    (void)error_text_pad;

    return f;
}

} // namespace ui
