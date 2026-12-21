# HDRMerge (fork)

HDRMerge merges bracketed RAW exposures into a single floating-point DNG. This
is a fork of the original project; the work plan lives in
[docs/ROADMAP.md](docs/ROADMAP.md). Check it before starting a task and tick
items off as they land.

## Stack

- C++17 (`CMAKE_CXX_STANDARD`, required by Qt 6).
- Qt 6 Widgets (6.2 or later) for the GUI, plus Qt Concurrent for background
  work; UI is built in code, there are no `.ui` files. Headless runs create a
  `QCoreApplication` instead of a `QApplication` (see `Launcher::run`).
- LibRaw (RAW decoding), Exiv2 (metadata), zlib (DNG compression),
  ALGLIB (curve fitting; compiled from source on Windows), OpenMP (Release only).
- CMake + Ninja. CI in `.github/workflows/build.yml` builds Linux (apt) and
  Windows (MSYS2 UCRT64) and merges the sample brackets as a smoke test.

## Local build on Windows

Toolchain: MSYS2 at `C:\msys64`, UCRT64 environment, same packages as CI plus
`gdb`. ALGLIB source goes in `third_party/alglib/` (git-ignored).

```sh
bash scripts/fetch-alglib.sh            # once
```

```powershell
$env:PATH = "C:\msys64\ucrt64\bin;$env:PATH"
cmake --preset debug                    # once, or after CMakeLists.txt changes
cmake --build --preset debug            # incremental, only changed files
.\build\debug\hdrmerge.exe              # GUI
.\build\debug\hdrmerge-nogui.exe -v -o build\debug\merged.dng test\sample1.dng test\sample2.dng test\sample3.dng
```

- Presets live in `CMakePresets.json`: `debug` and `release`, output in
  `build/<preset>/`. Release enables OpenMP, so merges are much faster there.
- The executables need `C:\msys64\ucrt64\bin` on `PATH` to find Qt and the
  other DLLs; the VS Code tasks and launch configs already set it.
- VS Code: `Ctrl+Shift+B` builds Debug, `F5` builds and starts the GUI under
  gdb. clangd reads `build/debug/compile_commands.json`.
- After any change to the merge pipeline, run the sample merge above and make
  sure it still writes a non-empty DNG. Opening it in RawTherapee or darktable
  is the real check. `rt-test/` holds reference DNGs from earlier output variants.

## Code layout (`src/`)

- Entry: `main.cpp`, `Launcher.cpp` (parses CLI options; with `-o`, `-a` or
  `--batch` it runs headless, otherwise opens `MainWindow`).
- Core pipeline (no GUI dependency apart from QImage): `ImageIO` (load/save),
  `RawParameters` (LibRaw wrapper), `Image`, `ImageStack` (alignment, merge
  map, compose), `EditableMask`, `BoxBlur`, `Bitmap`, `Histogram`,
  `DngFloatWriter` + `TiffDirectory` (DNG output), `ExifTransfer` (Exiv2).
- GUI: `MainWindow`, `PreviewWidget` (preview + mask brush),
  `DraggableScrollArea`, `LoadOptionsDialog`, `DngPropertiesDialog`,
  `AboutDialog`, `FileSystem`.
- Resources: `data/resources.qrc` (icons in `data/images/`), Spanish
  translation in `data/hdrmerge_es.ts`.
- `hdrmerge-nogui` (Windows only) is the same code built with `NO_GUI`; it is
  shipped as `hdrmerge.com` for console use.

## Known issues

- Unit tests in `test/` never build: they depend on `Boost_FOUND`, but the
  `find_package(Boost ...)` line in `CMakeLists.txt` is commented out.
- Translations are never compiled: the `.ts` → `.qm` step in `CMakeLists.txt`
  is commented out, so `:/translators` is empty and the UI is always English.
- `INSTALL.md` is outdated (Qt 4 cross-compile notes, NSIS steps).
- Release builds show `-Wstrict-aliasing` and `-Wmaybe-uninitialized`
  warnings from ALGLIB's own sources; they are not from this code.

## Working rules

- Keep the CLI behaviour and DNG output compatible unless a roadmap item says
  otherwise; RawTherapee and darktable users depend on it.
- Keep CI green on both Linux and Windows. A change to dependencies or build
  flags must be applied to `build.yml` and `CMakePresets.json` alike, and the
  ALGLIB URL/checksum to both `build.yml` and `scripts/fetch-alglib.sh`.
- Commit messages follow the existing history: short English imperative
  subject, no type prefix.
