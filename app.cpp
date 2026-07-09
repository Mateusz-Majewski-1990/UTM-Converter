#include "geodesy.hpp"
#include "map_view.hpp"
#include "layout.hpp"
#include "layout_config.hpp"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <windowsx.h>
#include <commctrl.h>
#include <dwmapi.h>
#include <uxtheme.h>
#include <shellapi.h>

#include <optional>
#include <cstring>
#include <cstdio>
#include <cmath>

#ifndef DWMWA_WINDOW_CORNER_PREFERENCE
#define DWMWA_WINDOW_CORNER_PREFERENCE 33
#endif
#ifndef DWMWCP_ROUND
#define DWMWCP_ROUND 2
#endif

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

namespace ui {

#define IDC_ZONE_BAR 1010
#define IDC_BTN      1004
#define IDC_EAST     1002
#define IDC_NORTH    1003
#define IDC_ERR      1009

#define IDC_RUTM     1005
#define IDC_RZONE    1006
#define IDC_RR       1007
#define IDC_RH       1008
#define IDC_RWGS     1011
#define IDC_RDHDN    1012
#define IDC_RZONE_E  1013
#define IDC_RR_E     1014
#define IDC_RH_E     1015
#define IDC_DATUM_ETRS 1020
#define IDC_DATUM_GPS  1021
#define IDC_LBL_GEO    1022

#define IDC_CP_BASE  1100
#define IDC_CP_UTM   1100
#define IDC_CP_ZONE  1101
#define IDC_CP_R     1102
#define IDC_CP_H     1103
#define IDC_CP_WGS   1104
#define IDC_CP_DHDN  1105
#define IDC_CP_ZONE_E 1106
#define IDC_CP_R_E    1107
#define IDC_CP_H_E    1108
#define IDC_MAP_RESET 1030
#define CP_COUNT      9

#define IDM_ABOUT     2000
#define IDM_VERIFY_BKG 2001

#define IDI_APP       1

#define BKG_VERIFY_URL L"https://gdz.bkg.bund.de/koordinatentransformation"

#define CLR_TEXT      RGB(26, 26, 26)
#define CLR_BORDER    RGB(209, 209, 209)
#define CLR_SEL_BG    RGB(229, 241, 251)
#define CLR_BTN_HOVER RGB(0, 120, 212)
#define CLR_BTN_PRESS RGB(0, 80, 150)
#define CLR_BTN_DEF   RGB(0, 95, 184)

enum {
    CP_UTM_IDX, CP_ZONE_IDX, CP_R_IDX, CP_H_IDX,
    CP_WGS_IDX, CP_DHDN_IDX,
    CP_ZONE_E_IDX, CP_R_E_IDX, CP_H_E_IDX
};

#define ZONE_COUNT 5

static const wchar_t* const ZONE_LABELS[ZONE_COUNT] =
    { L"31N", L"32N", L"33N", L"34N", L"35N" };
static const wchar_t* const ZONE_CC[ZONE_COUNT] =
    { L"DE", L"DE", L"DE\u00b7PL", L"PL", L"PL" };
static const COLORREF ZONE_CC_CLR[ZONE_COUNT] = {
    RGB(90, 90, 90), RGB(90, 90, 90), RGB(120, 60, 150),
    RGB(180, 40, 40), RGB(180, 40, 40)
};

static const wchar_t* const kZoneBarWindowClass = L"UtmZoneBar";
static const wchar_t* const kMainWindowClass = L"UtmGkConverterWnd";

class Application {
public:
    explicit Application(HINSTANCE hInst);

    int run(int show);

private:
    HINSTANCE hinst_;
    HWND hwnd_main_ = nullptr;
    geodesy::CoordinateConverter converter_;

    HFONT ui_font_ = nullptr;
    HFONT ui_font_bold_ = nullptr;
    HFONT ui_font_title_ = nullptr;
    HFONT ui_font_small_ = nullptr;

    UINT screen_dpi_ = 96;
    Layout layout_{96};
    int selected_zone_index_ = 1;
    int hovered_zone_index_ = -1;
    int convert_button_hover_ = 0;
    int copy_button_hover_ = -1;

    HANDLE activation_context_ = INVALID_HANDLE_VALUE;
    ULONG_PTR activation_context_cookie_ = 0;

    HWND geographic_coordinate_label_ = nullptr;
    WNDPROC old_copy_button_procedure_ = nullptr;
    WNDPROC old_convert_button_procedure_ = nullptr;
    WNDPROC old_edit_procedure_ = nullptr;

    wchar_t clipboard_text_[CP_COUNT][80]{};
    RECT coordinate_input_field_boxes_[2]{};
    RECT error_message_box_{};
    MapView map_view_;
    bool map_created_ = false;

    static Application* from_hwnd(HWND hwnd)
    {
        return reinterpret_cast<Application*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }

    static LRESULT CALLBACK application_window_procedure(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
    static LRESULT CALLBACK zone_bar_window_procedure(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
    static LRESULT CALLBACK copy_button_subclass_procedure(HWND button, UINT message, WPARAM wparam, LPARAM lparam);
    static LRESULT CALLBACK convert_button_subclass_procedure(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
    static LRESULT CALLBACK edit_subclass_procedure(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
    static BOOL CALLBACK reset_copy_labels_callback(HWND child, LPARAM lp);

    LRESULT handle_message(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
    LRESULT handle_zone_bar_message(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
    LRESULT handle_copy_button_subclass(HWND button, UINT message, WPARAM wparam, LPARAM lparam);
    LRESULT handle_convert_button_subclass(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
    LRESULT handle_edit_subclass(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);

    void activate_visual_styles();
    void initialize_ui_runtime();
    void create_fonts();
    void register_classes();
    int font_line_height(HFONT f) const;
    COLORREF get_accent_color() const;
    void apply_modern_chrome(HWND hwnd) const;
    void fill_rounded_rectangle(HDC hdc, const RECT* rc, int radius, COLORREF fill, COLORREF border) const;
    void paint_utm_zone_bar(HWND hwnd, HDC hdc) const;
    void draw_convert_button(LPDRAWITEMSTRUCT dis) const;
    void draw_copy_button(LPDRAWITEMSTRUCT dis) const;
    bool parse_coordinate(HWND hEdit, double* out) const;
    void format_meters(double v, wchar_t* buf, size_t n) const;
    void format_geographic(double lat, double lon, wchar_t* buf, size_t n) const;
    HWND create_static_label(HWND parent, const wchar_t* text, int x, int y, int w, int h,
                             int id, HFONT font, DWORD extraStyle) const;
    HWND create_copy_button(HWND parent, int x, int y, int w, int h, int id);
    void create_controls(HWND hwnd);
    void layout_map_panel(HWND hwnd);
    void run_conversion(HWND hwnd);
    void copy_to_clipboard(HWND hwnd, const wchar_t* text) const;
    void open_bkg_verification() const;
    void show_about(HWND owner) const;
    HMENU create_application_menu() const;
};

Application::Application(HINSTANCE hInst) : hinst_(hInst), converter_() {}

void Application::layout_map_panel(HWND hwnd)
{
    if (!map_created_) return;
    RECT map = layout_.map_rect();
    map_view_.move(map.left, map.top, map.right - map.left, map.bottom - map.top);

    HWND hReset = GetDlgItem(hwnd, IDC_MAP_RESET);
    if (hReset) {
        RECT btn = layout_.map_reset_button_rect(map);
        SetWindowPos(hReset, HWND_TOP, btn.left, btn.top,
                     btn.right - btn.left, btn.bottom - btn.top, SWP_NOACTIVATE);
    }
}

void Application::copy_to_clipboard(HWND hwnd, const wchar_t* text) const
{
    if (!text || !text[0]) return;
    if (!OpenClipboard(hwnd)) return;
    EmptyClipboard();
    size_t bytes = (wcslen(text) + 1) * sizeof(wchar_t);
    HGLOBAL h = GlobalAlloc(GMEM_MOVEABLE, bytes);
    if (h) {
        void* p = GlobalLock(h);
        if (p) {
            std::memcpy(p, text, bytes);
            GlobalUnlock(h);
            SetClipboardData(CF_UNICODETEXT, h);
        }
    }
    CloseClipboard();
}

BOOL CALLBACK Application::reset_copy_labels_callback(HWND child, LPARAM lp)
{
    (void)lp;
    int id = GetDlgCtrlID(child);
    if (id >= IDC_CP_BASE && id < IDC_CP_BASE + CP_COUNT)
        SetWindowTextW(child, L"Copy");
    return TRUE;
}

int Application::font_line_height(HFONT f) const
{
    HDC dc = GetDC(nullptr);
    HFONT o = static_cast<HFONT>(SelectObject(dc, f));
    TEXTMETRICW tm;
    GetTextMetricsW(dc, &tm);
    SelectObject(dc, o);
    ReleaseDC(nullptr, dc);
    return tm.tmHeight;
}

COLORREF Application::get_accent_color() const
{
    DWORD c = 0;
    BOOL blend = FALSE;
    if (SUCCEEDED(DwmGetColorizationColor(&c, &blend)))
        return RGB((c >> 16) & 0xFF, (c >> 8) & 0xFF, c & 0xFF);
    return CLR_BTN_DEF;
}

void Application::activate_visual_styles()
{
    ACTCTXW act{};
    act.cbSize = sizeof(act);
    act.dwFlags = ACTCTX_FLAG_RESOURCE_NAME_VALID | ACTCTX_FLAG_HMODULE_VALID;
    act.lpResourceName = MAKEINTRESOURCEW(1);
    act.hModule = hinst_;
    activation_context_ = CreateActCtxW(&act);
    if (activation_context_ != INVALID_HANDLE_VALUE)
        ActivateActCtx(activation_context_, &activation_context_cookie_);
}

void Application::initialize_ui_runtime()
{
    INITCOMMONCONTROLSEX icc = { sizeof(icc), ICC_STANDARD_CLASSES | ICC_WIN95_CLASSES };
    InitCommonControlsEx(&icc);

    HDC hdc = GetDC(nullptr);
    if (hdc) {
        screen_dpi_ = static_cast<UINT>(GetDeviceCaps(hdc, LOGPIXELSY));
        ReleaseDC(nullptr, hdc);
    }
    if (screen_dpi_ < 96) screen_dpi_ = 96;
    layout_ = Layout(static_cast<int>(screen_dpi_));
}

void Application::apply_modern_chrome(HWND hwnd) const
{
    BOOL round = DWMWCP_ROUND;
    DwmSetWindowAttribute(hwnd, DWMWA_WINDOW_CORNER_PREFERENCE, &round, sizeof(round));
}

void Application::fill_rounded_rectangle(HDC hdc, const RECT* rc, int radius, COLORREF fill, COLORREF border) const
{
    HBRUSH br = CreateSolidBrush(fill);
    HPEN pen = CreatePen(PS_SOLID, 1, border);
    HBRUSH oldBr = static_cast<HBRUSH>(SelectObject(hdc, br));
    HPEN oldPen = static_cast<HPEN>(SelectObject(hdc, pen));
    RoundRect(hdc, rc->left, rc->top, rc->right, rc->bottom, radius, radius);
    SelectObject(hdc, oldBr);
    SelectObject(hdc, oldPen);
    DeleteObject(br);
    DeleteObject(pen);
}

void Application::paint_utm_zone_bar(HWND hwnd, HDC hdc) const
{
    RECT rc;
    GetClientRect(hwnd, &rc);
    FillRect(hdc, &rc, static_cast<HBRUSH>(GetStockObject(WHITE_BRUSH)));

    const int n = ZONE_COUNT;
    const COLORREF accent = get_accent_color();
    const int segW = (rc.right - rc.left) / n;
    const int gap = layout_.dp(cfg::zone_bar_gap);

    SetBkMode(hdc, TRANSPARENT);
    for (int i = 0; i < n; i++) {
        RECT seg = { rc.left + i * segW + gap, rc.top + 1,
                     rc.left + (i + 1) * segW - gap, rc.bottom - 1 };
        if (i == n - 1) seg.right = rc.right - gap;

        BOOL sel = (i == selected_zone_index_);
        BOOL hov = (i == hovered_zone_index_);
        COLORREF bg = sel ? CLR_SEL_BG : (hov ? RGB(243, 248, 255) : RGB(251, 251, 251));
        COLORREF border = sel ? accent : CLR_BORDER;
        fill_rounded_rectangle(hdc, &seg, layout_.dp(cfg::corner_radius_small), bg, border);

        int split = seg.top + (seg.bottom - seg.top) * 58 / 100;
        RECT topRc = seg; topRc.top += layout_.dp(2); topRc.bottom = split;
        RECT botRc = seg; botRc.top = split; botRc.bottom -= layout_.dp(2);

        SetTextColor(hdc, sel ? accent : CLR_TEXT);
        HFONT oldF = static_cast<HFONT>(SelectObject(hdc, ui_font_bold_));
        DrawTextW(hdc, ZONE_LABELS[i], -1, &topRc,
                  DT_CENTER | DT_VCENTER | DT_SINGLELINE);

        SelectObject(hdc, ui_font_small_);
        SetTextColor(hdc, ZONE_CC_CLR[i]);
        DrawTextW(hdc, ZONE_CC[i], -1, &botRc,
                  DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        SelectObject(hdc, oldF);
    }

    if (GetFocus() == hwnd) {
        RECT focusRc = rc;
        InflateRect(&focusRc, -1, -1);
        HPEN focusPen = CreatePen(PS_DOT, 1, get_accent_color());
        HPEN oldPen = static_cast<HPEN>(SelectObject(hdc, focusPen));
        HBRUSH oldBr = static_cast<HBRUSH>(SelectObject(hdc, GetStockObject(HOLLOW_BRUSH)));
        Rectangle(hdc, focusRc.left, focusRc.top, focusRc.right, focusRc.bottom);
        SelectObject(hdc, oldPen);
        SelectObject(hdc, oldBr);
        DeleteObject(focusPen);
    }
}

bool Application::parse_coordinate(HWND hEdit, double* out) const
{
    wchar_t buf[64];
    int len = GetWindowTextW(hEdit, buf, 64);
    wchar_t clean[64]; int j = 0;
    for (int i = 0; i < len && j < 63; i++) {
        wchar_t c = buf[i];
        if (c == L' ' || c == L'\t') continue;
        if (c == L',') c = L'.';
        clean[j++] = c;
    }
    clean[j] = 0;
    if (j == 0) return false;
    wchar_t* end = nullptr;
    double v = wcstod(clean, &end);
    if (end == clean || (end && *end != 0)) return false;
    *out = v;
    return true;
}

void Application::format_meters(double v, wchar_t* buf, size_t n) const
{
    swprintf(buf, n, L"%.3f m", v);
    for (wchar_t* p = buf; *p; p++) if (*p == L'.') *p = L',';
}

void Application::format_geographic(double lat, double lon, wchar_t* buf, size_t n) const
{
    swprintf(buf, n, L"%.6f\u00b0N, %.6f\u00b0E", lat, lon);
    for (wchar_t* p = buf; *p; p++) if (*p == L'.') *p = L',';
}

HWND Application::create_static_label(HWND parent, const wchar_t* text, int x, int y, int w, int h,
                         int id, HFONT font, DWORD extraStyle) const
{
    HWND label_window = CreateWindowExW(0, L"STATIC", text,
                              WS_CHILD | WS_VISIBLE | SS_LEFT | extraStyle,
                              layout_.dp(x), layout_.dp(y), layout_.dp(w), layout_.dp(h), parent, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
                              reinterpret_cast<HINSTANCE>(GetWindowLongPtrW(parent, GWLP_HINSTANCE)), nullptr);
    SendMessageW(label_window, WM_SETFONT, reinterpret_cast<WPARAM>(font ? font : ui_font_), TRUE);
    return label_window;
}

HWND Application::create_copy_button(HWND parent, int x, int y, int w, int h, int id)
{
    HWND button_window = CreateWindowExW(0, WC_BUTTONW, L"Copy",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW,
        layout_.dp(x), layout_.dp(y), layout_.dp(w), layout_.dp(h), parent, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
        reinterpret_cast<HINSTANCE>(GetWindowLongPtrW(parent, GWLP_HINSTANCE)), nullptr);
    SendMessageW(button_window, WM_SETFONT, reinterpret_cast<WPARAM>(ui_font_), TRUE);
    old_copy_button_procedure_ = reinterpret_cast<WNDPROC>(SetWindowLongPtrW(button_window, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(copy_button_subclass_procedure)));
    return button_window;
}

void Application::draw_convert_button(LPDRAWITEMSTRUCT dis) const
{
    RECT rc = dis->rcItem;
    HDC hdc = dis->hDC;
    BOOL pressed = (dis->itemState & ODS_SELECTED) != 0;
    COLORREF accent = get_accent_color();
    COLORREF bg = pressed ? CLR_BTN_PRESS : (convert_button_hover_ ? CLR_BTN_HOVER : accent);

    fill_rounded_rectangle(hdc, &rc, layout_.dp(cfg::corner_radius_small), bg, bg);

    wchar_t text[32];
    GetWindowTextW(dis->hwndItem, text, 32);
    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, RGB(255, 255, 255));
    HFONT oldF = static_cast<HFONT>(SelectObject(hdc, ui_font_));
    DrawTextW(hdc, text, -1, &rc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    SelectObject(hdc, oldF);

    if ((dis->itemState & ODS_FOCUS) != 0) {
        RECT fr = rc;
        InflateRect(&fr, -layout_.dp(3), -layout_.dp(3));
        DrawFocusRect(hdc, &fr);
    }
}

void Application::draw_copy_button(LPDRAWITEMSTRUCT dis) const
{
    RECT rc = dis->rcItem;
    HDC hdc = dis->hDC;
    int id = static_cast<int>(dis->CtlID);
    BOOL pressed = (dis->itemState & ODS_SELECTED) != 0;
    BOOL hover = (copy_button_hover_ == id);
    COLORREF accent = get_accent_color();

    COLORREF bg, border, txt;
    if (pressed) {
        bg = CLR_SEL_BG; border = accent; txt = accent;
    } else if (hover) {
        bg = RGB(243, 248, 255); border = accent; txt = accent;
    } else {
        bg = RGB(251, 251, 251); border = CLR_BORDER; txt = CLR_TEXT;
    }

    HRGN clip = CreateRoundRectRgn(rc.left, rc.top, rc.right + 1, rc.bottom + 1, layout_.dp(6), layout_.dp(6));
    SelectClipRgn(hdc, clip);
    HBRUSH bgbr = CreateSolidBrush(GetSysColor(COLOR_WINDOW));
    FillRect(hdc, &rc, bgbr);
    DeleteObject(bgbr);
    SelectClipRgn(hdc, nullptr);
    DeleteObject(clip);

    fill_rounded_rectangle(hdc, &rc, layout_.dp(6), bg, border);

    wchar_t text[24];
    GetWindowTextW(dis->hwndItem, text, 24);
    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, txt);
    HFONT oldF = static_cast<HFONT>(SelectObject(hdc, ui_font_));
    DrawTextW(hdc, text, -1, &rc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    SelectObject(hdc, oldF);
}

void Application::open_bkg_verification() const
{
    ShellExecuteW(nullptr, L"open", BKG_VERIFY_URL, nullptr, nullptr, SW_SHOWNORMAL);
}

void Application::show_about(HWND owner) const
{
    const wchar_t* text =
        L"UTM Coordinate Converter\n"
        L"Version 1.1  |  July 2026\n"
        L"\n"
        L"Author: Mateusz Majewski\n"
        L"\n"
        L"Converts UTM coordinates to:\n"
        L"  \u2022 Gauss-Kr\u00fcger (DHDN, Bessel, Potsdam)\n"
        L"  \u2022 Gauss-Kr\u00fcger (ETRS89, GRS80)\n"
        L"  \u2022 Geographic coordinates (DHDN and ETRS89/WGS84)\n"
        L"\n"
        L"Input datum:\n"
        L"  ETRS89 / UTM (EPSG 258xx)\n"
        L"    German survey, cadastre, official GIS.\n"
        L"  GPS WGS84 / UTM (EPSG 326xx)\n"
        L"    Phone GPS, consumer maps (ITRF\u2192ETRS89 applied).\n"
        L"\n"
        L"UTM zones 31N\u201335N (Germany and Poland).\n"
        L"DHDN conversion uses the official BeTA2007 NTv2 grid.\n"
        L"\n"
        L"Verify results online (BKG, BeTA2007):\n"
        L"  About \u2192 Verify at BKG\u2026\n"
        L"  https://gdz.bkg.bund.de/koordinatentransformation";
    MessageBoxW(owner, text, L"About UTM Coordinate Converter",
                MB_OK | MB_ICONINFORMATION | MB_TOPMOST);
}

HMENU Application::create_application_menu() const
{
    HMENU root = CreateMenu();
    HMENU about = CreatePopupMenu();
    if (!root || !about) return root;
    AppendMenuW(about, MF_STRING, IDM_ABOUT, L"&About\u2026");
    AppendMenuW(about, MF_STRING, IDM_VERIFY_BKG, L"&Verify at BKG\u2026");
    AppendMenuW(root, MF_POPUP, reinterpret_cast<UINT_PTR>(about), L"&About");
    return root;
}

static wchar_t utm_band_letter(double lat_deg)
{
    static const wchar_t bands[] = L"CDEFGHJKLMNPQRSTUVWX";
    if (lat_deg < -80.0 || lat_deg > 84.0) return L'?';
    int idx = static_cast<int>(std::floor((lat_deg + 80.0) / 8.0));
    if (idx < 0) idx = 0;
    if (idx > 19) idx = 19;
    return bands[idx];
}
void Application::run_conversion(HWND hwnd)
{
    HWND hEast  = GetDlgItem(hwnd, IDC_EAST);
    HWND hNorth = GetDlgItem(hwnd, IDC_NORTH);

    SetWindowTextW(GetDlgItem(hwnd, IDC_ERR), L"");
    InvalidateRect(hwnd, &error_message_box_, FALSE);
    SetWindowTextW(GetDlgItem(hwnd, IDC_RUTM), L"-");
    SetWindowTextW(GetDlgItem(hwnd, IDC_RZONE), L"-");
    SetWindowTextW(GetDlgItem(hwnd, IDC_RR), L"-");
    SetWindowTextW(GetDlgItem(hwnd, IDC_RH), L"-");
    SetWindowTextW(GetDlgItem(hwnd, IDC_RZONE_E), L"-");
    SetWindowTextW(GetDlgItem(hwnd, IDC_RR_E), L"-");
    SetWindowTextW(GetDlgItem(hwnd, IDC_RH_E), L"-");
    SetWindowTextW(GetDlgItem(hwnd, IDC_RWGS), L"-");
    SetWindowTextW(GetDlgItem(hwnd, IDC_RDHDN), L"-");
    for (int i = 0; i < CP_COUNT; i++) clipboard_text_[i][0] = 0;

    double east, north;
    if (!parse_coordinate(hEast, &east)) {
        SetWindowTextW(GetDlgItem(hwnd, IDC_ERR), L"Invalid X (Easting) value.");
        InvalidateRect(hwnd, &error_message_box_, FALSE);
        SetFocus(hEast);
        return;
    }
    if (!parse_coordinate(hNorth, &north)) {
        SetWindowTextW(GetDlgItem(hwnd, IDC_ERR), L"Invalid Y (Northing) value.");
        InvalidateRect(hwnd, &error_message_box_, FALSE);
        SetFocus(hNorth);
        return;
    }

    int zone = 31 + selected_zone_index_;
    bool etrs_in = SendDlgItemMessageW(hwnd, IDC_DATUM_GPS, BM_GETCHECK, 0, 0) != BST_CHECKED;

    std::optional<geodesy::ConvResult> opt = converter_.convert(zone, east, north, etrs_in);
    if (!opt) {
        SetWindowTextW(GetDlgItem(hwnd, IDC_ERR), L"Conversion error.");
        InvalidateRect(hwnd, &error_message_box_, FALSE);
        return;
    }
    const geodesy::ConvResult& r = *opt;

    wchar_t buf[128];
    wchar_t band = utm_band_letter(r.lat_etrs);

    swprintf(buf, 128, L"%dN (band: %d%lc)", zone, zone, static_cast<wint_t>(band));
    SetWindowTextW(GetDlgItem(hwnd, IDC_RUTM), buf);
    swprintf(clipboard_text_[CP_UTM_IDX], 80, L"%dN", zone);

    if (r.dhdn_in_grid) {
        swprintf(buf, 128, L"GK%d (\u03bb\u2080 = %d\u00b0E)", r.gk_zone, r.gk_zone * 3);
        SetWindowTextW(GetDlgItem(hwnd, IDC_RZONE), buf);
        swprintf(clipboard_text_[CP_ZONE_IDX], 80, L"%d", r.gk_zone);

        format_meters(r.rechtswert, buf, 128);
        SetWindowTextW(GetDlgItem(hwnd, IDC_RR), buf);
        swprintf(clipboard_text_[CP_R_IDX], 80, L"%.3f", r.rechtswert);

        format_meters(r.hochwert, buf, 128);
        SetWindowTextW(GetDlgItem(hwnd, IDC_RH), buf);
        swprintf(clipboard_text_[CP_H_IDX], 80, L"%.3f", r.hochwert);
    } else {
        SetWindowTextW(GetDlgItem(hwnd, IDC_RZONE), L"n/a (outside DE)");
        SetWindowTextW(GetDlgItem(hwnd, IDC_RR), L"n/a (outside DE)");
        SetWindowTextW(GetDlgItem(hwnd, IDC_RH), L"n/a (outside DE)");
    }

    swprintf(buf, 128, L"GK%d (\u03bb\u2080 = %d\u00b0E)", r.gk_zone_etrs, r.gk_zone_etrs * 3);
    SetWindowTextW(GetDlgItem(hwnd, IDC_RZONE_E), buf);
    swprintf(clipboard_text_[CP_ZONE_E_IDX], 80, L"%d", r.gk_zone_etrs);

    format_meters(r.rechtswert_etrs, buf, 128);
    SetWindowTextW(GetDlgItem(hwnd, IDC_RR_E), buf);
    swprintf(clipboard_text_[CP_R_E_IDX], 80, L"%.3f", r.rechtswert_etrs);

    format_meters(r.hochwert_etrs, buf, 128);
    SetWindowTextW(GetDlgItem(hwnd, IDC_RH_E), buf);
    swprintf(clipboard_text_[CP_H_E_IDX], 80, L"%.3f", r.hochwert_etrs);

    if (etrs_in) {
        if (geographic_coordinate_label_)
            SetWindowTextW(geographic_coordinate_label_, L"Lat/Lon (ETRS89):");
        format_geographic(r.lat_etrs, r.lon_etrs, buf, 128);
        swprintf(clipboard_text_[CP_WGS_IDX], 80, L"%.6f, %.6f", r.lat_etrs, r.lon_etrs);
    } else {
        if (geographic_coordinate_label_)
            SetWindowTextW(geographic_coordinate_label_, L"Lat/Lon (WGS84):");
        format_geographic(r.lat_wgs, r.lon_wgs, buf, 128);
        swprintf(clipboard_text_[CP_WGS_IDX], 80, L"%.6f, %.6f", r.lat_wgs, r.lon_wgs);
    }
    SetWindowTextW(GetDlgItem(hwnd, IDC_RWGS), buf);

    if (r.dhdn_in_grid) {
        format_geographic(r.lat_dhdn, r.lon_dhdn, buf, 128);
        SetWindowTextW(GetDlgItem(hwnd, IDC_RDHDN), buf);
        swprintf(clipboard_text_[CP_DHDN_IDX], 80, L"%.6f, %.6f", r.lat_dhdn, r.lon_dhdn);
    } else {
        SetWindowTextW(GetDlgItem(hwnd, IDC_RDHDN), L"n/a (outside DE)");
    }

    double map_lat = etrs_in ? r.lat_etrs : r.lat_wgs;
    double map_lon = etrs_in ? r.lon_etrs : r.lon_wgs;
    map_view_.set_location(map_lat, map_lon, cfg::map_result_zoom);
}

void Application::create_controls(HWND hwnd)
{
    using namespace cfg;

    const int edit_h = font_line_height(ui_font_) + layout_.dp(4);
    const FormLayout f = layout_.form(edit_h);

    coordinate_input_field_boxes_[0] = f.east_field_box;
    coordinate_input_field_boxes_[1] = f.north_field_box;
    error_message_box_ = f.error_box;

    const int pad = form_margin_left;
    const int lw = label_width;
    const int fh = field_height;

    create_static_label(hwnd, L"UTM \u2192 Gauss-Kr\u00fcger  + Geographic (DHDN, ETRS89)",
        pad, f.y_title, f.content_width, title_height, -1, ui_font_title_, SS_CENTERIMAGE);

    create_static_label(hwnd, L"UTM zone:", pad, f.y_zone, lw, fh, -1, ui_font_, SS_CENTERIMAGE);
    CreateWindowExW(0, kZoneBarWindowClass, nullptr, WS_CHILD | WS_VISIBLE | WS_TABSTOP,
        layout_.dp(f.field_x), layout_.dp(f.y_zone - 4),
        layout_.dp(f.content_width - lw - label_field_gap), layout_.dp(fh + 8),
        hwnd, reinterpret_cast<HMENU>(IDC_ZONE_BAR), hinst_, this);

    const int box_l = f.east_field_box.left;
    const int box_w = f.east_field_box.right - f.east_field_box.left;
    const int box_h = f.east_field_box.bottom - f.east_field_box.top;

    create_static_label(hwnd, L"X (Easting) [m]:", pad, f.y_east, lw, fh, -1, ui_font_, SS_CENTERIMAGE);
    HWND hEast = CreateWindowExW(0, WC_EDITW, nullptr, WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL,
        box_l + layout_.dp(2), f.east_field_box.top + (box_h - edit_h) / 2,
        box_w - layout_.dp(4), edit_h, hwnd, reinterpret_cast<HMENU>(IDC_EAST), hinst_, nullptr);
    SendMessageW(hEast, WM_SETFONT, reinterpret_cast<WPARAM>(ui_font_), TRUE);
    SendMessageW(hEast, EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN, MAKELONG(layout_.dp(8), layout_.dp(8)));
    old_edit_procedure_ = reinterpret_cast<WNDPROC>(
        SetWindowLongPtrW(hEast, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(edit_subclass_procedure)));

    create_static_label(hwnd, L"Y (Northing) [m]:", pad, f.y_north, lw, fh, -1, ui_font_, SS_CENTERIMAGE);
    HWND hNorth = CreateWindowExW(0, WC_EDITW, nullptr, WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL,
        box_l + layout_.dp(2), f.north_field_box.top + (box_h - edit_h) / 2,
        box_w - layout_.dp(4), edit_h, hwnd, reinterpret_cast<HMENU>(IDC_NORTH), hinst_, nullptr);
    SendMessageW(hNorth, WM_SETFONT, reinterpret_cast<WPARAM>(ui_font_), TRUE);
    SendMessageW(hNorth, EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN, MAKELONG(layout_.dp(8), layout_.dp(8)));
    SetWindowLongPtrW(hNorth, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(edit_subclass_procedure));

    HWND hDatumGrp = CreateWindowExW(0, WC_BUTTONW, L"Input datum", WS_CHILD | WS_VISIBLE | BS_GROUPBOX,
        layout_.dp(pad), layout_.dp(f.y_datum), layout_.dp(f.content_width), layout_.dp(datum_group_height),
        hwnd, reinterpret_cast<HMENU>(-1), hinst_, nullptr);
    SendMessageW(hDatumGrp, WM_SETFONT, reinterpret_cast<WPARAM>(ui_font_), TRUE);

    const int rad_x = pad + datum_inner_pad;
    const int rad_w = f.content_width - datum_inner_pad * 2;
    HWND hRadEtrs = CreateWindowExW(0, WC_BUTTONW,
        L"ETRS89 / UTM (EPSG 258xx) - German survey, cadastre, official GIS",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_AUTORADIOBUTTON | WS_GROUP,
        layout_.dp(rad_x), layout_.dp(f.y_datum + datum_radio_y1), layout_.dp(rad_w),
        layout_.dp(datum_radio_height), hwnd, reinterpret_cast<HMENU>(IDC_DATUM_ETRS), hinst_, nullptr);
    HWND hRadGps = CreateWindowExW(0, WC_BUTTONW,
        L"GPS WGS84 / UTM (EPSG 326xx) - phone GPS, consumer maps",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_AUTORADIOBUTTON,
        layout_.dp(rad_x), layout_.dp(f.y_datum + datum_radio_y2), layout_.dp(rad_w),
        layout_.dp(datum_radio_height), hwnd, reinterpret_cast<HMENU>(IDC_DATUM_GPS), hinst_, nullptr);
    SendMessageW(hRadEtrs, WM_SETFONT, reinterpret_cast<WPARAM>(ui_font_), TRUE);
    SendMessageW(hRadGps, WM_SETFONT, reinterpret_cast<WPARAM>(ui_font_), TRUE);
    SendMessageW(hRadEtrs, BM_SETCHECK, BST_CHECKED, 0);

    HWND hBtn = CreateWindowExW(0, WC_BUTTONW, L"Convert", WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW,
        layout_.dp(f.field_x + 2), layout_.dp(f.y_convert), layout_.dp(field_width - 4),
        layout_.dp(convert_button_height), hwnd, reinterpret_cast<HMENU>(IDC_BTN), hinst_, nullptr);
    old_convert_button_procedure_ = reinterpret_cast<WNDPROC>(
        SetWindowLongPtrW(hBtn, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(convert_button_subclass_procedure)));

    create_static_label(hwnd, L"UTM zone:", pad, f.y_utm_result, result_label_width, result_row_height,
        -1, ui_font_, SS_CENTERIMAGE);
    create_static_label(hwnd, L"-", pad + result_label_width + label_field_gap, f.y_utm_result,
        f.value_width, result_row_height, IDC_RUTM, ui_font_bold_, SS_CENTERIMAGE);
    create_copy_button(hwnd, f.copy_x, f.y_utm_result + f.copy_y_offset, copy_button_width, copy_button_height, IDC_CP_UTM);

    HWND hG1 = CreateWindowExW(0, WC_BUTTONW,
        L"Gauss-Kr\u00fcger (DHDN, Bessel, Potsdam) - Germany only",
        WS_CHILD | WS_VISIBLE | BS_GROUPBOX,
        layout_.dp(pad), layout_.dp(f.gk_dhdn_y), layout_.dp(f.content_width), layout_.dp(f.gk_dhdn_h),
        hwnd, reinterpret_cast<HMENU>(-1), hinst_, nullptr);
    SendMessageW(hG1, WM_SETFONT, reinterpret_cast<WPARAM>(ui_font_), TRUE);

    create_static_label(hwnd, L"GK zone:", pad + group_inner_pad, f.gk_dhdn_row, result_label_width,
        result_row_height, -1, ui_font_, SS_CENTERIMAGE);
    create_static_label(hwnd, L"-", f.value_x, f.gk_dhdn_row, f.value_width, result_row_height,
        IDC_RZONE, ui_font_bold_, SS_CENTERIMAGE);
    create_copy_button(hwnd, f.copy_x, f.gk_dhdn_row + f.copy_y_offset, copy_button_width, copy_button_height, IDC_CP_ZONE);
    create_static_label(hwnd, L"R (Rechtswert):", pad + group_inner_pad, f.gk_dhdn_row + result_row_height,
        result_label_width, result_row_height, -1, ui_font_, SS_CENTERIMAGE);
    create_static_label(hwnd, L"-", f.value_x, f.gk_dhdn_row + result_row_height, f.value_width,
        result_row_height, IDC_RR, ui_font_bold_, SS_CENTERIMAGE);
    create_copy_button(hwnd, f.copy_x, f.gk_dhdn_row + result_row_height + f.copy_y_offset,
        copy_button_width, copy_button_height, IDC_CP_R);
    create_static_label(hwnd, L"H (Hochwert):", pad + group_inner_pad, f.gk_dhdn_row + result_row_height * 2,
        result_label_width, result_row_height, -1, ui_font_, SS_CENTERIMAGE);
    create_static_label(hwnd, L"-", f.value_x, f.gk_dhdn_row + result_row_height * 2, f.value_width,
        result_row_height, IDC_RH, ui_font_bold_, SS_CENTERIMAGE);
    create_copy_button(hwnd, f.copy_x, f.gk_dhdn_row + result_row_height * 2 + f.copy_y_offset,
        copy_button_width, copy_button_height, IDC_CP_H);

    HWND hG1e = CreateWindowExW(0, WC_BUTTONW, L"Gauss-Kr\u00fcger (ETRS89, GRS80)",
        WS_CHILD | WS_VISIBLE | BS_GROUPBOX,
        layout_.dp(pad), layout_.dp(f.gk_etrs_y), layout_.dp(f.content_width), layout_.dp(f.gk_etrs_h),
        hwnd, reinterpret_cast<HMENU>(-1), hinst_, nullptr);
    SendMessageW(hG1e, WM_SETFONT, reinterpret_cast<WPARAM>(ui_font_), TRUE);

    create_static_label(hwnd, L"GK zone:", pad + group_inner_pad, f.gk_etrs_row, result_label_width,
        result_row_height, -1, ui_font_, SS_CENTERIMAGE);
    create_static_label(hwnd, L"-", f.value_x, f.gk_etrs_row, f.value_width, result_row_height,
        IDC_RZONE_E, ui_font_bold_, SS_CENTERIMAGE);
    create_copy_button(hwnd, f.copy_x, f.gk_etrs_row + f.copy_y_offset, copy_button_width, copy_button_height, IDC_CP_ZONE_E);
    create_static_label(hwnd, L"R (Rechtswert):", pad + group_inner_pad, f.gk_etrs_row + result_row_height,
        result_label_width, result_row_height, -1, ui_font_, SS_CENTERIMAGE);
    create_static_label(hwnd, L"-", f.value_x, f.gk_etrs_row + result_row_height, f.value_width,
        result_row_height, IDC_RR_E, ui_font_bold_, SS_CENTERIMAGE);
    create_copy_button(hwnd, f.copy_x, f.gk_etrs_row + result_row_height + f.copy_y_offset,
        copy_button_width, copy_button_height, IDC_CP_R_E);
    create_static_label(hwnd, L"H (Hochwert):", pad + group_inner_pad, f.gk_etrs_row + result_row_height * 2,
        result_label_width, result_row_height, -1, ui_font_, SS_CENTERIMAGE);
    create_static_label(hwnd, L"-", f.value_x, f.gk_etrs_row + result_row_height * 2, f.value_width,
        result_row_height, IDC_RH_E, ui_font_bold_, SS_CENTERIMAGE);
    create_copy_button(hwnd, f.copy_x, f.gk_etrs_row + result_row_height * 2 + f.copy_y_offset,
        copy_button_width, copy_button_height, IDC_CP_H_E);

    HWND hG2 = CreateWindowExW(0, WC_BUTTONW, L"Geographic coordinates", WS_CHILD | WS_VISIBLE | BS_GROUPBOX,
        layout_.dp(pad), layout_.dp(f.geo_y), layout_.dp(f.content_width), layout_.dp(f.geo_h),
        hwnd, reinterpret_cast<HMENU>(-1), hinst_, nullptr);
    SendMessageW(hG2, WM_SETFONT, reinterpret_cast<WPARAM>(ui_font_), TRUE);

    create_static_label(hwnd, L"Lat/Lon (DHDN):", pad + group_inner_pad, f.geo_row, result_label_width,
        result_row_height, -1, ui_font_, SS_CENTERIMAGE);
    create_static_label(hwnd, L"-", f.value_x, f.geo_row, f.value_width, result_row_height,
        IDC_RDHDN, ui_font_bold_, SS_CENTERIMAGE);
    create_copy_button(hwnd, f.copy_x, f.geo_row + f.copy_y_offset, copy_button_width, copy_button_height, IDC_CP_DHDN);
    geographic_coordinate_label_ = create_static_label(hwnd, L"Lat/Lon (ETRS89):", pad + group_inner_pad,
        f.geo_row + result_row_height, result_label_width, result_row_height, IDC_LBL_GEO, ui_font_, SS_CENTERIMAGE);
    create_static_label(hwnd, L"-", f.value_x, f.geo_row + result_row_height, f.value_width, result_row_height,
        IDC_RWGS, ui_font_bold_, SS_CENTERIMAGE);
    create_copy_button(hwnd, f.copy_x, f.geo_row + result_row_height + f.copy_y_offset,
        copy_button_width, copy_button_height, IDC_CP_WGS);

    create_static_label(hwnd, L"", pad + error_text_pad, f.y_error + 4,
        f.content_width - error_text_pad * 2, error_box_height - 8,
        IDC_ERR, ui_font_, SS_CENTER | SS_CENTERIMAGE);

    RECT map = layout_.map_rect();
    map_view_.create(hwnd, hinst_, map.left, map.top, map.right - map.left, map.bottom - map.top);
    map_created_ = true;

    RECT btn = layout_.map_reset_button_rect(map);
    HWND hMapReset = CreateWindowExW(0, WC_BUTTONW, L"Reset map",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP,
        btn.left, btn.top, btn.right - btn.left, btn.bottom - btn.top,
        hwnd, reinterpret_cast<HMENU>(IDC_MAP_RESET), hinst_, nullptr);
    SendMessageW(hMapReset, WM_SETFONT, reinterpret_cast<WPARAM>(ui_font_), TRUE);
    SetWindowPos(hMapReset, HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);

    apply_modern_chrome(hwnd);
}
LRESULT Application::handle_zone_bar_message(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_GETDLGCODE:
        return DLGC_WANTARROWS | DLGC_WANTTAB | DLGC_WANTCHARS;
    case WM_SETFOCUS:
    case WM_KILLFOCUS:
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
    case WM_KEYDOWN: {
        if (wp == VK_LEFT || wp == VK_RIGHT) {
            int delta = (wp == VK_RIGHT) ? 1 : -1;
            int sel = selected_zone_index_ + delta;
            if (sel < 0) sel = 0;
            if (sel >= ZONE_COUNT) sel = ZONE_COUNT - 1;
            if (sel != selected_zone_index_) {
                selected_zone_index_ = sel;
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            return 0;
        }
        break;
    }
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);
        paint_utm_zone_bar(hwnd, hdc);
        EndPaint(hwnd, &ps);
        return 0;
    }
    case WM_ERASEBKGND:
        return 1;
    case WM_MOUSEMOVE: {
        int x = GET_X_LPARAM(lp);
        RECT rc; GetClientRect(hwnd, &rc);
        int segW = (rc.right - rc.left) / ZONE_COUNT;
        if (segW < 1) segW = 1;
        int hover = x / segW;
        if (hover > ZONE_COUNT - 1) hover = ZONE_COUNT - 1;
        if (hover != hovered_zone_index_) {
            hovered_zone_index_ = hover;
            InvalidateRect(hwnd, nullptr, FALSE);
        }
        TRACKMOUSEEVENT tme = { sizeof(tme), TME_LEAVE, hwnd, 0 };
        TrackMouseEvent(&tme);
        return 0;
    }
    case WM_MOUSELEAVE:
        hovered_zone_index_ = -1;
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
    case WM_LBUTTONDOWN: {
        int x = GET_X_LPARAM(lp);
        RECT rc; GetClientRect(hwnd, &rc);
        int segW = (rc.right - rc.left) / ZONE_COUNT;
        if (segW < 1) segW = 1;
        int sel = x / segW;
        if (sel > ZONE_COUNT - 1) sel = ZONE_COUNT - 1;
        selected_zone_index_ = sel;
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
    }
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

LRESULT Application::handle_copy_button_subclass(HWND button, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message == WM_MOUSEMOVE) {
        int id = GetDlgCtrlID(button);
        if (copy_button_hover_ != id) {
            copy_button_hover_ = id;
            InvalidateRect(button, nullptr, FALSE);
        }
        TRACKMOUSEEVENT track_mouse = { sizeof(track_mouse), TME_LEAVE, button, 0 };
        TrackMouseEvent(&track_mouse);
    } else if (message == WM_MOUSELEAVE) {
        copy_button_hover_ = -1;
        InvalidateRect(button, nullptr, FALSE);
    }
    return CallWindowProcW(old_copy_button_procedure_, button, message, wparam, lparam);
}

LRESULT Application::handle_convert_button_subclass(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    if (msg == WM_MOUSEMOVE) {
        if (!convert_button_hover_) {
            convert_button_hover_ = 1;
            InvalidateRect(hwnd, nullptr, FALSE);
            TRACKMOUSEEVENT tme = { sizeof(tme), TME_LEAVE, hwnd, 0 };
            TrackMouseEvent(&tme);
        }
    } else if (msg == WM_MOUSELEAVE) {
        convert_button_hover_ = 0;
        InvalidateRect(hwnd, nullptr, FALSE);
    }
    return CallWindowProcW(old_convert_button_procedure_, hwnd, msg, wp, lp);
}

LRESULT CALLBACK Application::edit_subclass_procedure(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    Application* app = from_hwnd(GetParent(hwnd));
    if (app) return app->handle_edit_subclass(hwnd, msg, wp, lp);
    return DefWindowProcW(hwnd, msg, wp, lp);
}

LRESULT Application::handle_edit_subclass(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    if (msg == WM_KEYDOWN && wp == 'A' && (GetKeyState(VK_CONTROL) & 0x8000)) {
        SendMessageW(hwnd, EM_SETSEL, 0, -1);
        return 0;
    }
    return CallWindowProcW(old_edit_procedure_, hwnd, msg, wp, lp);
}

LRESULT Application::handle_message(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_CREATE:
        create_controls(hwnd);
        return 0;
    case WM_DRAWITEM: {
        LPDRAWITEMSTRUCT dis = reinterpret_cast<LPDRAWITEMSTRUCT>(lp);
        if (dis->CtlID == IDC_BTN) {
            draw_convert_button(dis);
            return TRUE;
        }
        if (static_cast<int>(dis->CtlID) >= IDC_CP_BASE && static_cast<int>(dis->CtlID) < IDC_CP_BASE + CP_COUNT) {
            draw_copy_button(dis);
            return TRUE;
        }
        break;
    }
    case WM_CTLCOLOREDIT: {
        HDC hdc = reinterpret_cast<HDC>(wp);
        SetBkColor(hdc, RGB(255, 255, 255));
        SetTextColor(hdc, CLR_TEXT);
        return reinterpret_cast<LRESULT>(GetStockObject(WHITE_BRUSH));
    }
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);
        HWND hFocus = GetFocus();
        COLORREF accent = get_accent_color();
        int ids[2] = { IDC_EAST, IDC_NORTH };
        for (int i = 0; i < 2; i++) {
            HWND hc = GetDlgItem(hwnd, ids[i]);
            COLORREF border = (hc && hc == hFocus) ? accent : CLR_BORDER;
            fill_rounded_rectangle(hdc, &coordinate_input_field_boxes_[i], layout_.dp(cfg::corner_radius), RGB(255, 255, 255), border);
        }
        {
            wchar_t errText[128];
            GetWindowTextW(GetDlgItem(hwnd, IDC_ERR), errText, 128);
            COLORREF errBorder = errText[0] ? RGB(196, 43, 28) : CLR_BORDER;
            fill_rounded_rectangle(hdc, &error_message_box_, layout_.dp(cfg::corner_radius), RGB(255, 255, 255), errBorder);
        }
        {
            RECT rc{};
            GetClientRect(hwnd, &rc);
            int sep_x = layout_.separator_x();
            HPEN pen = CreatePen(PS_SOLID, layout_.dp(cfg::separator_width), CLR_BORDER);
            HPEN old_pen = static_cast<HPEN>(SelectObject(hdc, pen));
            MoveToEx(hdc, sep_x, 0, nullptr);
            LineTo(hdc, sep_x, rc.bottom);
            SelectObject(hdc, old_pen);
            DeleteObject(pen);
        }
        EndPaint(hwnd, &ps);
        return 0;
    }
    case WM_CTLCOLORSTATIC: {
        HWND hCtl = reinterpret_cast<HWND>(lp);
        HDC hdc = reinterpret_cast<HDC>(wp);
        int id = GetDlgCtrlID(hCtl);
        SetBkMode(hdc, TRANSPARENT);
        if (id == IDC_ERR) {
            SetTextColor(hdc, RGB(196, 43, 28));
            return reinterpret_cast<LRESULT>(GetStockObject(HOLLOW_BRUSH));
        }
        SetTextColor(hdc, GetSysColor(COLOR_WINDOWTEXT));
        return reinterpret_cast<LRESULT>(GetSysColorBrush(COLOR_WINDOW));
    }
    case WM_COMMAND: {
        int cid = LOWORD(wp);
        if (cid == IDM_ABOUT) {
            show_about(hwnd);
            return 0;
        }
        if (cid == IDM_VERIFY_BKG) {
            open_bkg_verification();
            return 0;
        }
        if (cid == IDC_BTN && HIWORD(wp) == BN_CLICKED) {
            run_conversion(hwnd);
            return 0;
        }
        if (cid == IDC_MAP_RESET && HIWORD(wp) == BN_CLICKED) {
            map_view_.reset_view();
            return 0;
        }
        if ((cid == IDC_DATUM_ETRS || cid == IDC_DATUM_GPS) && HIWORD(wp) == BN_CLICKED) {
            if (geographic_coordinate_label_) {
                if (cid == IDC_DATUM_ETRS)
                    SetWindowTextW(geographic_coordinate_label_, L"Lat/Lon (ETRS89):");
                else
                    SetWindowTextW(geographic_coordinate_label_, L"Lat/Lon (WGS84):");
            }
            return 0;
        }
        if (cid >= IDC_CP_BASE && cid < IDC_CP_BASE + CP_COUNT && HIWORD(wp) == BN_CLICKED) {
            int idx = cid - IDC_CP_BASE;
            if (clipboard_text_[idx][0]) {
                copy_to_clipboard(hwnd, clipboard_text_[idx]);
                EnumChildWindows(hwnd, reset_copy_labels_callback, 0);
                SetWindowTextW(reinterpret_cast<HWND>(lp), L"Copied");
                SetTimer(hwnd, 1, 1100, nullptr);
            }
            return 0;
        }
        if ((cid == IDC_EAST || cid == IDC_NORTH) &&
            (HIWORD(wp) == EN_SETFOCUS || HIWORD(wp) == EN_KILLFOCUS)) {
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }
        break;
    }
    case WM_TIMER:
        if (wp == 1) {
            KillTimer(hwnd, 1);
            EnumChildWindows(hwnd, reset_copy_labels_callback, 0);
            return 0;
        }
        break;
    case WM_KEYDOWN:
        if (wp == VK_RETURN) {
            run_conversion(hwnd);
            return 0;
        }
        break;
    case WM_SIZE:
        if (wp != SIZE_MINIMIZED)
            layout_map_panel(hwnd);
        return 0;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

LRESULT CALLBACK Application::zone_bar_window_procedure(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    if (msg == WM_NCCREATE) {
        auto* cs = reinterpret_cast<LPCREATESTRUCTW>(lp);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(cs->lpCreateParams));
        return TRUE;
    }
    Application* app = from_hwnd(hwnd);
    if (!app) return DefWindowProcW(hwnd, msg, wp, lp);
    return app->handle_zone_bar_message(hwnd, msg, wp, lp);
}

LRESULT CALLBACK Application::copy_button_subclass_procedure(HWND button, UINT message, WPARAM wparam, LPARAM lparam)
{
    HWND parent = GetParent(button);
    Application* app = from_hwnd(parent);
    if (!app) return DefWindowProcW(button, message, wparam, lparam);
    return app->handle_copy_button_subclass(button, message, wparam, lparam);
}

LRESULT CALLBACK Application::convert_button_subclass_procedure(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    HWND parent = GetParent(hwnd);
    Application* app = from_hwnd(parent);
    if (!app) return DefWindowProcW(hwnd, msg, wp, lp);
    return app->handle_convert_button_subclass(hwnd, msg, wp, lp);
}

LRESULT CALLBACK Application::application_window_procedure(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    if (msg == WM_NCCREATE) {
        auto* cs = reinterpret_cast<LPCREATESTRUCTW>(lp);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(cs->lpCreateParams));
        return TRUE;
    }
    Application* app = from_hwnd(hwnd);
    if (!app) return DefWindowProcW(hwnd, msg, wp, lp);
    return app->handle_message(hwnd, msg, wp, lp);
}

void Application::create_fonts()
{
    int hBase  = -MulDiv(cfg::font_size_body, screen_dpi_, 96);
    int hTitle = -MulDiv(cfg::font_size_title, screen_dpi_, 96);
    ui_font_ = CreateFontW(hBase, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET,
                         OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                         DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI Variable");
    if (!ui_font_)
        ui_font_ = CreateFontW(hBase, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET,
                             OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                             DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI");
    ui_font_bold_ = CreateFontW(hBase, 0, 0, 0, FW_SEMIBOLD, 0, 0, 0, DEFAULT_CHARSET,
                         OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                         DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI Variable");
    if (!ui_font_bold_)
        ui_font_bold_ = CreateFontW(hBase, 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET,
                             OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                             DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI");
    ui_font_title_ = CreateFontW(hTitle, 0, 0, 0, FW_SEMIBOLD, 0, 0, 0, DEFAULT_CHARSET,
                         OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                         DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI Variable");
    if (!ui_font_title_)
        ui_font_title_ = CreateFontW(hTitle, 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET,
                             OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                             DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI");
    int hSmall = -MulDiv(cfg::font_size_small, screen_dpi_, 96);
    ui_font_small_ = CreateFontW(hSmall, 0, 0, 0, FW_SEMIBOLD, 0, 0, 0, DEFAULT_CHARSET,
                         OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                         DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI");
}

void Application::register_classes()
{
    WNDCLASSW wcZone{};
    wcZone.lpfnWndProc = zone_bar_window_procedure;
    wcZone.hInstance = hinst_;
    wcZone.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wcZone.hbrBackground = static_cast<HBRUSH>(GetStockObject(WHITE_BRUSH));
    wcZone.lpszClassName = kZoneBarWindowClass;
    RegisterClassW(&wcZone);

    WNDCLASSW wc{};
    wc.lpfnWndProc = application_window_procedure;
    wc.hInstance = hinst_;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
    wc.lpszClassName = kMainWindowClass;
    wc.hIcon = LoadIconW(hinst_, MAKEINTRESOURCEW(IDI_APP));
    RegisterClassW(&wc);
}

int Application::run(int show)
{
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);

    activate_visual_styles();
    initialize_ui_runtime();
    create_fonts();
    register_classes();
    converter_.load_ntv2_resource(hinst_);

    RECT rc = {0, 0, layout_.client_width(), layout_.client_height()};
    DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
    AdjustWindowRect(&rc, style, TRUE);
    int ww = rc.right - rc.left, wh = rc.bottom - rc.top;
    int sx = (GetSystemMetrics(SM_CXSCREEN) - ww) / 2;
    int sy = (GetSystemMetrics(SM_CYSCREEN) - wh) / 2;

    hwnd_main_ = CreateWindowExW(0, kMainWindowClass, cfg::window_title,
        style, sx, sy, ww, wh, nullptr, create_application_menu(), hinst_, this);
    if (hwnd_main_) {
        SetWindowTextW(hwnd_main_, cfg::window_title);
        HICON hBig = static_cast<HICON>(LoadImageW(
            hinst_, MAKEINTRESOURCEW(IDI_APP), IMAGE_ICON, 0, 0, LR_DEFAULTSIZE));
        if (hBig)
            SendMessageW(hwnd_main_, WM_SETICON, ICON_BIG, reinterpret_cast<LPARAM>(hBig));
        HICON hSmall = static_cast<HICON>(LoadImageW(
            hinst_, MAKEINTRESOURCEW(IDI_APP), IMAGE_ICON, 16, 16, LR_DEFAULTCOLOR));
        if (hSmall)
            SendMessageW(hwnd_main_, WM_SETICON, ICON_SMALL, reinterpret_cast<LPARAM>(hSmall));
    }
    ShowWindow(hwnd_main_, show);
    UpdateWindow(hwnd_main_);

    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        if (!IsDialogMessage(hwnd_main_, &msg)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }
    if (activation_context_ != INVALID_HANDLE_VALUE) {
        if (activation_context_cookie_)
            DeactivateActCtx(0, activation_context_cookie_);
        ReleaseActCtx(activation_context_);
    }
    CoUninitialize();
    return static_cast<int>(msg.wParam);
}

int run_application(HINSTANCE hInst, int show)
{
    Application app(hInst);
    return app.run(show);
}

} // namespace ui
