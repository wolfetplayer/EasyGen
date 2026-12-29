EasyGen
=======

Terrain generator for Quake 3 engine games, originally by Francesco Bancalà.

## Portable build (Phases 1-2)

The new portable core, CLI and SDL2/ImGui editor build with MSYS2 MinGW. The legacy MFC application is still available as an opt-in build.

Requirements:

```sh
pacman -S --needed \
  mingw-w64-x86_64-gcc \
  mingw-w64-x86_64-cmake \
  mingw-w64-x86_64-make \
  mingw-w64-x86_64-SDL2 \
  mingw-w64-x86_64-zlib
```

Configure, build and test from the repository root:

```sh
cmake --preset mingw-debug
cmake --build --preset mingw-debug
ctest --preset mingw-debug
```

For a release build use `mingw-release` in place of `mingw-debug`.

The MinGW build copies `SDL2.dll`, `zlib1.dll`, `libwinpthread-1.dll`, `libgcc_s_seh-1.dll` and `libstdc++-6.dll` next to the executables, so the editor and CLI can be launched without adding MSYS2 to `PATH`.

Report a map's contents:

```sh
build/mingw-debug/cli/easygen-cli.exe report path/to/map.map
build/mingw-debug/cli/easygen-cli.exe report path/to/map.map --json
build/mingw-debug/cli/easygen-cli.exe mesh path/to/map.map
```

The reader currently handles classic plane brushes, `brushDef`, `brushDef2`, `brushDef3`, `patchDef2`, `patchDef3`, entity key/value pairs, comments and quoted strings. Unknown blocks are reported as warnings instead of being skipped silently.

## Reference editor

Launch the editor with a reference map:

```sh
build/mingw-debug/app/easygen.exe --map "C:/path/to/sv_barn.map"
```

The editor loads the map's brush and patch geometry, tessellates it for rendering, hides utility/sky surfaces by default, and fits an editable terrain grid to the reference's ground-level footprint. It currently supports:

- reference layer visibility, wireframe, opacity and utility/sky filtering
- left tool rail, contextual inspector, top toolbar, bottom status bar, viewport overlays and in-app controls help
- manual terrain size: Width X/Y, Origin X/Y/Z and Cells X/Y, applied with `Apply Size`
- terrain raise, lower, smooth and flatten sculpting
- terrain flip/mirror/enlarge, locked and aligned resize, max-height and origin tools
- triangle diagonal swap, per-triangle exclusion and excluded-triangle overlay
- non-destructive modifier stack (hill, sphere, cone, noise, scale, level, smooth, terrace, erosion) with placement, Add/Compare/Replace modes and live preview
- legacy `.mdf` modifier script loading with the documented opcodes and setup flags
- per-vertex layer painting with up to 256 layers, height posterization, an editable palette and a thumbnail texture browser with search, `.pk3` entries, drag-and-drop and missing-texture validation
- texture lookup from loose files or `.pk3` archives, with blended textured terrain preview
- MD3 model loading, placement, transform editing, rendering and `misc_model` export; reference map models are loaded automatically when found
- `.egn` project save/open with undo/redo, unsaved-change prompts, 30-second autosave recovery and a recent-project list
- legacy EasyGen 1.4 `.egn` project import for terrain, alphamap and material layers
- BMP heightmap import/export with target grid mapping, vertical scale, clipping and smoothing, plus standalone PCX alphamap import/export
- existing terrain import from `.map` `func_group` terrain, including alphamap and shader texture lookup
- tabbed Map/Material/Shader export dialog with standard/q3map2/WolfET shader templates, editable shader preview, thin mesh, all-triangles, player start, Q3TA flags, gridsize, skybox and insert-into-existing options
- PCX alphamap, generated metashader and vertex-remap keys
- texture/flat/alphamap/wireframe views, quad/tri frames, culling, smooth shading, axes, steep-triangle overlay, player camera and a preferences dialog
- brush falloff preview, raise/lower invert, flatten-height picker, X/Y symmetry, height mask and numeric brush readout
- optional `sv_barn.map` integration tests

For a map with textures in pk3 archives, point the editor at them:

```sh
build/mingw-debug/app/easygen.exe --map "C:/path/to/sv_barn.map" \
  --texture-root "C:/path/to/Main" \
  --layer-textures "wood/wood_m05a_usata,wood/wood_m05a_usata_dm,wood/wood_m19a,props/barrel_m01"
```

The layer texture paths and texture root can also be edited in the panel. Use `Paint Layer` as the tool, select a layer, and left-drag to paint it. The terrain material export writes the `.map`, the PCX alphamap and the `.shader` file; the top faces use `common/terrain` so q3map2 applies the generated metashaders from the alphamap.

Controls: `WASD`/arrows fly, `Q`/`E` or `PageUp`/`PageDown` move down/up, right-drag looks, middle-drag pans, wheel moves forward/back, `Shift` flies faster, `Ctrl` flies slower, left-drag sculpts or paints depending on the selected tool. `Ctrl+Z`/`Ctrl+Y` undo and redo; `Ctrl+S` saves the project. Fly speed is adjustable in the panel.

Remaining limits: reference-to-terrain snapping and building-footprint tools are not implemented yet; the compile pipeline is still pending.

To include the optional real-map integration test:

```sh
cmake --preset mingw-debug -DEASYGEN_SVBARN_MAP="C:/path/to/sv_barn.map"
cmake --build --preset mingw-debug
ctest --preset mingw-debug
```

The legacy MFC build is preserved under `legacy/` and requires MSVC with the MFC component installed:

```sh
cmake -S legacy -B build/legacy -G "Visual Studio 18 2026" -A Win32
cmake --build build/legacy --config Release
```

The editor now covers the portable map reader, CLI, tessellation, reference editor, terrain sculpting, layer painting, modifiers, model placement, texture preview, project persistence, heightmap/alphamap I/O, map/PCX/shader export and tests. Reference alignment tools and the compile pipeline are the next phases.

Dear ImGui 1.92 is vendored under `third_party/imgui` under its MIT license. `stb_image` is vendored under `third_party/stb`.

NOTE
======
This program was originally created by Francesco Bancalà and due to him releasing the source we can now continue his work.

Original website: http://www.webalice.it/bancala/

Included are his last notes which came with the source.

======

Hello,
	
maybe it's late but since I was asked lately, I'm gladly releasing the
EasyGen 1.42 popular terrain editor source code. Yay!

Nevertheless, the source is awkard. I really hope you'll manage to find it
useful, despite the many "WTF is this? Why in the name of God this was made this
way rather than in the elegant flawless typical way everyone is doing it?"

The answer is that this was my only and last big project in VC++ and I
didn't have the time to study all the stuff, I only wanted to get the editor
done because I loved Quake and more than that level editing! Luckly I liked
also solo-programming[1] and so I combined all this stuff toghether.

[1] definition of solo-programming: you do program alone without confronting
with others, so you end up making terrible mistakes or wasting time to do a
thing that would have required less than half of the time if done using a 3rd
party library for example.

I'm sorry if you hoped to find real useful information about compiling and
the source itself in here, but the reality is I don't remember a thing, too many
years and videgames has passed since. Things I remember:

	- I think I used VC6.0
	- I used a library to load images, BTNexgenIPL32
	- math/algebra stuff comes from my previous programming exercises just 4 fun
	- ... anything else you want to know, try to ask and I'll gladly answer if I
	know/remember the answer.

	Also please scan files for viruses, just in case.

	About licensing. Just do what you want with this code except hurting people.

Have fun!

Francesco Bancalà
bancaf@gmail.com
10 gen 2014, 21:33
--------------------------------------------------------------------------------
if you, unlike me, are a bitcoin millionaire, I accept donations :D
BTC: 12coA8JciHJ9QMYEnrVZhWaotQz72ty5v3

========================================================================
       MICROSOFT FOUNDATION CLASS LIBRARY : EasyGen
========================================================================

//
// Fixed
//

AppWizard has created this EasyGen application for you.  This application
not only demonstrates the basics of using the Microsoft Foundation classes
but is also a starting point for writing your application.

This file contains a summary of what you will find in each of the files that
make up your EasyGen application.

EasyGen.dsp
    This file (the project file) contains information at the project level and
    is used to build a single project or subproject. Other users can share the
    project (.dsp) file, but they should export the makefiles locally.

EasyGen.h
    This is the main header file for the application.  It includes other
    project specific headers (including Resource.h) and declares the
    CEasyGenApp application class.

EasyGen.cpp
    This is the main application source file that contains the application
    class CEasyGenApp.

EasyGen.rc
    This is a listing of all of the Microsoft Windows resources that the
    program uses.  It includes the icons, bitmaps, and cursors that are stored
    in the RES subdirectory.  This file can be directly edited in Microsoft
	Visual C++.

EasyGen.clw
    This file contains information used by ClassWizard to edit existing
    classes or add new classes.  ClassWizard also uses this file to store
    information needed to create and edit message maps and dialog data
    maps and to create prototype member functions.

res\EasyGen.ico
    This is an icon file, which is used as the application's icon.  This
    icon is included by the main resource file EasyGen.rc.

res\EasyGen.rc2
    This file contains resources that are not edited by Microsoft 
	Visual C++.  You should place all resources not editable by
	the resource editor in this file.

EasyGen.reg
    This is an example .REG file that shows you the kind of registration
    settings the framework will set for you.  You can use this as a .REG
    file to go along with your application or just delete it and rely
    on the default RegisterShellFileTypes registration.



/////////////////////////////////////////////////////////////////////////////

For the main frame window:

MainFrm.h, MainFrm.cpp
    These files contain the frame class CMainFrame, which is derived from
    CFrameWnd and controls all SDI frame features.

res\Toolbar.bmp
    This bitmap file is used to create tiled images for the toolbar.
    The initial toolbar and status bar are constructed in the CMainFrame
    class. Edit this toolbar bitmap using the resource editor, and
    update the IDR_MAINFRAME TOOLBAR array in EasyGen.rc to add
    toolbar buttons.
/////////////////////////////////////////////////////////////////////////////

AppWizard creates one document type and one view:

EasyGenDoc.h, EasyGenDoc.cpp - the document
    These files contain your CEasyGenDoc class.  Edit these files to
    add your special document data and to implement file saving and loading
    (via CEasyGenDoc::Serialize).

EasyGenView.h, EasyGenView.cpp - the view of the document
    These files contain your CEasyGenView class.
    CEasyGenView objects are used to view CEasyGenDoc objects.



/////////////////////////////////////////////////////////////////////////////
Other standard files:

StdAfx.h, StdAfx.cpp
    These files are used to build a precompiled header (PCH) file
    named EasyGen.pch and a precompiled types file named StdAfx.obj.

Resource.h
    This is the standard header file, which defines new resource IDs.
    Microsoft Visual C++ reads and updates this file.

/////////////////////////////////////////////////////////////////////////////
Other notes:

AppWizard uses "TODO:" to indicate parts of the source code you
should add to or customize.

If your application uses MFC in a shared DLL, and your application is 
in a language other than the operating system's current language, you
will need to copy the corresponding localized resources MFC42XXX.DLL
from the Microsoft Visual C++ CD-ROM onto the system or system32 directory,
and rename it to be MFCLOC.DLL.  ("XXX" stands for the language abbreviation.
For example, MFC42DEU.DLL contains resources translated to German.)  If you
don't do this, some of the UI elements of your application will remain in the
language of the operating system.

/////////////////////////////////////////////////////////////////////////////
