# EasyGen

EasyGen is a terrain generator and editor for Quake III engine games. This repository contains the portable SDL2/ImGui rewrite, the command-line map tools, and the preserved legacy MFC source.

Current version: **2.0.5**. Original EasyGen version: **1.42** by Francesco Bancalà.

## Build (MSYS2 MinGW)

Requirements:

- CMake 3.20+
- MSYS2 MinGW-w64 GCC, Make, SDL2, and zlib

Install the packages from an MSYS2 MINGW64 shell:

```sh
pacman -S --needed \
  mingw-w64-x86_64-gcc \
  mingw-w64-x86_64-cmake \
  mingw-w64-x86_64-make \
  mingw-w64-x86_64-SDL2 \
  mingw-w64-x86_64-zlib
```

Configure, build, and test:

```sh
cmake --preset mingw-debug
cmake --build --preset mingw-debug
ctest --preset mingw-debug
```

For a release build, use `mingw-release` in place of `mingw-debug`.

If you build from PowerShell instead of the MSYS2 shell, put the MinGW tools on `PATH` first:

```powershell
$env:PATH = "C:\msys64\mingw64\bin;" + $env:PATH
```

The build copies the required runtime DLLs next to the executables, so the editor and CLI can be launched without adding MSYS2 to `PATH`.

Build outputs:

```text
build/mingw-debug/app/easygen.exe
build/mingw-debug/cli/easygen-cli.exe
```

## Run

Launch the editor with an optional reference map:

```sh
build/mingw-debug/app/easygen.exe --map "C:/path/to/sv_barn.map"
```

Run the CLI tools:

```sh
build/mingw-debug/cli/easygen-cli.exe report path/to/map.map
build/mingw-debug/cli/easygen-cli.exe report path/to/map.map --json
build/mingw-debug/cli/easygen-cli.exe mesh path/to/map.map
```

## Features

- Reference map viewer with brush and patch geometry, texture lookup from loose files and `.pk3` archives
- Terrain sculpting (Raise, Lower, Smooth, Flatten, Noise, Terrace, Set Height, Inflate/Pinch, Erosion, Ridge/Carve), height/slope masks, soft-edged painting, brush presets, modifiers, heightmap import/export, and PCX alphamaps
- Non-destructive modifier stack with live preview and erosion
- Up to 256 terrain layers with per-layer texture scale and surface steps, posterization, and a thumbnail texture browser
- MD3 model browser for loose files and `.pk3` archives with textured previews, placement, rendering, `misc_model` export, and a multi-model tree planter with terrain snapping, spacing, slope limits, and scale ranges
- Terrain operations: flip, mirror, preserve-shape/painting/aligned resize, origin tools, triangle swap/exclude
- Existing terrain import from `.map` terrain brushes
- Tabbed Map/Material/Shader export dialog with standard, Q3Map2, and WolfET shader templates, plus shader-only re-export
- Project save/open, undo/redo, autosave recovery, recent files, and preferences
- Five UI themes, including a Windows XP Luna-inspired theme, adjustable UI scale, viewport overlays, and in-app controls help

Preferences are stored in `%APPDATA%\EasyGen\preferences.txt`. If that location is not writable, EasyGen falls back to `easygen_preferences.txt` next to the executable or in the current directory.

## Controls

- `WASD` / arrows: fly (cursor over viewport)
- `Q` / `E` or `PageUp` / `PageDown`: down / up
- Right-drag: look
- Middle-drag: pan
- Wheel: forward / back
- `Shift`: faster, `Ctrl`: slower
- Left-drag: sculpt or paint
- Hold `Ctrl` while sculpting: temporarily invert Raise/Lower, Inflate/Pinch, or Ridge/Carve
- `X`: toggle brush invert
- `Shift+Wheel`: brush radius
- `Ctrl+Wheel`: brush strength (Sculpt)
- `Ctrl+Z` / `Ctrl+Y`: undo / redo (hold to repeat)
- `Ctrl+S`: save project
- `Ctrl+O`: open project
- `Ctrl+N`: new project
- `F1`: controls

## Windows SmartScreen

SmartScreen warnings are expected for unsigned executables. The executable is not currently Authenticode-signed, so Windows has no trusted publisher or reputation to check.

For local development, choose **More info → Run anyway**. If the file was downloaded, `Unblock-File` can remove the Mark-of-the-Web, but it does not make the binary trusted.

For distribution, sign the release executable with a trusted code-signing certificate. `scripts/sign-windows.ps1` wraps `signtool.exe` from the Windows SDK:

```powershell
pwsh scripts/sign-windows.ps1 `
  -Exe build/mingw-release/app/easygen.exe `
  -CertificateThumbprint "<certificate-thumbprint>"
```

A self-signed certificate does not remove SmartScreen warnings for other users. The executable includes an application icon, version resource, and DPI-aware manifest, but code signing is required to establish publisher trust.

## Project files

EasyGen saves `.egn` project format v6. Older v2, v3, v4, and v5 projects and legacy EasyGen 1.4 `.egn` projects are still readable.

## Limitations

- Reference-to-terrain snapping and building-footprint tools are not implemented yet.
- The q3map2 compile pipeline is still pending.
- Legacy `.mdf` scripts are supported for compatibility but are not part of the modern modifier stack.
- Texture thumbnails are generated for loose files and `.pk3` entries, but the browser does not render thumbnails for unsupported image formats.

## Optional real-map test

```sh
cmake --preset mingw-debug -DEASYGEN_SVBARN_MAP="C:/path/to/sv_barn.map"
cmake --build --preset mingw-debug
ctest --preset mingw-debug
```

## Legacy MFC build

The original MFC application is preserved under `legacy/` and requires MSVC with the MFC component installed:

```sh
cmake -S legacy -B build/legacy -G "Visual Studio 18 2026" -A Win32
cmake --build build/legacy --config Release
```

## Credits

EasyGen was originally created by Francesco Bancalà. The portable rewrite continues his work. The original source and notes are preserved under `legacy/`.

- Original website: <http://www.webalice.it/bancala/>
- Dear ImGui is vendored under `third_party/imgui` under its MIT license.
- `stb_image` is vendored under `third_party/stb`.
