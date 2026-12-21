# Roadmap

Goal: modernize this HDRMerge fork, first the build and toolkit, then a refreshed
look with dark mode and themes. The project stays in C++ and Qt: the value is in
LibRaw, Exiv2 and Qt, and staying close to upstream keeps fixes portable both ways.

Each phase should leave the app working and CI green. Tick items as they land.

## Phase 0: Local development environment

- [x] MSYS2 UCRT64 toolchain with the same packages as CI, plus gdb
- [x] `scripts/fetch-alglib.sh` and `third_party/alglib/`
- [x] `CMakePresets.json` with `debug` and `release`
- [x] VS Code tasks (build, sample merge) and launch configs (GUI, CLI under gdb)
- [ ] Rewrite `INSTALL.md` for the current build (MSYS2 on Windows, apt on Linux)

## Phase 1: Build health

- [ ] Bring the unit tests back: enable `find_package(Boost ...)` or move the
      tests to a framework that needs no extra dependency (Catch2, doctest),
      register them with CTest and run them in CI
- [x] Raise the C++ standard to C++17 with `CMAKE_CXX_STANDARD` instead of the
      hard-coded `-std=c++11` flag (done with the Qt6 move)
- [ ] Fix compiler warnings under `-Wall` so new ones stand out

## Phase 2: Qt5 to Qt6

Qt5 has reached end of life. The build is now Qt6 only.

- [x] CMake: `find_package(Qt6 ... Core Widgets Concurrent)`, link `Qt6::...`,
      CMake 3.16 minimum; `build.yml` uses `qt6-base` and `windeployqt6`
      (Windows) and `qt6-base-dev` (Linux)
- [x] `QRegExp` in `ImageIO.cpp` → `QRegularExpression`
- [x] `QLayout::setMargin(0)` → `setContentsMargins(0, 0, 0, 0)`
- [x] `QtConcurrent::run` member-function argument order
- [x] `QDateTime::fromTime_t` → `fromSecsSinceEpoch`, `QActionGroup` include,
      `QMouseEvent::x()/y()` → `position()`, `QLibraryInfo::path`
- [x] `QApplication(argc, argv, false)` no longer exists: headless runs use
      `QCoreApplication`
- [x] Verified against the Qt5 build on the sample brackets: HDR data
      byte-identical; the thumbnail is 170 rows instead of 171 (Qt6 rounds
      `scaledToWidth` instead of rounding up) and the preview JPEG's DPI
      field differs
- [ ] Confirm the Linux CI job on GitHub (only Windows was tested locally)
- [ ] Translations: they were never compiled under Qt5 either. Enable
      `qt_add_translations`, refresh `hdrmerge_es.ts` with `lupdate` and embed
      the `.qm` under `:/translators`
- [ ] Check high-DPI rendering of the preview and icons (Qt6 enables it by default)

## Phase 3: Visual refresh

- [ ] Use the Fusion style on every platform (`QApplication::setStyle("Fusion")`)
- [ ] Add a stylesheet (`.qss`, CSS-like) loaded from resources, with a dark
      palette as the first theme
- [ ] Replace the PNG tool icons (move, brush, eraser) with SVGs, add icons to
      toolbar and menu actions; recolor them per theme
- [ ] Review controls: sliders with a value box for brush radius and other
      numeric options where a slider reads better than a spin box
- [ ] Spacing, margins and grouping in the dialogs

## Phase 4: Themes

- [ ] Theme menu: System, Light, Dark
- [ ] Follow the OS light/dark setting when set to System (Qt6 `QStyleHints::colorScheme`)
- [ ] Custom accent and background colors, stored with `QSettings`
- [ ] Stylesheet as a template with color variables, so every theme shares one file

## Later (not committed)

- Windows installer or MSIX in CI instead of the zip artifact
- QML/Qt Quick front end, if the widget-based UI becomes the limit
