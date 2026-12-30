# Changelog

## EasyGen 2.0.2

### Sculpting

- Added a **Noise** brush that adds deterministic rough detail with the active radius, strength, falloff, symmetry, and height mask.
- Added **Terrace**, **Set Height**, **Inflate/Pinch**, **Erosion**, and **Ridge/Carve** brushes.
- Added a slope mask so sculpt brushes can be limited to a configurable slope range.
- Added soft-edged layer painting using deterministic edge dithering.
- Sculpt and paint strokes are now interpolated between mouse positions, so fast drags no longer leave gaps.
- Added a brush stabilizer to smooth cursor movement while dragging.
- Added `X` to toggle brush invert and holding `Ctrl` while sculpting to temporarily invert Raise/Lower, Inflate/Pinch, and Ridge/Carve.
- Added brush presets and persisted all brush settings in preferences.
- Sculpting no longer copies the full heightmap for Raise, Lower, and Noise strokes, and Smooth/Flatten only copy the affected region.
- Brush radius can now be adjusted up to 8192 with a logarithmic slider; `Shift+Wheel` changes radius and `Ctrl+Wheel` changes sculpt strength from the viewport.

### Fixes

- Viewport flight keys and mouse wheel now only affect the viewport when the cursor is over it; viewport actions also clear ImGui focus so WASD/arrows no longer type into fields or trigger UI navigation.
- Disabled ImGui keyboard navigation to prevent arrow keys from switching tabs or changing focused controls.
- Holding `Ctrl+Z`, `Ctrl+Shift+Z`, or `Ctrl+Y` now repeats undo/redo.
- Loading a reference map into an already-open project no longer resets the project terrain, camera, export settings, or saved model placement.
- Reference maps whose stored path no longer exists are now looked up next to the project file and in its `maps` folders, so projects moved between machines can find them automatically.
- Version bumped to 2.0.2.

## EasyGen 2.0.1

### Terrain size and grid editing

- Terrain size, origin, and cell-count fields now update the terrain live while dragging, instead of waiting for **Apply Size**.
- Replaced the Width X/Y, Origin X/Y/Z, and Cells X/Y inputs with sliders.
- Width X/Y sliders now cover 64–65536 with logarithmic scaling; Origin X/Y cover -65536–65536; Origin Z covers -16384–16384.
- `Ctrl+Click` any slider to type an exact value. Typed Width/Origin values outside the slider range are accepted.
- Changing these parameters no longer resets or refits the camera.
- Removed the Origin step field and the `-X/+X/-Y/+Y/-Z/+Z` buttons. The Origin sliders and **Get Origin From Reference** replace them.
- **Get Origin From Reference** now moves the terrain immediately.
- Fixed the terrain mesh appearing not to change when Cells X/Y was edited: the values were only applied after pressing **Apply Size**.
- Each slider drag is a single undo step. Cell count remains capped at 512 per axis (2 triangles and 2 exported brushes per cell).

### Background reference grid

- Added a **Grid** toggle to the View menu.
- Added a configurable grid step slider (8–2048, logarithmic, default 128).
- Added a configurable grid color picker.
- Grid visibility, step, and color are now saved in preferences.
- Clarified that the grid is a visual reference plane at Origin Z, not terrain geometry.

### Fixes

- Terrain resizing no longer changes the camera view.
- Version bumped to 2.0.1.

## EasyGen 2.0.0

- Portable SDL2/ImGui rewrite with terrain sculpting, painting, modifiers, heightmap import/export, project persistence, undo/redo, autosave recovery, MD3 models, and Map/Material/Shader export.
