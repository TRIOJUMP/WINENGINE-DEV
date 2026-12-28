# WinTools

`WinTools` is a standalone editor executable; it does not run as part of a game.
It opens on a Home menu. Choose **Animation** for the existing animation
workspace or **Entity / Level tools** for a separate engine-specific workspace;
both return to Home with the **Home** button or `Escape`, and their editor state
is retained while navigating. The Entity / Level workspace previews TMX maps,
lets you select map objects and place WinEngine runtime entities, and saves
those runtime objects through the existing `MapLoader` TMX serializer. Tiled
remains the map and tile-layer authoring tool; WinTools does not edit tilemaps.
Use **Create new project** or **File > Create new project** to start an empty
project. Use **File > Open spritesheet** or the toolbar button to browse for a
PNG, BMP, JPEG, TGA, GIF, PSD, HDR, or PIC image. Cut frames with the existing
`SpriteSheetCutter`, edit frame timing/pivots and add per-frame physics shapes.
Shapes store extensible semantic strings such as `hitbox`, `hurtbox`, `pushbox`,
`platform_collision`, and `interactive_zone`, alongside the exact
`win::physic::CollisionShapeData` geometry: Box, Circle, Capsule, Polygon, Line,
or Point. Drag/resize edits update that physics shape data.
The Animation panel manages multiple named clips in one `.wtproject.json`
project. Use **Create animation from image files** to select an ordered group;
WinTools asks where to save a packed PNG spritesheet and creates one frame per
selected image. A single image remains usable directly as a one-cell sheet.

Use **File > Create new entity** to create a `.wtentity.json` document. The
Entity panel stores the entity name, a reference to an existing animation
project, and an optional default clip. The project reference is saved relative
to the entity document when possible; clips and frame data remain in the
referenced project and are not duplicated. This editor document does not
instantiate runtime entities or load referenced clips automatically.

**File > Export cut frames as PNG** opens a Save dialog. Choose a folder and a
filename prefix such as `walk.png`; WinTools writes actual cropped images named
`walk_000.png`, `walk_001.png`, and so on. Exported rectangles reflect the
current frame edits. Export refuses to overwrite any existing frame image.

Use **File > Save animation as** (or the toolbar) to choose where to save the
separate versioned `wintools.animation` JSON document. It stores the spritesheet
reference, cutter settings, frame rectangles/durations/pivots, and per-frame
shapes; it is not a substitute for the exported PNG images. **File > Open
animation document** restores that document and its referenced spritesheet.
Animation documents are version 3 and support named, foldable frame shapes;
version 1 and 2 documents still load, with unnamed shapes assigned display
names. Documents may include comma-separated clip tags. Tags are labels copied into
`win::Animation::tags`, not gameplay events. The Cutter panel previews detected
rectangles as settings change; the canvas supports wheel zoom, middle-button
pan, and Reset view. The Animation panel stays visible separately from the
Cutter panel. The Home screen offers **Clear recent files**, which clears the
stored history without deleting project assets. Newly cut frames and imported image sequences use a
bottom-center pivot for a shared ground origin; existing document pivots are
preserved.
The `.wta.json`, `.wtproject.json`, and `.wtpal.json` files are animation,
project, and palette data documents—not executable extension packages. WinTools
does not currently load external plugins; its panels are compiled into the app.
The cutter's own JSON import/export remains available in the Cutter panel.
Palette files can be opened and saved under chosen paths from the Palette panel.
The Palette panel extracts the opened image's real colors, keeps named palettes
in the project, and can reset to that image-derived default. SFML textures are
GPU resources and are not edited in place: palette preview copies the texture
to an image only when the palette changes, applies the remap, and caches the
result as a new texture for display.

In the standalone **AnimEditor**, select a frame in the list, then drag the
sprite in the preview to change its saved pivot; drag a box to move it or a
corner handle to resize it. **Snap to grid** and **Snap step** control the
preview grid and pixel snapping. The preview timing selector includes
**Custom FPS** for a rate from 1 to 240 FPS. **Undo/Redo**, `Ctrl+Z`, `Ctrl+Y`,
and `Ctrl+Shift+Z` restore frame, pivot, box, and preview-timing edits.

An animation document can be converted to the runtime `Animation` type,
including its named per-frame colliders, and registered with `AnimationSystem`:

```cpp
win::tools::AnimationDocument document;
std::string error;
if (!document.load("assets/characters/hero.wta.json", &error))
    throw std::runtime_error(error);
win::Animation animation;
if (!document.toRuntimeAnimation(animation, &error))
    throw std::runtime_error(error);
animationSystem.addAnimation(animation);
```

Per-frame named shapes are copied into `Animation::frameColliders`. An `Entity`
can opt into `WorldPhysics` with `bindWorldPhysics`; this makes Box2D authoritative
for that entity's movement and replaces its fixtures as the animation changes
frames. `collision`, `platform_collision`, and `pushbox` shapes are solid; other
semantics are sensors. A Point is represented by a 1-pixel sensor circle.
Non-uniformly scaled circles and capsules use conservative radius scaling.
Shape contact callbacks expose the collider name and semantic; they do not
implement combat damage or other gameplay effects. Subscribe with
`WorldPhysics::setContactListener` and `setTriggerContactListener`; the
EntityManager's legacy pairwise collision callbacks are skipped for bound
entities.

The application still owns the physics world and its step. Keep `WorldPhysics`
alive longer than its bound entities, update entities, step Box2D exactly once,
then synchronize entity transforms:

```cpp
win::Physics::WorldPhysics physics;
physics.init();
win::EntityManager entities;
auto& hero = entities.createEntity("hero");

win::tools::AnimationDocument document;
std::string error;
if (!document.load("assets/characters/hero.wta.json", &error))
    throw std::runtime_error(error);
win::Animation animation;
if (!document.toRuntimeAnimation(animation, &error))
    throw std::runtime_error(error);
hero.addAnimation(animation);
hero.playAnimation(animation.name);

win::Physics::BodyConfig body;
body.type = win::Physics::Box2DBodyType::Dynamic;
if (!hero.bindWorldPhysics(physics, body))
    throw std::runtime_error("Could not bind entity to WorldPhysics");

// Each game frame:
entities.update(dt);
physics.step(dt);
entities.syncWorldPhysics();
```

Load/assign the runtime animation texture through the application's existing
asset path before rendering. Entities not bound to `WorldPhysics` continue to
use the legacy Entity movement and collision behavior.

Palette files use versioned `wintools.palette` JSON with 1-256 RGBA colors.
Pixels are indexed by their red byte (0-255); use a grayscale/index texture with
nearest-neighbor sampling. `PaletteAsset::applyToImage` remaps pixels on the CPU,
while `PaletteAsset::configureShader` configures the matching SFML GLSL lookup
shader for `sf::RenderStates`. Both routes use the same palette entries, and
games can load palette files through `win::tools::PaletteAsset` without launching
WinTools. SFML expands palette-indexed PNG pixels to RGB when loading, so
preserving their original palette indices requires an index/grayscale texture.

```cpp
win::tools::PaletteAsset palette;
std::string error;
if (!palette.load("assets/palettes/night.wtpal.json", &error))
    throw std::runtime_error(error);

sf::Shader shader;
if (!palette.configureShader(shader, &error))
    throw std::runtime_error(error);

sf::RenderStates states;
states.shader = &shader;
target.draw(sprite, states);
```

For CPU baking, load the indexed texture into an `sf::Image`, call
`palette.applyToImage(image, &error)`, then upload/save the resulting image.

## Developer guide

The French guide covers the editor architecture, file workflows, cutter,
timeline, boxes, backgrounds, palettes, C++ runtime APIs, and adding a panel:
[HTML guide](docs/Guide_developpeur_WinTools.html) ·
[PDF guide](docs/Guide_developpeur_WinTools.pdf).

## GGPO loopback harness

The CLI harness starts two native GGPO P2P sessions on `127.0.0.1`, waits for
both peers to synchronize, deliberately lets peer 1 run ahead, then checks
rollback state loading, 120 simulated frames, and deterministic final-state
convergence. It uses no external server or credentials.

From the repository root, build and run it with:

```powershell
cmake --build build --target GGPOHarness
.\build\WinTools\GGPOHarness.exe
```

The program prints each peer's connection/synchronization/running events and
frame/save/load/rollback counters. The same output is saved to
`logs\GGPOHarness.log`. To rerun it through CTest, use
`ctest --test-dir build -R GGPOHarness -V`. An optional base UDP port may be
passed to the executable if its automatically selected ports are occupied.
