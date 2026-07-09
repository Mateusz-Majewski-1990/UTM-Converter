#pragma once

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

namespace ui {

class MapView {
public:
    MapView();
    ~MapView();

    MapView(const MapView&) = delete;
    MapView& operator=(const MapView&) = delete;

    bool create(HWND parent, HINSTANCE hinst, int x, int y, int w, int h);
    void move(int x, int y, int w, int h);
    void set_location(double lat, double lon, int zoom = 15);
    void reset_view();
    bool available() const;

private:
    struct Impl;
    Impl* impl_;
};

} // namespace ui
