# RunParticlesPlus

**RunParticlesPlus** is an Apple Silicon / macOS-friendly fork of Doug Letterman's open-source C++, Qt 6, and OpenGL GPS track animator, [`dal/RunParticles`](https://github.com/dal/RunParticles).

Active development takes place in [**`sindark/RunParticlesPlusBuildMode`**](https://github.com/sindark/RunParticlesPlusBuildMode) using Google AI Studio Build mode (continuing from the earlier `sindark/RunParticlesPlus` repository).

It is designed to load and smoothly animate large personal GPS archives (thousands of `.gpx` and `.fit` tracks) in real time for exploration and screen-captured visualisations, with selectable web basemaps, analytical track colouring, 24-hour time-of-day playback, comet-tail fading trails, dynamic view-area percentiles, dynamic zoom-out track following, a live draggable in-map legend, GPS gap filtering, and customisable markers.

---

## Key Features

### 1. Selectable XYZ Basemaps (`Basemap` menu)
- Modern HTTPS tile fetching with proper `User-Agent` headers, redirect support, and format-agnostic decoding (`PNG`, `JPEG`, `WebP`) via `QImage::loadFromData`.
- Built-in presets:
  - `No Basemap (Black Background)` / `No Basemap (White Background)`
  - `OpenStreetMap (Dark Inverted)` / `OpenStreetMap (Colour)`
  - `Google Aerial (XYZ)` / `Google Aerial + Labels (XYZ)`
  - `Esri World Imagery (Satellite)`
  - `OpenTopoMap`
  - `CARTO Dark Matter (API Key)`
  - `Google Aerial (Official Map Tiles API + Key)`
  - `Custom XYZ URL`
- Shader controls in `osmTile.frag` for natural colour vs. dark inverted greyscale (`uColorMode`) and adjustable tile brightness (`25%–100%`).

### 2. Analytical & Automatic Track Colouring (`Colouring` menu)
- **Modes:**
  - `By Activity Type`
  - `One Colour per Track` (`Most Visually Distinct`, `All RGB Colours Randomly`, `Pastels`, `Neon`, `Warm Sunset`, `Cool Ocean`, `Earth & Forest`, plus `Consistent Colour per Track Name` & `Reshuffle`)
  - `By Speed (km/h)`
  - `By Slope / Grade (%)`
  - `By Elevation (m)`
- **Scaling Options:**
  - `Whole Dataset Percentiles (P10–P90)` — calculated across all loaded GPS samples
  - `Current View Area Percentiles (Dynamic Zoom)` — dynamically recalculated (`180 ms` debounced) from only the GPS points inside the visible map viewport
  - `Absolute Range` — manual min/max bounds
- **Colour Ramps:**
  - `6-Band Discrete` vs. `Smooth Gradient`
  - `Classic Rainbow` vs. `Rocket Pop Mode (Blue-White-Red)` (median anchored at pure white)
- **Comet-Tail / Fading Wake Trails:** Smoothly fades older trail segments behind moving markers over `5 Minutes`, `15 Minutes`, `30 Minutes`, `1 Hour`, or `2 Hours` (or `Off` for permanent trails).

### 3. 24-Hour Clock ("Time-of-Day") Mode & Playback Controls (`View` menu)
- `View → 24-Hour Clock (Time-of-Day) Mode` aligns every track to its real local start time (`00:00:00`–`24:00:00`), displays the clock as `HH:MM:SS`, offers an optional clean on-map local clock readout (`View → Show On-Map Local Clock (24-Hour Mode)`), and adds `512x`, `1024x`, and `2048x` speeds alongside `1x`–`256x`.
- Global hotkeys: `Space` (play/pause), `R` (pause and reset to `00:00:00`), `-` / `=` (`+`) to step playback speed with a 3-second on-map readout, `J` / `K` / `L` (reverse / pause / forward), and `?` or `/` to toggle the centred **Keyboard Shortcuts Cheat Sheet** (`Esc` or click to close).

### 4. Dynamic Zoom Modes (`View → Dynamic Zoom Mode`)
- Mutually exclusive camera/scaling group letting you choose **Neither**, **Current View Area Percentiles (Dynamic Zoom Colouring)**, or **Zoom Out Dynamically to Follow Tracks (Zoom-Out Only)**.
- **Zoom Out Dynamically to Follow Tracks** smoothly zooms out whenever active markers approach within ~18 logical pixels of the window edge, never zooms back in during playback, and ignores GPS gap teleports.

### 5. Live Legend Dialog & In-Map Legend Overlay
- **Legend Dialog:** Explicitly states whether thresholds reflect `Whole dataset percentiles` or `Current view area percentiles`, shows selectable legend rows, and provides a one-click `Copy Legend Text` box formatted safely for YouTube descriptions (using `under`, `over`, `–`, and `→` with no `<` or `>` characters).
- **In-Map Legend Overlay:** Optional live legend card rendered directly inside the map viewport with corner presets (`Top-Left`, `Top-Right`, `Bottom-Left`, `Bottom-Right`), automatic dark/light card styling based on the active basemap, and click-and-drag custom placement.

### 6. GPS Gap Filter (`Colouring` / GPX Import)
- Suppresses straight jump lines larger than a configurable threshold (default `1000 m`) using raw GPS step distances and gap-preserving LOD simplification—cleaning up signal-loss teleports without removing legitimate straight streets when zoomed out.
- Optional `<trkseg>` break handling and `Hide Dots During GPS Gaps` toggle.
- `GpxHandler` parses `<ele>` (elevation), `<type>` (activity type), and `<trkseg>` breaks.

### 7. High-Speed Batched OpenGL Rendering
- **Merged Line Batch:** Visible unselected tracks are merged into a single `GL_TRIANGLES` buffer sorted by `timeStart` and extruded in a vertex shader (avoiding Apple M1's slow Geometry Shader emulation), with smooth per-fragment clipping at `uTimeSeconds` right behind each moving particle.
- **Instanced Marker Batch:** All active particle markers render in a single `glDrawArraysInstanced` draw call, keeping animation fluid even with 2,358+ simultaneous tracks.

### 8. Customisable Track Markers & Waypoint Markers (`Track Markers` & `Waypoint Markers` menus)
- **Track Markers:**
  - `Classic Dot (With Rim)`, `Soft Glowing Spark`, `Diamond`, `Union Flow Dutch Bike (Cobalt Blue)` (custom 128×128 sprite flipping with travel direction), `Walker`, and `None (Trails Only)`, with adjustable `Marker Size` (`0.25x–3.0x`).
- **Waypoint Markers:**
  - Imports waypoints cleanly from dedicated waypoint GPX files via **`File → Add Waypoint Files...`** or **`Waypoint Markers → Import Waypoint GPX File(s)...`** (or pure waypoint-only GPX files), while deliberately ignoring GaiaGPS's auto-attached `<wpt>` tags inside regular track GPX files so unwanted icons never clutter the map.
  - Matches imported waypoints to your loaded walks and rides via 3-tier syncing—exact UTC timestamp, `.fit` local-timezone offset, and a `250 m` spatial proximity fallback along any passing track—so waypoints still appear at the exact moment a track passes them even if recording was paused, edited later, or came from another app or session (with an optional **`Show Unmatched Waypoints (No Nearby Track)`** toggle for sites with no recorded track nearby).
  - Emulates GaiaGPS with high-contrast white circular badges and bold category-coloured rings (**`Show Coloured Circles Around Waypoints (GaiaGPS Style)`**, on by default):
    - **Established anchors (`💐`):** Blue = includes Common Milkweed, Red = everything else.
    - **Planting sites (`👣`):** Green = commercial seeds, Orange = gifted or field-collected seeds, Purple = Assisted Dispersal of Common Milkweed.
  - Defaults to **`Use Emoji from Imported GPX File`**, copying each waypoint's emoji directly from its GPX `<sym>` tag (falling back to `🌱`), or lets you override all waypoints with `🌱 Seedling`, `💐 Bouquet`, `👣 Footprints`, `🦋 Butterfly`, `📷 Camera`, `📍 Map Pin`, `⭐ Star`, `Classic Dot (Category-Coloured)`, or `None (Hide Waypoints)`, with adjustable `Waypoint Marker Size` (`0.25x–3.0x`).

### 9. Framing & Window Management
- Default startup view centred on Toronto from the Lakeshore to the Beltline Trail, plus `View → Centre on Toronto`.
- Non-overlapping 3-window startup layout (`Window → Arrange Windows (Non-Overlapping)`) tailored for live screen capture.

---

## Running on macOS (Prebuilt via GitHub Actions)

1. Open the **Actions** tab in [`sindark/RunParticlesPlusBuildMode`](https://github.com/sindark/RunParticlesPlusBuildMode) and select the latest successful **Build macOS** workflow run.
2. Download the **`RunParticlesPlus-macOS.zip`** artifact and unzip it to extract `RunParticlesPlus.app`.
3. On first launch, if macOS Gatekeeper warns about an ad-hoc signed app, **Control-click (or right-click)** `RunParticlesPlus.app` and choose **Open**.

---

## Building from Source

RunParticlesPlus depends only on **Qt 6** (`widgets`, `opengl`, `openglwidgets`, `network`, `xml`, `core5compat`) and header-only **`glm`** (Cinder is not required). Automated Apple Silicon (`arm64`) builds are configured in `.github/workflows/build-mac.yml` using Homebrew `qt` and `glm`, `qmake`, `make`, and `macdeployqt`.

---

## Project Continuity & Development Guide

Development conventions, feature design rationales, urban GPS lessons from published visualisations, technical gotchas, and the **AI Studio Build Handoff & Continuity Guide** are maintained in [`HANDOFF.md`](HANDOFF.md).

---

## Credits & Licence

- Upstream project: [`dal/RunParticles`](https://github.com/dal/RunParticles) by **Doug Letterman**.
- Licensed under the **GNU General Public License v3.0 (GPLv3)** — see [`LICENSE.txt`](LICENSE.txt) for details.
- Map tiles and imagery remain subject to the terms and attribution requirements of their respective providers (OpenStreetMap contributors, Esri, Google, CARTO, and OpenTopoMap).
