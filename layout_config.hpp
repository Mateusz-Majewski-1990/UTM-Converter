#pragma once

/*
 * =============================================================================
 *  KONFIGURACJA UKŁADU APLIKACJI
 * =============================================================================
 *  Wszystkie wymiary w pikselach logicznych (jak przy 96 DPI).
 *  System sam przeskaluje je na ekranach HiDPI.
 *
 *  Edytuj tylko ten plik, żeby zmienić rozmiar okna, formularza lub mapy.
 * =============================================================================
 */

namespace ui::cfg {

// --- Okno (obszar kliencki — bez ramki okna i paska menu) -----------------
// Szerokość i wysokość okna liczą się z poniższych wartości — nie musisz ich
// liczyć ręcznie (patrz window_width / window_height na dole pliku).

inline constexpr wchar_t window_title[] = L"UTM Coordinate Converter";

// --- Podział: formularz | separator | mapa ---------------------------------

inline constexpr int form_panel_width = 470;
inline constexpr int separator_width  = 1;

// --- Mapa ------------------------------------------------------------------
// Ustaw rozmiar mapy i marginesy wokół niej (od krawędzi okna).

inline constexpr int map_margin_left   = 10;
inline constexpr int map_margin_top    = 10;
inline constexpr int map_margin_right  = 10;
inline constexpr int map_margin_bottom = 10;

inline constexpr int map_width  = 730;
inline constexpr int map_height = 730;

// Widok mapy przy starcie i po „Reset map”
inline constexpr double map_start_lat = 51.0;
inline constexpr double map_start_lon = 10.0;
inline constexpr int map_start_zoom = 6;
inline constexpr int map_result_zoom = 15;  // po Convert

// Przycisk resetu mapy (prawy górny róg obszaru mapy)
inline constexpr int map_reset_button_width  = 88;
inline constexpr int map_reset_button_height = 26;
inline constexpr int map_reset_button_margin = 8;

// Pozycja mapy: X = form_panel_width + separator_width + map_margin_left
//               Y = map_margin_top

// --- Formularz (lewy panel) ------------------------------------------------

inline constexpr int form_margin_left = 20;
inline constexpr int form_margin_right = 20;

inline constexpr int title_y      = 8;
inline constexpr int title_height = 24;

inline constexpr int fields_top_y = 44;   // pierwszy wiersz (UTM zone)
inline constexpr int row_height   = 40;

inline constexpr int label_width  = 122;
inline constexpr int label_field_gap = 8;
inline constexpr int field_width  = 200;
inline constexpr int field_height = 30;

// Grupa „Input datum”
inline constexpr int datum_group_height = 72;
inline constexpr int datum_inner_pad    = 12;
inline constexpr int datum_radio_y1     = 22;  // od góry ramki grupy
inline constexpr int datum_radio_y2     = 44;
inline constexpr int datum_radio_height = 20;

// Przycisk Convert
inline constexpr int convert_button_height = 36;
inline constexpr int convert_button_gap    = 8;   // pod grupą datum
inline constexpr int convert_result_gap    = 10;  // nad wynikami UTM

// Sekcja wyników
inline constexpr int result_row_height   = 30;
inline constexpr int group_title_height  = 24;
inline constexpr int group_inner_pad     = 12;
inline constexpr int group_gap           = 12;

inline constexpr int result_label_width = 124;
inline constexpr int copy_button_width  = 56;
inline constexpr int copy_button_height = 24;
inline constexpr int copy_gap           = 10;

// Pole błędu (na dole formularza)
inline constexpr int error_box_height = 28;
inline constexpr int error_box_gap    = 8;   // pod ostatnią grupą
inline constexpr int error_text_pad   = 6;

// --- Wygląd (zaokrąglenia, czcionki) ---------------------------------------

inline constexpr int corner_radius       = 8;
inline constexpr int corner_radius_small = 6;
inline constexpr int zone_bar_gap        = 2;

inline constexpr int font_size_body  = 11;
inline constexpr int font_size_title = 13;
inline constexpr int font_size_small = 8;

// --- Rozmiar okna (wyliczany — zmieniaj map_width/map_height powyżej) ------

inline constexpr int window_width = form_panel_width + separator_width
    + map_margin_left + map_width + map_margin_right;

inline constexpr int window_height = map_margin_top + map_height + map_margin_bottom;

} // namespace ui::cfg
