# RunParticlesPlus — AI Studio Build Handoff & Continuity Guide

This document guides **Google AI Studio (Build mode)** working directly with the **`sindark/RunParticlesPlus`** GitHub repository (`https://github.com/sindark/RunParticlesPlus`), a macOS Apple Silicon (`arm64`) fork of Doug Letterman's open-source C++17 / Qt 6 / OpenGL GPS track animator `dal/RunParticles`.

---

## 1. AI Studio Build & GitHub Workflow Rules

Because AI Studio Build interfaces directly with the GitHub repository:

1. **Inspect the Real Repository Directly Before Editing:**
   - Always open and verify actual files in the workspace (`src/`, `resources/`, `xcode/`, `.github/workflows/`) rather than assuming upstream `dal/RunParticles` structure.
   - Cross-check callers, headers, and `.qrc`/`.pro` entries (for example, the real repo uses `resources/resources.qrc`, `resources/track1.vert/.geom/.frag`, and an inline batch shader in `src/Map.cpp`—*not* `RunParticles.qrc` or `trackBatch.frag`).
2. **Respect the macOS Target Environment (Do Not Port to Web/Linux):**
   - AI Studio Build cannot compile or run a native macOS Apple Silicon Qt 6 + OpenGL 4.1 `.app` inside a web/Linux sandbox.
   - Never alter `xcode/RunParticles.pro` or `.github/workflows/build-mac.yml` for Linux, WebGL, or Cinder.
   - Compilation and packaging happen exclusively via **GitHub Actions** (`.github/workflows/build-mac.yml` on `macos-15` / `arm64`).
3. **Minimise GitHub Actions Runs (Single Commit / PR per Feature + `[skip ci]`):**
   - GitHub's hosted macOS `arm64` runners have experienced severe capacity queues.
   - Batch related multi-file edits into **one commit/PR** (or add `[skip ci]` to intermediate commits and omit `[skip ci]` only on the final commit) so Actions compiles **once** per feature or fix.
   - Always include **`[skip ci]`** on documentation-only commits (`README.md`, `HANDOFF.md`).
4. **No Terminal / CLI Instructions for the Owner:**
   - Owner **Milan Ilnyckyj** (M1 MacBook Pro, macOS 26.7.3) is not a C++ programmer and does not run Terminal, `git`, `qmake`, or `make` commands locally.
   - After pushing a buildable commit, simply let him know to download `RunParticlesPlus-macOS.zip` from the GitHub **Actions** tab and test the `.app`.
5. **Keep Section 7 Updated:**
   - Before ending a session or when nearing context limits, update Section 7 of `HANDOFF.md` (with `[skip ci]`) so the next instance has the exact build and test status.

---

## 2. Project-Wide Conventions & Dataset Context

- **Canadian English Everywhere:** Use Canadian spellings (`colour`, `colours`, `colouring`, `coloured`, `customise`, `customised`, `customisable`, `metres`, `kilometres`, `centred`, `behaviours`, `visualisations`) in all UI text, comments, legends, and documentation. (Leave existing C++/Qt/GLSL API identifiers such as `QColor` or `uColorMode` intact.)
- **YouTube Description Rules:** Copyable legend text must **never** contain `<` or `>` characters (YouTube rejects them). Always use `under`, `over`, `–`, and `→`.
- **Versioning & Branding:** `v0.1.0-alpha`, `com.sindark.RunParticlesPlus` (`src/main.cpp`, `xcode/Info.plist`, `resources/about.html`, `README.md`).
- **Dataset & Primary Use Case:** ~200 MB / **2,358+ `.gpx` tracks** (~1M+ GPS samples across Toronto bike rides on a cobalt-blue step-through Union Flow Dutch bike, plus walks), updated almost daily.
- **Live Screen Capture Only:** Videos are screen-captured directly from the running app for analytical YouTube videos. `Export images...` and `.rpm` saved map files are **not** used in Milan's workflow (though upstream code must remain compiling cleanly).

---

## 3. Purposes Behind Existing Features & Lessons from Generated Media

Understanding *why* each feature exists keeps UI, camera, and shader changes aligned with Milan's analytical videos:

### A. Live Screen-Capture Ergonomics
- **3-Window Non-Overlapping Layout (`Window → Arrange Windows (Non-Overlapping)`):** `LayerListWidget` full-height on the left (`~20%` width), `GLWidget` top-right, `PlaybackWidget` bottom-right—keeping the map frame unobstructed.
- **Toronto Default Framing (`View → Centre on Toronto`):** Centred on Toronto from the Lakeshore to the Beltline Trail (`LonLatBox(-79.465, 43.712, -79.325, 43.628)`).
- **In-Map Legend Overlay (`InMapLegendWidget` in `src/MainWindow.cpp`):** Child `QFrame` of `_glWidget` with corner presets, automatic dark/light card styling, and click-and-drag placement.
- **Playback Hotkeys (`Space`, `J/K/L`, `R`, `-`/`=`/`+`):**
  - **`R`:** Pauses playback and resets to `00:00:00` so the user can press **`Space`** when ready to record (even when Playback Controls is minimised).
  - **`-` and `=` (`+`):** Step playback speed down/up across windows with a contrasting **3-second bottom-right text-only indicator** (`Speed: ...`) shown **only** for hotkey changes (not dropdown selections).

### B. Selectable XYZ Basemaps & Attribution
- Presets in `OsmTileSource` / `OsmLayer`: `No Basemap (Black / White)`, `OpenStreetMap (Dark Inverted / Colour)`, `Google Aerial (XYZ / + Labels / Official API)`, `Esri World Imagery`, `OpenTopoMap`, `CARTO Dark Matter (API Key)`, `Custom XYZ URL`, with `Invert Map Colours` and `Map Brightness` (`25%–100%`).
- `OsmLayer::_drawLabel` offsets the provider credit to the bottom-left corner (`-halfW + res * 10`, `-halfH + res * 8`).

### C. Analytical Colouring, Dynamic Zoom (`Current View Area Percentiles`), & Rocket Pop Mode
- **Lesson from ~14-hour U of T walking video (944,659 GPS samples at 256× speed):**
  - Walking datasets cluster tightly (e.g., `P10 = 2.3 km/h`, `P25 = 3.7 km/h`, `P50 = 4.9 km/h`, `P75 = 5.7 km/h`, `P90 = 6.3 km/h`).
  - When walking and cycling tracks mix—or when zooming from city-wide Toronto down to one neighbourhood—**Whole Dataset Percentiles** flatten local differences into one or two colours.
  - **Current View Area Percentiles (Dynamic Zoom)** recomputes percentiles (`180 ms` debounced via `GLWidget::signalViewChanged()`) from only GPS samples inside the viewport, and labels the legend explicitly (`Current view area percentiles` vs `Whole dataset percentiles`).
- **Rocket Pop Mode (Blue-White-Red):** Anchors `P50` at pure white so slower/lower vs. faster/higher values stand out clearly on dark maps.

### D. Urban GPS Peculiarities & the GPS Gap Filter
- **Indoor GPS "porcupines":** Inside buildings (e.g., McLennan Physical Laboratories, Massey College, Robarts Library), GPS receivers log dense starburst jiggles mostly in the lowest speed bands (`Indigo` / `Blue`). Keep raw tracks un-smoothed by default so analytical videos can showcase this real-world phenomenon.
- **Urban canyon multipath:** Tall downtown towers cause cruder, angular tracks compared with open-sky areas like U of T campus.
- **Why `300 m` raw-step GPS Gap Filter works best:** Evaluates raw GPS step distances so cross-city signal-loss teleports are hidden without breaking straight roads or short multipath steps.

### E. Batched OpenGL Rendering & Personalised Icon / Markers
- **Unselected tracks (`src/Map.cpp`):** Merged into one vertex-extruded `GL_TRIANGLES` buffer (`ensureBatchShader()` inline GLSL) sorted by `timeStart` and drawn in one `glDrawElements` call.
- **Selected tracks (`resources/track1.vert`, `track1.geom`, `track1.frag`):** Drawn via `TrackLayer::draw()`.
- **Instanced markers (`src/GLUtil.cpp`):** All particle markers draw in 1 `glDrawArraysInstanced` call, including the custom 128×128 `Union Flow Dutch Bike (Cobalt Blue)` sprite flipping horizontally with travel direction.
- **4-Quadrant App Icon (`resources/make_icon.swift`):** Built during CI before `qmake` via `swift resources/make_icon.swift resources/RunParticles.icns` + `iconutil`, showing 4 basemap quadrants (Dark Inverted OSM, Satellite/Aerial, Colour OSM, OpenTopoMap) overlaid with smoothly coloured Indigo→Red GPS trails and glowing particle heads.

---

## 4. Detailed Designs for Queued Features (Not Yet Implemented)

Implement these cleanly **after** the current build on `master` compiles green and is tested by Milan, one small feature at a time:

### Feature 1: 24-Hour Clock ("Time-of-Day") Mode
- **Goal:** Align every track to its real local clock start time (`00:00:00`–`24:00:00`) instead of starting all tracks together at `00:00:00`, so morning commutes, midday walks, and evening rides unfold at their actual time of day.
- **Architecture:**
  1. **`src/TrackColourEngine.h`:** Add `bool timeOfDayMode = false;` to `TrackColourConfig` (persisted under `"playback/timeOfDayMode"`).
  2. **`src/TrackLayer.h` & `src/TrackLayer.cpp`:**
     - Keep `PathPoint::time` and `RawTrackMetrics::relTime` as track-local elapsed seconds (`0.0` at `_track->points.first().time`) so toggling 24-Hour Clock Mode never re-projects `_path_hi/_md/_lo/_xlo` or recomputes `RawTrackMetrics`.
     - Store `float _timeOffsetSeconds` computed once in constructor from `QDateTime::fromSecsSinceEpoch(_track->points.first().time).time()` (`hour * 3600 + minute * 60 + second`), plus `bool _timeOfDayMode = false;`.
     - `TrackLayer::duration()` returns `_timeOfDayMode ? unsigned(_timeOffsetSeconds + _duration) : _duration`.
     - `TrackLayer::appendBatchSegments()` shifts `seg.timeStart = pA.time + offset;` and `seg.timeEnd = pB.time + offset;` (`offset = _timeOfDayMode ? _timeOffsetSeconds : 0.f`). `Map::draw()` sorts by `timeStart` and slices via `std::upper_bound`, handling staggered starts automatically.
     - `TrackLayer::draw()` and `TrackLayer::_drawParticle()` subtract `offset` from `timeCtx.getMapSeconds()` (`localT = tNow - offset`) before querying `activePath` / `track1.geom` / `_findTime(_path_hi, localT, &it)`. Because `_findTime` returns `false` outside `[0, _duration]`, markers remain hidden before their real start time and vanish cleanly upon finishing.
  3. **`src/Map.h` & `src/Map.cpp`:** Add `void Map::recomputeDuration()` (and call it in `removeLayers`, plus reset `_duration = 0` in `clearLayers()`).
  4. **`src/PlaybackWidget.cpp`:** Add `"512x"`, `"1024x"`, `"2048x"` to `_playSpeedCombo` so a 24-hour (`86,400 s`) day can play in ~42–84 seconds alongside `1x–256x`.
  5. **`src/MainWindow.h` & `src/MainWindow.cpp`:** Add checkable `View → 24-Hour Clock (Time-of-Day) Mode` with a written tooltip + inline disabled explanatory line. On toggle: apply to all `TrackLayer`s, call `recomputeDuration()`, set slider max to `std::max(dur, 86400)` when enabled, reset to `00:00:00` paused, and update `slotLayerAdded` / `slotTimeChanged` (`allTracksFinishedBadge`) to use `std::max(dur, 86400)`.

### Feature 2: Comet-Tail / Fading Wake Trail Mode
- **Goal:** Fade older trail segments smoothly behind each moving marker over a selectable window (`Off (Permanent Trails)`, `5 Minutes`, `15 Minutes`, `30 Minutes`, `1 Hour`, `2 Hours`) so long sessions stay airy and emphasise live motion.
- **Architecture:**
  1. **`src/TrackColourEngine.h`:** Add `double cometFadeSeconds = 0.0;` to `TrackColourConfig` (persisted under `"colouring/cometFadeSeconds"`).
  2. **`src/TrackLayer.h` & `src/TrackLayer.cpp`:** Add cached `static std::atomic<double> s_cometFadeSeconds{0.0};` with `cometFadeSeconds()` and `setCometFadeSeconds(double)` (zero `QSettings()` reads inside draw loops).
  3. **`src/Map.cpp` (`ensureBatchShader()` inline GLSL):**
     - Add `uniform float uFadeDurationSeconds;` and `out float vTime;` to `vertSrc` (`vertTime = aEndSideTimes.z`, or at `aEndSideTimes.x > 0.5`: `isActive ? uTimeSeconds : aEndSideTimes.w`). Cull expired segments in `vertSrc` when `uFadeDurationSeconds > 0.0 && aEndSideTimes.w <= uTimeSeconds - uFadeDurationSeconds`.
     - In `fragSrc`: when `uFadeDurationSeconds > 0.0`, compute `age = uTimeSeconds - vTime`, `discard` if `age >= uFadeDurationSeconds`, and apply quadratic fade `k = clamp(1.0 - age / uFadeDurationSeconds, 0.0, 1.0); alpha = min(0.92, uLineAlpha * 1.5) * (k * k);`, outputting premultiplied `vec4(vColor, 1.0) * alpha`. Pass `uFadeDurationSeconds` in `Map::draw()`.
  4. **`resources/track1.geom`, `resources/track1.frag`, & `TrackLayer::draw()` (selected tracks):**
     - `track1.vert` already outputs `vTime`. Pass `out float gsTime;` from `track1.geom` (`vTime[1]` / `vTime[2]`), return early if `uFadeDurationSeconds > 0.0 && vTime[2] <= TIME_SECONDS - uFadeDurationSeconds`, and apply the matching quadratic fade in `track1.frag`. Pass `uFadeDurationSeconds` in `TrackLayer::draw()`.
  5. **`src/MainWindow.h` & `src/MainWindow.cpp`:** Add `Colouring → Comet-Tail / Fading Wake Trails` submenu (`setToolTipsVisible(true)` + inline written explanation + exclusive duration actions), and initialise `TrackLayer::setCometFadeSeconds(_colourConfig.cometFadeSeconds)` in `MainWindow` constructor.

### Feature 3: Hotkey Quick-Reference Cheat Sheet (`?`) & Written Menu Explanations
- **Goal:** Toggle a centred, basemap-contrasting shortcuts overlay on `_glWidget` via **`?`** or `View → Keyboard Shortcuts Cheat Sheet (?)`, plus written menu tooltips (`setToolTipsVisible(true)`) and a `View → Hotkeys Reference` submenu explaining every shortcut and mode in writing.
- **Architecture:**
  - `CheatSheetOverlay` (`QFrame` child of `_glWidget`, auto-centred via `eventFilter` on resize, click or `?` / `Esc` to close), styled dark/light to match the active basemap.
  - Use a single `QShortcut(QKeySequence(Qt::Key_Question), _playbackWidget)` (`Qt::ApplicationShortcut`)—never bind `Shift+/` separately or Qt emits `activatedAmbiguously()`.
  - Document all hotkeys (`Space`, `R`, `-` / `=`, `J / K / L`, `?`, pan/zoom/select/legend-drag) in both the overlay and `View → Hotkeys Reference`.

### Feature 4: Zoom Out Dynamically to Follow Tracks
- **Goal:** Optional **zoom-out-only** camera mode that automatically zooms out if active markers approach the viewport edge, keeping the outermost marker at least **~1/3 to 1/2 cm** (~14–20 logical pixels on a laptop display) inside the window edge.
- **Strict Constraints (Specified by Milan):**
  1. **Zoom-out only:** Never snaps or zooms back in during playback.
  2. **Tight laptop edge buffer:** ~14–20 logical pixels (~1/3–1/2 cm), not 10–15%.
  3. **Mutually exclusive with `Current View Area Percentiles (Dynamic Zoom)`:** Put **Current View Area Percentiles**, **Zoom Out Dynamically to Follow Tracks**, and **Neither** inside the **same mutually exclusive menu group** so only one (or neither) can be active at once.
  4. **GPS Gap safety:** Ignore active markers inside GPS gap jumps so signal glitches never force a continent-wide zoom-out.

### Feature 5: Longer-Term Brainstorm Backlog
- Smooth camera bookmarks (`1–9` keys), 16:9 clean-frame presentation preset, live on-map scale bar (`m` / `km`), binary disk cache for fast startup on 2,358+ GPX files, spatial grid for `ViewportPercentiles`, activity filter (`Cycling` / `Walking` / `All`), gentle `<ele>` slope smoothing, and split-screen basemap comparison wipe.

---

## 5. Build System & Architecture Reference

- **Dependencies:** Pure **Qt 6** (`widgets`, `opengl`, `openglwidgets`, `network`, `xml`, `core5compat`) + header-only **`glm`** (Cinder is *not* used).
- **Project File:** `xcode/RunParticles.pro` (`TARGET = RunParticlesPlus`, `CONFIG += c++17`, `ICON = ../resources/RunParticles.icns`, `RESOURCES += ../resources/resources.qrc`).
- **Real `resources/` Files:** `resources.qrc`, `make_icon.swift`, `about.html`, `quad.vert`, `flat.vert`, `flat.frag`, `label.frag`, `osmTile.frag`, `track1.vert`, `track1.geom`, `track1.frag`, `viewportGlow.frag` (plus inline `ensureBatchShader()` in `src/Map.cpp`).
- **Cloud Build (`.github/workflows/build-mac.yml`):**
  - Uses `runs-on: macos-15` (`arm64`) because `macos-latest` (`macos-26`) suffered multi-hour runner acquisition outages in Dec 2026.
  - Runs `swift resources/make_icon.swift resources/RunParticles.icns`, replaces `xcode/RunParticles.pro`'s legacy `/Users/dal/Documents/cinder/Cinder/include` path with `$(brew --prefix glm)/include` via `sed`, runs `qmake` + `make`, bundles with `macdeployqt`, ad-hoc signs, and uploads `RunParticlesPlus-macOS.zip`.

---

## 6. Critical Technical Gotchas (Do Not Re-Introduce!)

1. **Quit Crash (`__cxa_finalize_ranges`):** Never declare `QOpenGLVertexArrayObject`, `QOpenGLBuffer`, `QOpenGLShaderProgram`, or `QOpenGLTexture` as by-value `static` objects—always heap-allocate with `new` pointers so destructors do not run after `QGuiApplication` exits.
2. **Apple OpenGL 4.1 GLSL Strictness:** Avoid `?:` ternary operators on `vec2`/`vec3`/`vec4` in shaders; always guard `normalize()` against zero-length vectors.
3. **Qt 6 `qsizetype` & `QAtomicInt`:** Cast `int(qvec.size())` inside `std::min` / `std::max`. `QAtomicInt` uses `.storeRelaxed(...)` / `.loadRelaxed()` (not `.store()`), and `QWidget::update` needs `QOverload<>::of(&GLWidget::update)` in `connect()`.
4. **Performance:** Never read `QSettings()` inside per-frame or per-track draw loops (cache values in static atomics/members when updated via menus).
5. **`Types.h` Invariants:** `LonLat` inherits `Vec2d` with `.lat()`/`.lon()`; `Track` needs `static const quint16 classVersion;` and `QString sourceFilePath;`; `TrackPoint::time` must remain `qint64`; `Path` is `QVector<PathPoint>`; `DeferredRequest` has `DeferredRequest();` (in `Types.cpp`), inline `~DeferredRequest() {}`, `std::atomic<int> status;`, `QString error;`, and `inline` `Vec2d` stream operators.

---

## 7. Current State & Immediate Checklist for AI Studio Build

- **Verified & Implemented (Ready for Single macOS Build):**
  - **App Icon Fix (`xcode/RunParticles.pro`, `resources/make_icon.swift`):** Updated `ICON` and `appIcon.files` in `xcode/RunParticles.pro` to `../resources/RunParticles.icns` so `qmake` bundles the CI-generated 4-quadrant icon instead of the legacy `xcode/RunParticles.icns`, and updated `resources/make_icon.swift` to also refresh `assets/RunParticles.iconset/icon_128x128.png` for the About dialog.
  - **Feature 1 — 24-Hour Clock ("Time-of-Day") Mode (`src/TrackColourEngine.h`, `src/TrackLayer.h/.cpp`, `src/Map.h/.cpp`, `src/PlaybackWidget.h/.cpp`, `src/GLWidget.h/.cpp`, `src/MainWindow.h/.cpp`):**
    - Added checkable `View → 24-Hour Clock (Time-of-Day) Mode` (persisted under `"playback/timeOfDayMode"`) with tooltip and inline hint.
    - Tracks keep track-local `PathPoint::time` and shift by `_timeOffsetSeconds` (local clock start time) in `duration()`, `appendBatchSegments()`, `draw()`, and `activeParticlePosition()` with zero re-projection overhead.
    - Added `Map::recomputeDuration()`, `HH:MM:SS` readout in `PlaybackWidget` when 24-Hour Clock Mode is active, and `"512x"`, `"1024x"`, `"2048x"` playback speeds.
  - **Feature 2 — Comet-Tail / Fading Wake Trails (`src/TrackColourEngine.h`, `src/TrackLayer.h/.cpp`, `src/Map.cpp`, `resources/track1.geom`, `resources/track1.frag`, `src/MainWindow.h/.cpp`):**
    - Added `Colouring → Comet-Tail / Fading Wake Trails` (`Off (Permanent Trails)`, `5 Minutes`, `15 Minutes`, `30 Minutes`, `1 Hour`, `2 Hours`, persisted under `"colouring/cometFadeSeconds"` and cached in a lock-free `std::atomic<double>`).
    - Implemented early vertex/geometry culling and smooth quadratic wake fade (`min(0.92, uLineAlpha * 1.5) * k^2`) in both `Map.cpp`'s merged batch shader and `track1.geom`/`track1.frag` for selected tracks.
  - **Feature 3 — Hotkey Quick-Reference Cheat Sheet & Written Explanations (`src/MainWindow.h`, `src/MainWindow.cpp`):**
    - Added `CheatSheetOverlay` (centred, dark/light basemap-contrasting card on `_glWidget`, auto-recentred on resize, dismissible via `?`, `/`, `Esc`, or clicking the card).
    - Added `CheatSheetKeyFilter` on `qApp` so both **`/`** and **`Shift+/` (`?`)** reliably toggle the overlay on macOS (without `QShortcut` ambiguity and without intercepting keys in dialogs or editable text fields), and **`Esc`** closes it.
    - Added checkable `View → Keyboard Shortcuts Cheat Sheet (? / /)`, `View → Hotkeys Reference` submenu, and written menu tooltips (`setToolTipsVisible(true)`).
  - **Feature 4 — Zoom Out Dynamically to Follow Tracks (`src/TrackColourEngine.h`, `src/TrackLayer.h/.cpp`, `src/GLWidget.h/.cpp`, `src/MainWindow.h/.cpp`):**
    - Added mutually exclusive `View → Dynamic Zoom Mode` submenu (`Neither`, `Current View Area Percentiles (Dynamic Zoom Colouring)`, `Zoom Out Dynamically to Follow Tracks (Zoom-Out Only)`), synchronised with `Colouring → Speed, Slope & Elevation Scaling` and persisted under `"view/dynamicFollowZoom"`.
    - Strictly zoom-out only during forward playback with a tight `18.0` logical-pixel (~0.45 cm) inner edge buffer, smooth easing on larger jumps, and automatic GPS-gap exclusion (`skipGaps = true`).
  - **Cleanups (`src/MainWindow.h`, `src/MainWindow.cpp`):** Confirmed `MainWindow::slotTrackFileLoaded` uses `.storeRelaxed(request->status.load())` and fixed the two `-Wmismatched-tags` `struct` forward declarations in `MainWindow.h`.
- **Immediate Next Steps:**
  1. Push these changes to GitHub in **one commit** (without `[skip ci]`) so GitHub Actions builds `RunParticlesPlus-macOS.zip` once for all changes.
  2. Download `RunParticlesPlus-macOS.zip` from GitHub Actions and verify:
     - Updated 4-quadrant app icon (in Finder, Dock, and About dialog)
     - Pressing **`/`** or **`Shift+/` (`?`)** toggles the centred Keyboard Shortcuts overlay, and **`Esc`** or clicking it closes it
     - `View → 24-Hour Clock (Time-of-Day) Mode` with `HH:MM:SS` clock readout and `512x` / `1024x` / `2048x` speeds
     - `Colouring → Comet-Tail / Fading Wake Trails` (`5m`–`2h` and `Off`) on both unselected and selected tracks
     - `View → Dynamic Zoom Mode → Zoom Out Dynamically to Follow Tracks` (zoom-out only at ~18 px from window edge, mutually exclusive with `Current View Area Percentiles`)
  3. After verification, pick any desired items from Section 4 Feature 5 (Longer-Term Brainstorm Backlog).
