# RunParticlesPlus — AI Studio Build Handoff & Continuity Guide

This document guides **Google AI Studio (Build mode)** working directly with the **`sindark/RunParticlesPlusBuildMode`** GitHub repository (`https://github.com/sindark/RunParticlesPlusBuildMode`)—the active development repository for **RunParticlesPlus** (superseding the earlier Playground-mode `sindark/RunParticlesPlus` repo), a macOS Apple Silicon (`arm64`) fork of Doug Letterman's open-source C++17 / Qt 6 / OpenGL GPS track animator `dal/RunParticles`.

---

## 1. AI Studio Build & GitHub Workflow Rules

Because AI Studio Build edits the synced repository inside a web/Linux sandbox and pushes changes through the AI Studio GitHub panel:

1. **Inspect the Real Repository Directly Before Editing:**
   - Always open and verify actual files in the workspace (`src/`, `resources/`, `xcode/`, `.github/workflows/`) rather than assuming upstream `dal/RunParticles` structure.
   - Cross-check callers, headers, and `.qrc`/`.pro` entries (for example, the real repo uses `resources/resources.qrc`, `resources/track1.vert/.geom/.frag`, and an inline batch shader in `src/Map.cpp`).
2. **Respect the macOS Target Environment (Ignore Web Dev-Server Notices):**
   - AI Studio Build cannot compile or run a native macOS Apple Silicon Qt 6 + OpenGL 4.1 `.app` inside a web/Linux sandbox.
   - Ignore automated `"The dev server didn't start, please fix it"` preview messages—never add `package.json`, Vite, or web boilerplate, and never alter `xcode/RunParticles.pro` or `.github/workflows/build-mac.yml` for Linux, WebGL, or Cinder.
   - Compilation and packaging happen exclusively via **GitHub Actions** (`.github/workflows/build-mac.yml` on `macos-15` / `arm64`).
3. **Minimise GitHub Actions Runs (Single Push per Batch + `[skip ci]`):**
   - There is no `.git` directory inside the Build sandbox; changes stay in the workspace until owner **Milan Ilnyckyj** clicks AI Studio's **GitHub** button to commit and push.
   - Surface the inline GitHub action button at the end of a completed feature/fix batch so all related edits go out in **one commit** (triggering one macOS Actions build).
   - For documentation-only pushes (`README.md`, `HANDOFF.md`), remind Milan to include **`[skip ci]`** in the commit message.
4. **No Terminal / CLI Instructions for the Owner:**
   - Owner **Milan Ilnyckyj** (M1 MacBook Pro, macOS 26.7.3) is not a C++ programmer and does not run Terminal, `git`, `qmake`, or `make` commands locally.
   - After finishing edits, simply provide the GitHub button and let him know to download `RunParticlesPlus-macOS.zip` from the GitHub **Actions** tab once the build finishes.
5. **Keep Section 7 Updated:**
   - Update Section 7 of `HANDOFF.md` alongside each completed feature/fix batch so the next AI Studio Build session has the exact implementation and testing status.

---

## 2. Project-Wide Conventions & Dataset Context

- **Canadian English Everywhere:** Use Canadian spellings (`colour`, `colours`, `colouring`, `coloured`, `customise`, `customised`, `customisable`, `metres`, `kilometres`, `centred`, `minimised`, `behaviours`, `visualisations`) in all UI text, comments, legends, and documentation. (Leave existing C++/Qt/GLSL API identifiers such as `QColor` or `uColorMode` intact.)
- **YouTube Description Rules:** Copyable legend text must **never** contain `<` or `>` characters (YouTube rejects them). Always use `under`, `over`, `–`, and `→`.
- **Versioning, Branding, & Settings Compatibility:**
  - App name & version: `RunParticlesPlus` `v0.1.0-alpha` (`src/main.cpp`, `xcode/Info.plist`, `resources/about.html`, `README.md`).
  - macOS bundle identifier: `com.sindark.RunParticlesPlus` (`xcode/Info.plist`).
  - **Do not change** `app.setOrganizationDomain("renderfast.com")` / `app.setOrganizationName("Renderfast")` in `src/main.cpp` unless migrating preferences—Qt stores Milan's saved `QSettings` (API keys, custom basemap URL, starting view area, layout) under that domain.
- **Dataset & Primary Use Case:** ~200 MB / **2,358+ `.gpx` tracks** (~1M+ GPS samples across Toronto bike rides on a cobalt-blue step-through Union Flow Dutch bike, plus walks), updated almost daily.
- **Live Screen Capture Only:** Videos are screen-captured directly from the running app for analytical YouTube videos. `Export images...` and `.rpm` saved map files are **not** used in Milan's workflow (though upstream code must remain compiling cleanly).

---

## 3. Implemented Features & Design Rationales

Understanding *why* each feature exists keeps future UI, camera, and shader changes aligned with Milan's analytical videos:

### A. Live Screen-Capture Ergonomics & Hotkey Cheat Sheet
- **3-Window Non-Overlapping Layout (`Window → Arrange Windows (Non-Overlapping)`):** `LayerListWidget` full-height on the left (`~20%` width), `GLWidget` top-right, `PlaybackWidget` bottom-right—keeping the map frame unobstructed.
- **Toronto Default Framing (`View → Centre on Toronto`):** Centred on Toronto from the Lakeshore to the Beltline Trail (`LonLatBox(-79.465, 43.712, -79.325, 43.628)`).
- **In-Map Legend Overlay (`InMapLegendWidget` in `src/MainWindow.cpp`):** Child `QFrame` of `_glWidget` with corner presets, automatic dark/light card styling, and click-and-drag placement.
- **Playback Hotkeys (`Space`, `J/K/L`, `R`, `-`/`=`/`+`):**
  - **`R`:** Pauses playback and resets to `00:00:00` so the user can press **`Space`** when ready to record (even when Playback Controls is minimised).
  - **`-` and `=` (`+`):** Step playback speed down/up across windows (`1x`–`2048x`) with a contrasting **3-second bottom-right text-only indicator** (`Speed: ...`) shown **only** for hotkey changes (not dropdown selections).
- **Hotkey Quick-Reference Cheat Sheet (`?` or `/`) & Written Menu Explanations:**
  - `CheatSheetOverlay` (`QFrame` child of `_glWidget`, auto-centred via `eventFilter` on resize, dark/light theme matching `_isLightBasemap()`, dismissible via `?`, `/`, `Esc`, or clicking the card).
  - `CheatSheetKeyFilter` installed on `qApp` catches both `/` and `Shift+/` (`?`) cleanly on macOS without `QShortcut` ambiguity (and skips modal dialogs / editable text inputs).
  - Menus enable written tooltips (`setToolTipsVisible(true)`), plus `View → Keyboard Shortcuts Cheat Sheet (? / /)` and `View → Hotkeys Reference`.

### B. 24-Hour Clock ("Time-of-Day") Mode
- **Menu:** `View → 24-Hour Clock (Time-of-Day) Mode` (persisted under `"playback/timeOfDayMode"`) and checkable `View → Show On-Map Local Clock (24-Hour Mode)` (persisted under `"view/showOnMapClock"`, default `true`).
- **Implementation:** `PathPoint::time` and `RawTrackMetrics::relTime` stay track-local (`0.0` at each track's first point) so toggling never re-projects paths. Each `TrackLayer` stores `_timeOffsetSeconds` from its local clock start time (`QDateTime::fromSecsSinceEpoch(...).time()`) and shifts `duration()`, `appendBatchSegments()`, `draw()`, and `activeParticlePosition()`. `PlaybackWidget` formats time as `HH:MM:SS` in this mode and offers `512x`, `1024x`, and `2048x` speeds so a 24-hour (`86,400 s`) day plays smoothly. When enabled, `onMapClockOverlay` displays a crisp, basemap-contrasting `HH:MM` text-only clock in the bottom-right corner of `_glWidget` (and `hotkeySpeedIndicator` automatically stacks right above it).

### C. Comet-Tail / Fading Wake Trails
- **Menu:** `Colouring → Comet-Tail / Fading Wake Trails` (`Off (Permanent Trails)`, `5 Minutes`, `15 Minutes`, `30 Minutes`, `1 Hour`, `2 Hours`; persisted under `"colouring/cometFadeSeconds"` and cached in `TrackLayer`'s lock-free `std::atomic<double>`).
- **Implementation:** Both `Map.cpp`'s inline batch shader (`uFadeDurationSeconds`, `vTime`) and `resources/track1.geom` / `track1.frag` (`gsTime`) cull expired segments early and apply a smooth quadratic wake fade (`min(0.92, uLineAlpha * 1.5) * k^2`) behind moving markers.

### D. Selectable XYZ Basemaps & Attribution
- Presets in `OsmTileSource` / `OsmLayer`: `No Basemap (Black / White)`, `OpenStreetMap (Dark Inverted / Colour)`, `Google Aerial (XYZ / + Labels / Official API)`, `Esri World Imagery`, `OpenTopoMap`, `CARTO Dark Matter (API Key)`, `Custom XYZ URL`, with `Invert Map Colours` and `Map Brightness` (`25%–100%`).
- `OsmLayer::_drawLabel` offsets the provider credit to the bottom-left corner (`-halfW + res * 10`, `-halfH + res * 8`).

### E. Analytical Colouring, Dynamic Zoom Modes, & Rocket Pop Mode
- **Lesson from ~14-hour U of T walking video (944,659 GPS samples at 256× speed):**
  - Walking datasets cluster tightly (e.g., `P10 = 2.3 km/h`, `P25 = 3.7 km/h`, `P50 = 4.9 km/h`, `P75 = 5.7 km/h`, `P90 = 6.3 km/h`).
  - **Current View Area Percentiles (Dynamic Zoom)** recomputes percentiles (`180 ms` debounced via `GLWidget::signalViewChanged()`) from only GPS samples inside the viewport, and labels the legend explicitly (`Current view area percentiles` vs `Whole dataset percentiles`).
- **Zoom Out Dynamically to Follow Tracks (`GLWidget::_applyDynamicFollowZoom`):**
  - Strictly **zoom-out only** (never zooms back in during playback), keeping outermost active markers at least **`18.0` logical pixels** (~0.45 cm on a laptop display) inside the window edge, smoothly easing larger jumps, and always passing `skipGaps = true` to `TrackLayer::activeParticlePosition` so GPS glitches never force a huge zoom-out.
  - Lives in the mutually exclusive `View → Dynamic Zoom Mode` group alongside **Current View Area Percentiles** and **Neither** (kept in sync with `Colouring → Speed, Slope & Elevation Scaling` via `_syncDynamicZoomMenus()`).
- **Rocket Pop Mode (Blue-White-Red):** Anchors `P50` at pure white so slower/lower vs. faster/higher values stand out clearly on dark maps.

### F. Urban GPS Peculiarities & the GPS Gap Filter
- **Indoor GPS "porcupines":** Inside buildings (e.g., McLennan Physical Laboratories, Massey College, Robarts Library), GPS receivers log dense starburst jiggles mostly in the lowest speed bands (`Indigo` / `Blue`). Keep raw tracks un-smoothed by default so analytical videos can showcase this real-world phenomenon.
- **Urban canyon multipath:** Tall downtown towers cause cruder, angular tracks compared with open-sky areas like U of T campus.
- **Why raw-step GPS Gap Filtering + gap-preserving LOD works best:** Evaluates raw GPS step distances (default `1000 m`, customisable via `Colouring → Set Gap Filter Threshold (Hide Jumps Over ... m)...`), and `TrackLayer::project()` splits Douglas-Peucker LOD runs at `> 50 m` steps / `<trkseg>` breaks so zoomed-out straight streets are never wiped out across a single gap.

### G. Batched OpenGL Rendering & Personalised Icon / Markers
- **Unselected tracks (`src/Map.cpp`):** Merged into one vertex-extruded `GL_TRIANGLES` buffer (`ensureBatchShader()` inline GLSL) sorted by `timeStart` and drawn in one `glDrawElements` call.
- **Selected tracks (`resources/track1.vert`, `track1.geom`, `track1.frag`):** Drawn via `TrackLayer::draw()`.
- **Instanced markers (`src/GLUtil.cpp`):** All particle markers draw in 1 `glDrawArraysInstanced` call (`Track Markers` menu, including the custom 128×128 `Union Flow Dutch Bike (Cobalt Blue)` sprite flipping horizontally with travel direction). GPX `<wpt>` waypoints render in a separate instanced `Pass_Waypoints` batch (`Waypoint Markers` menu) using dynamically cached native Apple Color Emoji sprites rendered inside crisp analytically anti-aliased GaiaGPS-style white circular badges with bold per-instance coloured rings (`uMarkerType == 5`, toggled via `Show Coloured Circles Around Waypoints (GaiaGPS Style)`, default ON). Because GaiaGPS GPX exports omit circle colours, `GLUtil::waypointRingColour()` applies Milan's conventions directly during `TrackLayer::project()`: Established anchors (`💐`) = **Blue** (Common Milkweed) / **Red** (everything else); Planting sites (`👣`) = **Green** (commercial seeds) / **Orange** (gifted or field-collected seeds) / **Purple** (Assisted Dispersal of Common Milkweed). Track GPX files loaded via `Add Track Files...` deliberately ignore embedded `<wpt>` tags, while dedicated waypoint GPX collections are imported via `File → Add Waypoint Files...` / `Waypoint Markers → Import Waypoint GPX File(s)...` (or pure waypoint-only GPX files) and matched to loaded tracks in `O(M log N)` via sorted track spans.
- **4-Quadrant App Icon (`resources/make_icon.swift`):** Built during CI before `qmake` via `swift resources/make_icon.swift resources/RunParticles.icns` + `iconutil` (and also refreshes `assets/RunParticles.iconset/icon_128x128.png` for `AboutDialog`), showing 4 basemap quadrants overlaid with 8 smooth Catmull-Rom exploratory, terrain-following GPS trails (ravines, waterfront loops, contour-hugging curves, and neighbourhood meanders) and glowing particle heads.

---

## 4. Future Backlog / Brainstorm Ideas

Once the current build on `master` compiles green and is verified by Milan, candidate next features include:
- Smooth camera bookmarks (`1–9` keys)
- 16:9 clean-frame presentation preset
- Live on-map scale bar (`m` / `km`)
- Binary disk cache for fast startup on 2,358+ GPX files
- Spatial grid acceleration for `ViewportPercentiles`
- Activity filter (`Cycling` / `Walking` / `All`)
- Gentle `<ele>` slope smoothing (optional toggle, keeping raw tracks as default)
- Split-screen basemap comparison wipe

---

## 5. Build System & Architecture Reference

- **Dependencies:** Pure **Qt 6** (`widgets`, `opengl`, `openglwidgets`, `network`, `xml`, `core5compat`) + header-only **`glm`** (Cinder is *not* used).
- **Project File:** `xcode/RunParticles.pro` (`TARGET = RunParticlesPlus`, `CONFIG += c++17`, `ICON = ../resources/RunParticles.icns`, `RESOURCES += ../resources/resources.qrc`). Note: `.github/workflows/build-mac.yml` uses `sed` to replace the legacy `GLM_DIR` placeholder line with `$(brew --prefix glm)/include`, so keep that placeholder intact unless updating both files together.
- **Real `resources/` Files:** `resources.qrc`, `make_icon.swift`, `about.html`, `quad.vert`, `flat.vert`, `flat.frag`, `label.frag`, `osmTile.frag`, `track1.vert`, `track1.geom`, `track1.frag`, `viewportGlow.frag` (plus inline `ensureBatchShader()` in `src/Map.cpp`).
- **Cloud Build (`.github/workflows/build-mac.yml`):**
  - Uses `runs-on: macos-15` (`arm64`) because `macos-latest` (`macos-26`) suffered multi-hour runner acquisition outages in Dec 2026.
  - Runs `swift resources/make_icon.swift resources/RunParticles.icns`, substitutes Homebrew `glm` into `xcode/RunParticles.pro`, runs `qmake` + `make`, bundles with `macdeployqt`, ad-hoc signs, and uploads `RunParticlesPlus-macOS.zip`.

---

## 6. Critical Technical Gotchas (Do Not Re-Introduce!)

1. **Quit Crash (`__cxa_finalize_ranges`):** Never declare `QOpenGLVertexArrayObject`, `QOpenGLBuffer`, `QOpenGLShaderProgram`, or `QOpenGLTexture` as by-value `static` objects—always heap-allocate with `new` pointers so destructors do not run after `QGuiApplication` exits.
2. **Apple OpenGL 4.1 GLSL Strictness:** Avoid `?:` ternary operators on `vec2`/`vec3`/`vec4` in shaders; always guard `normalize()` against zero-length vectors.
3. **Qt 6 `qsizetype` & `QAtomicInt`:** Cast `int(qvec.size())` inside `std::min` / `std::max`. `QAtomicInt` uses `.storeRelaxed(...)` / `.loadRelaxed()` (not `.store()`), and `QWidget::update` needs `QOverload<>::of(&GLWidget::update)` in `connect()`.
4. **Performance:** Never read `QSettings()` inside per-frame or per-track draw loops (cache values in static atomics/members when updated via menus).
5. **`Types.h` Invariants:** `LonLat` inherits `Vec2d` with `.lat()`/`.lon()`; `Track` needs `static const quint16 classVersion;` and `QString sourceFilePath;`; `TrackPoint::time` must remain `qint64`; `Path` is `QVector<PathPoint>`; `DeferredRequest` has `DeferredRequest();` (in `Types.cpp`), inline `~DeferredRequest() {}`, `std::atomic<int> status;`, `QString error;`, and `inline` `Vec2d` stream operators.

---

## 7. Current State & Immediate Checklist for AI Studio Build

- **Ready to Push & Build on GitHub Actions (`sindark/RunParticlesPlusBuildMode`):**
  - **Missing Waypoints Fix — Reliable GPX Timestamp Parsing & 3-Tier Track Matching (`src/Util.cpp`, `src/TrackLayer.h/.cpp`, `src/GLUtil.h/.cpp`, `src/MainWindow.cpp`):**
    - Fixed `Util::parseTime()` (previously used uninitialized `struct tm` and strict `strptime("%Y-%m-%dT%H:%M:%SZ")`, failing on fractional seconds `.000Z` or timezone offsets) to parse ISO-8601 via `QDateTime::fromString(Qt::ISODateWithMs / Qt::ISODate)` with zero-initialized fallback.
    - Upgraded `TrackLayer::matchStandaloneWaypointsToTracks()` to 3-tier syncing:
      1. **Direct UTC timestamp match** (`±10 min`, spatially verified within `1 km`).
      2. **Local-timezone-shifted timestamp match** (fixes `.fit` files shifted to local time by `FitFileReader`, spatially verified within `350 m`).
      3. **Spatial proximity corridor fallback** (finds the closest passing track segment within `250 m` via projected AABB pre-filtering and exact point-to-segment interpolation, ensuring waypoints along visible tracks always appear when a track passes them even if recording was paused, edited later, or from another session).
    - Synced `matchedTodSeconds` directly to the matched track's `timeOffsetSec + relTime` so 24-Hour Clock Mode matches moving markers accurately across GPX, `.fit`, and spatially matched tracks.
    - Added **`Waypoint Markers → Show Unmatched Waypoints (No Nearby Track)`** (persisted under `"waypoints/showUnmatched"`) and updated the menu status readout to report `Waypoints loaded: N (M synced to tracks)`.
- **Previously Built & Verified on macOS (`sindark/RunParticlesPlusBuildMode`):**
  - **GaiaGPS-Style Coloured Circle Waypoint Badges & Clean Separate Waypoint Import** (`Add Waypoint Files...`, ignoring GaiaGPS auto-attached `<wpt>` tags in track files, white badges with category-coloured rings)
  - **GPX Waypoint Markers & Imported Emoji Support** (`Use Emoji from Imported GPX File`, dynamic Apple Color Emoji sprite caching, `Waypoint Markers` menu, playback/24-hour sync)
  - **App Icon Fix & Organic Track Redesign (`xcode/RunParticles.pro`, `resources/make_icon.swift`)**
  - **24-Hour Clock ("Time-of-Day") Mode & On-Map Local Clock**
  - **Comet-Tail / Fading Wake Trails**
  - **Hotkey Cheat Sheet (`?` / `/`) & Written Explanations**
  - **Zoom Out Dynamically to Follow Tracks & Mutually Exclusive Dynamic Zoom Menu**
  - **Gap-Preserving LOD Simplification (`1000 m` default gap threshold)**
- **Immediate Next Steps:**
  1. Push this commit to `sindark/RunParticlesPlusBuildMode` via AI Studio's GitHub button and download the new `RunParticlesPlus-macOS.zip` from the **Actions** tab.
  2. Open your tracks and `planting-sites.gpx` — previously missing clusters (such as Hwy 7 south of CN MacMillan Yard and Bathurst/Yonge at Hwy 407) should now appear cleanly as the tracks pass through them. Check the `Waypoint Markers` menu status line to verify how many waypoints synced, or toggle `Show Unmatched Waypoints (No Nearby Track)` if you also want sites with no nearby track shown.
