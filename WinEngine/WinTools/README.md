# WinTools

WinTools is the Qt Widgets desktop workbench for connecting project assets to WinEngine. Qt is a WinTools-only dependency; it is not part of the engine or game runtime. Code::Blocks remains usable as the IDE.

## Qt workspaces

| Workspace | Verified document workflow |
|---|---|
| Home | Navigate to Animation, Entity/Level, Entity Profile, Audio, Particles/VFX, Data Studio, FightingCharacter and extended game data. |
| Animation (`.anim.json`) | Create empty or bundled Idle animation; open/save; cut spritesheets with the WinEngine cutter; add/remove frames; edit clip/frame name, duration, source rectangle and pivot; scrub/play, onion-skin, undo/redo. |
| Entity / Level (`.tmx`) | Open Tiled maps; add/remove runtime entities; drag markers in the map-bounds preview; edit identity/type; save/load runtime objects through `MapLoader`. Tile painting stays in Tiled. |
| Entity Profile (`.wtentity.json`) | Create/open/save profiles; apply engine archetypes; edit animation, clip, FightingCharacter, sound/VFX links, custom properties and Box/Circle/Capsule/Polygon/Line/Point colliders. Polygon/line vertices and collider placement are editable in the Qt inspector/preview. |
| Audio (`.audiobank.json`) | Preview decoded files with waveform seek and reversed-sample playback. Edit category, loop points, trim/fades, gain, volume, pitch, pan, all 17 engine effects/mix, reverse and normalization. Preview, export processed WAV/OGG/FLAC, apply-and-replace a bank source, and synthesize five WAV waveforms. |
| Particles / VFX | Add presets/emitters; edit particle shape, size ranges/randomization, colors, drag, turbulence, rotation, direction flags, emitter geometry, rate, speed, gravity and lifetime; play/burst/stop; import/export engine JSON/INI; view live `ParticleSystem` simulation state. |
| Data Studio (`.wtdata.json`) | Create/open/save; edit Custom Packs and typed string/float/integer tables with duplicate-key and value validation. |
| Extended game data (`.wtdata.json`) | Create/remove dialogue nodes, light-novel characters/scenes, quests, achievements and transition/effect presets; edit full selected objects as JSON, including nested lines, commands, choices, objectives, rewards, colors and custom data. Applying validates the shared document before mutation. |
| FightingCharacter (`.json`) | Create/open/save `CharacterData`; edit identity/core stats, moves, animation/audio/VFX links, cancel data and rectangular hitbox/hurtbox/pushbox geometry, damage and active frames. Scrub the move timeline to preview active boxes; an advanced validated JSON editor exposes the complete engine model, including input motions, AI settings and custom data. |

These are real document/model operations, not placeholder buttons. Animation, entity profile, TMX runtime objects, audio banks, data documents and FightingCharacter use their current WinEngine/WinTools serializers and data models. Audio synthesis and offline processing use the existing WinTools audio workspace. Particle configuration/simulation uses `ParticleSystem`.

## Known gaps

- Animation still lacks image-sequence import/packing, a multi-clip project tree, image gallery/palettes, collider authoring and drag-editing frame geometry.
- Tiled remains the tilemap editor. Qt does not render tile layers or physics overlays, or edit tile/terrain data; its Tiled integration edits runtime entities and profile colliders.
- Audio exposes all built-in effect types and effect mix, but not per-effect DSP parameter tuning or a richer master-bus/mixer.
- Particle sprite textures, physics/collision integration, attractors/wind/quality controls, exact glow/trail rendering and emitter drag positioning remain unported.
- Extended game data supports validated whole-object JSON edits for dialogues, light-novel characters/scenes, quests, achievements and transitions; it does not yet have a visual dialogue graph, field-by-field inspectors for complex objects, or live engine transition/effect preview.
- FightingCharacter has no live combat simulation, sprite/animation preview, arbitrary collider shapes, or field-by-field visual authoring for advanced input-motion and AI data.
- Room assembly, procedural dungeon, and other legacy-only panels remain incomplete.

## Build, run and Code::Blocks

Use the MSYS2 UCRT64 compiler and matching Qt 6 installation. From PowerShell:

```powershell
cmake --build "C:\Dev\WinEngine\build" --target WinTools --parallel 8
Start-Process -FilePath "C:\Dev\WinEngine\build\WinTools\WinTools.exe" `
  -WorkingDirectory "C:\Dev\WinEngine\build\WinTools"
```

Run the executable under `build\WinTools`, not the old root-level or `WinTools\WinTools.exe` copies. Code::Blocks can remain the IDE; configure its run target to this Qt executable. CMake deploys Qt plugins and runtime dependencies beside the binary when `windeployqt` is available.

## Qt Designer

The `.ui` forms in `qt\` control presentation. For example:

```powershell
& "C:\msys64\ucrt64\bin\designer.exe" `
  "C:\Dev\WinEngine\WinTools\qt\WinToolsMainWindow.ui"
```

`AUTOUIC` regenerates form code at build time. Layout, labels, sizes and widget presentation can be changed in Designer; new behavior and model fields still require C++.

## Focused regression tests

```powershell
cmake --build "C:\Dev\WinEngine\build" `
  --target WinTools WinToolsQtTests WinToolsAssetTests --parallel 8
ctest --test-dir "C:\Dev\WinEngine\build" `
  -R "WinToolsQtTests|WinToolsAssetTests" --output-on-failure --timeout 120
```

Qt coverage includes startup/navigation, frame edits/cutting/persistence/history, waveform seek/reverse, audio-bank DSP/category/loop persistence/export/synthesis, TMX runtime entity persistence, entity collider/link/archetype workflows, ParticleSystem simulation plus advanced config round-trip, duplicate-key-safe Custom Pack editing and nested quest/light-novel persistence, and FightingCharacter moves/colliders.
