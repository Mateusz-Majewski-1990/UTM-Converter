# UTM Coordinate Converter

![UTM Coordinate Converter](app.jpg)

Standalone Windows app: **UTM → Gauss-Krüger** (DHDN + ETRS89) for Central European zones, with an embedded **OpenStreetMap** view.

**Deliverable:** `UtmGkConverter.exe` + `WebView2Loader.dll`. Grid `BETA2007.gsb` is embedded in the executable.

## Features

- UTM easting / northing input, zones **31N–35N**
- Gauss-Krüger **DHDN** (Germany) and **ETRS89**
- Geographic coordinates (DHDN / WGS84 / ETRS89)
- **OpenStreetMap** with location marker after Convert
- **Reset map** — restore default view and remove marker
- Copy buttons for each result field
- Keyboard: **Tab** / **Shift+Tab** between fields, **Ctrl+A** in coordinate inputs
- UI in English

## What it does

| Input | Output |
|-------|--------|
| UTM easting / northing, zone 31N–35N | GK (DHDN, Bessel, Potsdam) — Germany only |
| | GK (ETRS89, GRS80) |
| | Geographic lat/lon (DHDN and WGS84) |

## Conversion pipeline

```
UTM (zone 31N–35N, user-selected datum)
  │
  ├─► utm_to_wgs84()          projection on GRS80/WGS84 ellipsoid (k₀ = 0.9996)
  │
  ├─► [GPS mode only] wgs84_to_etrs89()   ITRF2020 → ETRF2020 (EUREF TN-1)
  │
  ├─► wgs84_to_dhdn()         BeTA2007 NTv2 inverse (in-grid) or Helmert fallback (~1 m)
  │       └─► gk_forward()  Gauss-Krüger on Bessel ellipsoid → GK (DHDN)
  │
  ├─► gk_forward_ellipsoid() on same lat/lon → GK (ETRS89, GRS80)
  │
  └─► geographic: lat/lon WGS84 + lat/lon DHDN (if inside NTv2 grid)
```

**Outside Germany:** DHDN / GK (DHDN) shows `n/a`; ETRS89 GK and WGS84 lat/lon still compute.

## UTM zones

| Zone | Coverage |
|------|----------|
| 31N | DE (west) |
| 32N | DE · PL |
| 33N | DE · PL |
| 34N | PL |
| 35N | PL (east) |

EPSG examples: WGS84 UTM `32631`–`32635`; ETRS89 UTM `25831`–`25835`. Projection math is the same; **datum** may differ (see below).

## Accuracy

| Step | Method | Typical error (in-grid) |
|------|--------|-------------------------|
| UTM → geographic | Transverse Mercator | sub-mm |
| Geographic → DHDN | **BeTA2007 NTv2** | cm (official grid) |
| Geographic → DHDN | Helmert fallback | ~1 m |
| Full chain UTM → GK (DHDN) | validated vs `BETA2007testdaten.csv` | **≤ 7 mm** max |

Validation: 94 official BeTA2007 test points.

**Online verification:** [BKG Koordinatentransformation](https://gdz.bkg.bund.de/koordinatentransformation) — official German tool (UTM32 ETRS89 → GK3 DHDN, method *Verschiebegitter DHDN_ETRS89_Beta2007*). In the app: **About → Verify at BKG…**

## Datum: WGS84 vs ETRS89

Use the **Input datum** switch in the app:

| Setting | When to use | EPSG |
|---------|-------------|------|
| **ETRS89 / UTM** (default) | German survey, cadastre, official GIS, total station on ETRS89 | 25831–25835 |
| **GPS WGS84 / UTM** | Phone GPS, consumer maps, raw GNSS without local transform | 32631–32635 |

GPS mode applies **ITRF2020 → ETRF2020** (EUREF TN-1) before BeTA2007. Epoch = current date.

| Topic | Detail |
|-------|--------|
| Ellipsoid | GRS80 ≈ WGS84 (~0.1 mm) — negligible. |
| Frame | WGS84 (dynamic) vs ETRS89 (plate-fixed) — not identical; GPS mode corrects this. |
| DHDN path | BeTA2007 expects **ETRS89**; always use the matching input setting. |

## Run

**Minimum to ship:** `UtmGkConverter.exe` + `WebView2Loader.dll` (copy the DLL from `third_party\webview2\pkg\build\native\x64\` next to the exe, or run `build.bat` once).

**On each PC:**

| Requirement | Needed for | Notes |
|-------------|------------|-------|
| `UtmGkConverter.exe` | everything | `BETA2007.gsb` is embedded — no extra data files |
| `WebView2Loader.dll` | map | must sit in the same folder as the exe on a normal PC |
| [WebView2 Runtime](https://developer.microsoft.com/microsoft-edge/webview2/) | map | preinstalled on most Windows 10/11; without it the map panel shows an error, **conversion still works** |
| Internet | map tiles | OpenStreetMap after Convert |

On a developer machine the exe may start without a local `WebView2Loader.dll` (Windows SDK on `PATH`) — **do not rely on that** when sharing the app.

**Not needed at runtime:** source code, `BETA2007.gsb` (separate file), `third_party/`, `build.bat`, `ico.png`, `app.ico`, cache folder `UtmGkConverter.exe.WebView2/` (recreated automatically).

## Build

Requirements: MinGW-w64 (`g++`, `windres`) on Windows, Node.js optional (icon rebuild from `ico.png`).

```bat
build.bat
```

Output: `UtmGkConverter.exe`, `WebView2Loader.dll`.

## Project files

| File | Role |
|------|------|
| `app.cpp`, `app.hpp` | Win32 UI |
| `geodesy.cpp`, `geodesy.hpp` | Coordinate math |
| `map_view.cpp`, `map_view.hpp` | WebView2 + Leaflet map |
| `layout.cpp`, `layout.hpp`, `layout_config.hpp` | Window layout |
| `main.cpp` | Entry point |
| `utm_gk.rc`, `app.manifest` | Resources (icon, grid, version info) |
| `BETA2007.gsb` | NTv2 grid (embedded in `.exe`) |
| `app.ico`, `ico.png` | Application icon (build) |
| `app.jpg` | Screenshot for documentation |
| `build.bat` | Release build script |
| `third_party/webview2/` | WebView2 SDK (build + `WebView2Loader.dll` source) |

## Credits

- **BeTA2007** NTv2 grid — German state surveying (BKG / AdV).
- Verification: [BKG Koordinatentransformation](https://gdz.bkg.bund.de/koordinatentransformation).
- ETRS89 ↔ ITRS: [EUREF Technical Note 1](http://etrs89.ensg.ign.fr/pub/EUREF-TN-1-Mar-04-2024.pdf).
- Map tiles: [OpenStreetMap](https://www.openstreetmap.org/copyright).

## License

Private / project use. Check BKG terms for redistribution of `BETA2007.gsb`.
