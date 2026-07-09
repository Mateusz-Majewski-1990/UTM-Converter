#include "map_view.hpp"
#include "layout_config.hpp"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shlwapi.h>

#include <WebView2.h>

#include <cstdio>

#pragma comment(lib, "shlwapi.lib")

namespace {

static void build_map_html(char* buf, size_t buf_size)
{
    std::snprintf(buf, buf_size,
        "<!DOCTYPE html><html><head>"
        "<meta charset=\"utf-8\"/>"
        "<meta name=\"viewport\" content=\"width=device-width,initial-scale=1\"/>"
        "<link rel=\"stylesheet\" href=\"https://unpkg.com/leaflet@1.9.4/dist/leaflet.css\"/>"
        "<script src=\"https://unpkg.com/leaflet@1.9.4/dist/leaflet.js\"></script>"
        "<style>html,body,#map{height:100%%;margin:0} .leaflet-control-attribution{font-size:10px}</style>"
        "</head><body><div id=\"map\"></div><script>"
        "var initialView={lat:%.1f,lon:%.1f,zoom:%d};"
        "var map=L.map('map',{zoomControl:true}).setView([initialView.lat,initialView.lon],initialView.zoom);"
        "L.tileLayer('https://tile.openstreetmap.org/{z}/{x}/{y}.png',"
        "{maxZoom:19,attribution:'&copy; <a href=\"https://www.openstreetmap.org/copyright\">OpenStreetMap</a>'}).addTo(map);"
        "var marker=null;"
        "window.setLocation=function(lat,lon,zoom){"
        "if(!zoom)zoom=%d;"
        "if(marker)map.removeLayer(marker);"
        "marker=L.marker([lat,lon]).addTo(map);"
        "map.setView([lat,lon],zoom);};"
        "window.resetMap=function(){"
        "if(marker){map.removeLayer(marker);marker=null;}"
        "map.setView([initialView.lat,initialView.lon],initialView.zoom);};"
        "</script></body></html>",
        ui::cfg::map_start_lat, ui::cfg::map_start_lon, ui::cfg::map_start_zoom,
        ui::cfg::map_result_zoom);
}

typedef HRESULT (STDMETHODCALLTYPE* CreateCoreWebView2EnvironmentWithOptionsFn)(
    PCWSTR browserExecutableFolder,
    PCWSTR userDataFolder,
    ICoreWebView2EnvironmentOptions* environmentOptions,
    ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler* environmentCreatedHandler);

struct MapViewImpl {
    HWND host = nullptr;
    HMODULE loader = nullptr;
    CreateCoreWebView2EnvironmentWithOptionsFn create_env = nullptr;

    ICoreWebView2Environment* env = nullptr;
    ICoreWebView2Controller* controller = nullptr;
    ICoreWebView2* webview = nullptr;

    bool map_ready = false;
    bool has_pending = false;
    double pending_lat = 0.0;
    double pending_lon = 0.0;
    int pending_zoom = 15;

    void flush_pending();
    void reset_map();
    void navigate_map_html();
    void on_controller_ready(ICoreWebView2Controller* ctrl);
    bool init_webview(HWND host_window);
    void release_webview();
};

static bool utf8_to_wide(const char* src, wchar_t* dst, size_t dst_chars)
{
    if (!src || !dst || dst_chars == 0) return false;
    int n = MultiByteToWideChar(CP_UTF8, 0, src, -1, dst, static_cast<int>(dst_chars));
    return n > 0;
}

static HMODULE load_webview2_loader()
{
    wchar_t path[MAX_PATH];
    DWORD n = GetModuleFileNameW(nullptr, path, MAX_PATH);
    if (n == 0 || n >= MAX_PATH) return nullptr;
    PathRemoveFileSpecW(path);
    wchar_t dll_path[MAX_PATH];
    swprintf(dll_path, MAX_PATH, L"%s\\WebView2Loader.dll", path);
    HMODULE mod = LoadLibraryW(dll_path);
    if (!mod) mod = LoadLibraryW(L"WebView2Loader.dll");
    return mod;
}

class ControllerCreatedHandler : public ICoreWebView2CreateCoreWebView2ControllerCompletedHandler {
public:
    explicit ControllerCreatedHandler(MapViewImpl* owner) : owner_(owner) {}

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppv) override
    {
        if (!ppv) return E_POINTER;
        if (riid == IID_IUnknown || riid == IID_ICoreWebView2CreateCoreWebView2ControllerCompletedHandler) {
            *ppv = this;
            AddRef();
            return S_OK;
        }
        *ppv = nullptr;
        return E_NOINTERFACE;
    }

    ULONG STDMETHODCALLTYPE AddRef() override { return ++refs_; }
    ULONG STDMETHODCALLTYPE Release() override
    {
        ULONG c = --refs_;
        if (c == 0) delete this;
        return c;
    }

    HRESULT STDMETHODCALLTYPE Invoke(HRESULT result, ICoreWebView2Controller* controller) override
    {
        if (FAILED(result) || !controller || !owner_) return result;
        owner_->on_controller_ready(controller);
        return S_OK;
    }

private:
    ULONG refs_ = 1;
    MapViewImpl* owner_;
};

class EnvironmentCreatedHandler
    : public ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler {
public:
    explicit EnvironmentCreatedHandler(MapViewImpl* owner) : owner_(owner) {}

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppv) override
    {
        if (!ppv) return E_POINTER;
        if (riid == IID_IUnknown || riid == IID_ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler) {
            *ppv = this;
            AddRef();
            return S_OK;
        }
        *ppv = nullptr;
        return E_NOINTERFACE;
    }

    ULONG STDMETHODCALLTYPE AddRef() override { return ++refs_; }
    ULONG STDMETHODCALLTYPE Release() override
    {
        ULONG c = --refs_;
        if (c == 0) delete this;
        return c;
    }

    HRESULT STDMETHODCALLTYPE Invoke(HRESULT result, ICoreWebView2Environment* env) override
    {
        if (FAILED(result) || !env || !owner_) return result;
        owner_->env = env;
        owner_->env->AddRef();

        auto* handler = new ControllerCreatedHandler(owner_);
        HRESULT hr = owner_->env->CreateCoreWebView2Controller(owner_->host, handler);
        handler->Release();
        return hr;
    }

private:
    ULONG refs_ = 1;
    MapViewImpl* owner_;
};

class NavigationCompletedHandler : public ICoreWebView2NavigationCompletedEventHandler {
public:
    explicit NavigationCompletedHandler(MapViewImpl* owner) : owner_(owner) {}

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppv) override
    {
        if (!ppv) return E_POINTER;
        if (riid == IID_IUnknown || riid == IID_ICoreWebView2NavigationCompletedEventHandler) {
            *ppv = this;
            AddRef();
            return S_OK;
        }
        *ppv = nullptr;
        return E_NOINTERFACE;
    }

    ULONG STDMETHODCALLTYPE AddRef() override { return ++refs_; }
    ULONG STDMETHODCALLTYPE Release() override
    {
        ULONG c = --refs_;
        if (c == 0) delete this;
        return c;
    }

    HRESULT STDMETHODCALLTYPE Invoke(ICoreWebView2* sender,
                                     ICoreWebView2NavigationCompletedEventArgs* args) override
    {
        (void)sender;
        if (!owner_ || !args) return S_OK;
        BOOL ok = FALSE;
        args->get_IsSuccess(&ok);
        if (ok) {
            owner_->map_ready = true;
            owner_->flush_pending();
        }
        return S_OK;
    }

private:
    ULONG refs_ = 1;
    MapViewImpl* owner_;
};

void MapViewImpl::flush_pending()
{
    if (!map_ready || !webview || !has_pending) return;
    char script[160];
    std::snprintf(script, sizeof script, "setLocation(%.8f,%.8f,%d);",
                  pending_lat, pending_lon, pending_zoom);
    wchar_t wscript[192];
    if (!utf8_to_wide(script, wscript, 192)) return;
    webview->ExecuteScript(wscript, nullptr);
    has_pending = false;
}

void MapViewImpl::reset_map()
{
    if (!map_ready || !webview) return;
    has_pending = false;
    webview->ExecuteScript(L"resetMap();", nullptr);
}

void MapViewImpl::navigate_map_html()
{
    if (!webview) return;
    char html_utf8[4096];
    build_map_html(html_utf8, sizeof html_utf8);
    wchar_t html[4096];
    if (!utf8_to_wide(html_utf8, html, sizeof html / sizeof html[0])) return;
    webview->NavigateToString(html);
}

void MapViewImpl::on_controller_ready(ICoreWebView2Controller* ctrl)
{
    controller = ctrl;
    controller->AddRef();
    controller->get_CoreWebView2(&webview);
    if (!webview) return;

    RECT bounds{};
    GetClientRect(host, &bounds);
    controller->put_Bounds(bounds);

    ICoreWebView2Settings* settings = nullptr;
    if (SUCCEEDED(webview->get_Settings(&settings)) && settings) {
        settings->put_IsStatusBarEnabled(FALSE);
        settings->put_AreDefaultContextMenusEnabled(TRUE);
        settings->put_IsZoomControlEnabled(TRUE);
        settings->Release();
    }

    auto* nav_handler = new NavigationCompletedHandler(this);
    webview->add_NavigationCompleted(nav_handler, nullptr);
    nav_handler->Release();

    navigate_map_html();
}

bool MapViewImpl::init_webview(HWND host_window)
{
    host = host_window;
    loader = load_webview2_loader();
    if (!loader) return false;
    create_env = reinterpret_cast<CreateCoreWebView2EnvironmentWithOptionsFn>(
        GetProcAddress(loader, "CreateCoreWebView2EnvironmentWithOptions"));
    if (!create_env) return false;

    auto* env_handler = new EnvironmentCreatedHandler(this);
    HRESULT hr = create_env(nullptr, nullptr, nullptr, env_handler);
    env_handler->Release();
    return SUCCEEDED(hr);
}

void MapViewImpl::release_webview()
{
    map_ready = false;
    if (webview) { webview->Release(); webview = nullptr; }
    if (controller) { controller->Close(); controller->Release(); controller = nullptr; }
    if (env) { env->Release(); env = nullptr; }
    if (loader) { FreeLibrary(loader); loader = nullptr; }
    create_env = nullptr;
}

} // namespace

namespace ui {

struct MapView::Impl : MapViewImpl {};

MapView::MapView() : impl_(new Impl()) {}
MapView::~MapView()
{
    if (impl_) {
        impl_->release_webview();
        if (impl_->host) DestroyWindow(impl_->host);
        delete impl_;
        impl_ = nullptr;
    }
}

bool MapView::available() const
{
    HMODULE mod = load_webview2_loader();
    if (!mod) return false;
    auto fn = reinterpret_cast<CreateCoreWebView2EnvironmentWithOptionsFn>(
        GetProcAddress(mod, "CreateCoreWebView2EnvironmentWithOptions"));
    FreeLibrary(mod);
    return fn != nullptr;
}

bool MapView::create(HWND parent, HINSTANCE hinst, int x, int y, int w, int h)
{
    (void)hinst;
    if (!impl_) return false;

    impl_->host = CreateWindowExW(
        WS_EX_CLIENTEDGE, L"STATIC", L"",
        WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS,
        x, y, w, h, parent, nullptr, hinst, nullptr);
    if (!impl_->host) return false;

    if (!impl_->init_webview(impl_->host)) {
        SetWindowTextW(impl_->host,
            L"WebView2 Runtime not found.\r\nInstall Microsoft Edge WebView2.");
        return false;
    }
    return true;
}

void MapView::move(int x, int y, int w, int h)
{
    if (!impl_ || !impl_->host) return;
    MoveWindow(impl_->host, x, y, w, h, TRUE);
    if (impl_->controller) {
        RECT bounds{0, 0, w, h};
        impl_->controller->put_Bounds(bounds);
    }
}

void MapView::set_location(double lat, double lon, int zoom)
{
    if (!impl_) return;
    impl_->pending_lat = lat;
    impl_->pending_lon = lon;
    impl_->pending_zoom = zoom;
    impl_->has_pending = true;
    impl_->flush_pending();
}

void MapView::reset_view()
{
    if (!impl_) return;
    impl_->reset_map();
}

} // namespace ui
