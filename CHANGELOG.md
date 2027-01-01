# Changelog

## EasyGen 2.0.6

### Terrain layers

- Added a per-layer **Steps** setting in the Layers/Paint panel for footstep surfaceparms such as `grasssteps`, `snowsteps`, `woodsteps`, `metalsteps`, `gravelsteps`, `carpetsteps`, `roofsteps`, `nosteps`, or no surfaceparm. Blend shaders use the higher layer's setting. Project format version 7 saves the setting; older projects keep the previous template defaults.

### Models

- Model files loaded from arbitrary folders now export as clean game-relative paths for manual placement and tree-planter `misc_model` entities. The absolute prefix is trimmed to the last `models/...` component, with fallbacks to the texture root, a known game root folder, or `models/<filename>`.
- Project files now store both the game-relative model path and the original source path (format version 8), so models loaded from outside the game folder reload correctly after closing and reopening EasyGen. If a model cannot be found, its placed instances are preserved as placeholders and relink automatically when the same model is loaded again.

### Terrain size

- Terrain size changes now preserve the existing heightfield and layer painting by default. **Preserve terrain shape** keeps hills when extending the terrain (new area is filled with Origin Z), and **Preserve painting** keeps layer painting in place. The two options can be toggled independently. Existing terrain always stays at the same world coordinates; X/Y alignment chooses which side new area is added to or cropped from.

### UI

- **Export Shader Only** now opens a template chooser with Standard, Q3Map2, and WolfET options instead of silently using the current export template.
- Version bumped to 2.0.6.

## EasyGen 2.0.5

### Fixes

- Exported shader texture scale now matches the EasyGen viewport for the Standard, Q3Map2, and WolfET templates. Terrain surfaces are compiled with a `common/terrain` UV base of world/32, so every layer now gets `tcmod scale 32 / textureScale` regardless of its texture dimensions. This fixes layers that were still scaled differently from each other.
- Per-layer texture scale is now independent of the legacy global reference scale when shaders are exported.
- Projects opened on another computer now relocate a missing material output root and texture root to the resolved reference map's game folder or the project folder instead of failing on a path from the old machine. The export dialog also has a Browse button for the material root, and shader export errors now report folder creation problems explicitly.

### Export

- Added "Export Shader Only" to the export dialog, the File > Export menu, and the Export tool panel to regenerate the shader file without rewriting the map or alphamap.

### UI

- Added a Windows XP Luna-inspired theme with the system Tahoma font when available.
- Version bumped to 2.0.5.

## EasyGen 2.0.4

### Terrain layers

- Added a per-layer texture scale slider and Fit button to the Layers panel. Each layer can now tile its texture independently instead of sharing one global scale.
- Per-layer texture scale is saved in projects and applied to standard, Q3Map2, and WolfET shader exports.
- Project files now use format version 6; older projects load with their previous global texture scale applied to every layer.

### Undo

- Tree planter strokes, model placement, removal, and transform edits now participate in undo/redo.

### Terrain painting

- Layer painting now evaluates the whole brush stroke and refuses only vertex changes that would leave a triangle with three distinct layers in the final stroke result. EasyGen only supports one- and two-layer shaders, so such triangles cannot be blended correctly. Painting a complete triangle to a new layer works; a partial stroke that would leave three layers is skipped.
- Existing projects are checked on open. Three-layer triangles are repaired by moving the highest-index vertex to the middle layer, and the project is marked modified so the fix can be saved. The automatic repair is undoable with Ctrl+Z.
- Version bumped to 2.0.4.

## EasyGen 2.0.3

### Tree planter

- Added a Tree Planter brush to the Models tab: select one or more loaded MD3 models and drag in the viewport to scatter them.
- Supports single or random-range scale, optional random yaw, plant radius, density, minimum spacing, and maximum slope.
- Planted models snap their base to the terrain and are skipped on steep slopes, outside terrain bounds, or too close to existing models.
- Added generated 3D thumbnails for MD3 assets in the planter model list and the selected-model editor.
- Added a Model Browser that lists MD3 models from loose files and `.pk3` archives, previews them with their textures, and loads selected models in bulk.
- Model shader paths under `models/` are now resolved by the texture library.
- `.pk3` scanning now also checks immediate subfolders and the parent of a `textures`/`models` root, so models are found when Texture root points at `textures` or the game install folder.
- The Model Browser displays the active Texture root and explains when no models were found.

### Fixes

- Texture browser previews now load correctly when the texture root points directly at a `textures` folder, and thumbnails are downscaled to reduce GPU memory use.
- Texture listing now scans only the `textures` tree (loose files and `.pk3` entries) instead of every directory under the root.
- Thumbnails are generated only for visible rows and the cache evicts the least recently used entries.
- Soft painting now uses smoothstep feathering and interleaved-gradient-noise dithering, with a softer default edge.
- Fixed terrain layer blending in the viewport: the second layer pass was rejected by the default depth test, so only the first layer was visible.
- Texture lookup can also use a `.pk3` file directly as the texture root.
- Added Browse buttons next to the Texture root field in Preferences and Layers, sized to stay inside the panel.
- Version bumped to 2.0.3.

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
