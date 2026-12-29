# WinTools

`WinTools` est l'application de bureau dédiée d'intégration **WinEngine** (compilée séparément du jeu). Elle s'ouvre sur un **Accueil** orienté intention : vous choisissez directement ce que vous venez faire sans réinventer Tiled ni vos logiciels audio ou de dessin.

## Navigation et principes

- **Onglets persistants fermables** : sous la barre de menus, chaque atelier s'ouvre dans un onglet qui garde son état en mémoire lorsque vous basculez vers un autre atelier. Chaque onglet possède un bouton de fermeture (`×`) et un astérisque (`*`) si des modifications ne sont pas enregistrées. **Accueil** reste toujours accessible (`Esc` quitte d'abord le Test Live, puis revient à l'accueil sans fermer vos onglets).
- **« Nouveau » strictement vierge** : créer une nouvelle animation ou un nouveau combattant part d'un document vide (sans preset injecté). Les exemples (**Exemple Idle**, **+ Pack exemple**) ne sont chargés que sur clic explicite.
- **Grille et axes unifiés (`X/Y`, `0,0`)** : tous les viewports (Animation, Entité, FightingCharacter Édition/Live, Particules / VFX, Niveau Tiled) partagent la même grille adaptative à double pas (`WinToolsViewportGrid.hpp`) et l'origine `(0, 0)` visible.
- **Aucune réinvention** : Tiled reste votre éditeur de cartes `.tmx` et vos DAW/logiciels audio restent externes. WinTools connecte directement les formats et sous-systèmes natifs de WinEngine.

## Ateliers disponibles

### 1. Animation, Spritesheet Cutter & Palettes (`.anim.json`)
Panneau gauche organisé en **3 onglets** :
- **Image & Frames** :
  - **Nouveau (vide)** pour repartir d'un clip vierge.
  - **Charger spritesheet...** (PNG, BMP, JPG, JPEG, TGA, GIF, PSD, HDR, PIC).
  - **+ Ajouter frame(s) depuis PC...** (*Add frame*, sélection multiple Windows) : empile vos images existantes dans une spritesheet packée avec pivot bas-centre `{0.5, 1.0}`.
  - **Séquence -> PNG** : crée un clip à partir d'une suite d'images et sauvegarde la spritesheet packée choisie.
  - Scrub, lecture (`Play`/`Pause`/`Stop`), presets FPS ou `Custom FPS` (1–240), `Snap to grid`, déplacement/redimensionnement direct du pivot et des boîtes (`Hurt`, `Hit`, `Collision`), `Undo`/`Redo` (`Ctrl+Z` / `Ctrl+Y` / `Ctrl+Shift+Z`).
- **Cutter** (`win::SpriteSheetCutter` natif) :
  - Tous les 5 modes : `Grid`, `RowByRow`, `ColumnByColumn`, `Free`, `ConnectedComponents`.
  - Réglages complets (taille frame, lignes/colonnes, margin, padding, offsets, seuil alpha, couleur de fond + tolérance, taille min, ignorer vides, tri).
  - Aperçu temps réel en surimpression verte sur la spritesheet, application en **Remplacer** ou **Ajouter à la suite** (avec Undo), import/export JSON Cutter.
- **Palettes** (`win::tools::PaletteAsset` `.wtpal.json`) :
  - Extraction **automatique** jusqu'à 256 couleurs RGBA uniques dès le chargement d'une image ou l'ajout de frames.
  - Création/duplication de palettes nommées, suppression, édition RGBA par entrée, échange de 2 couleurs, réinitialisation vers les couleurs sources.
  - Aperçu live non destructif (remapping CPU mis en cache : le PNG source sur disque n'est jamais modifié).
  - Chargement et sauvegarde `.wtpal.json`.

### 2. Entité (`.wtentity.json`)
Assemble une entité réutilisable en liant :
- un projet/clip d'animation (`.anim.json`),
- un fichier `FightingCharacter` optionnel (avec ouverture directe dans l'onglet combattant),
- des slots audio issus de la **Banque Audio**,
- des slots VFX issus du **Connecteur Particules**,
- des propriétés clé/valeur libres.

### 3. FightingCharacter (`.fighter.json`) + Test Live 60 Hz
- **Nouveau FightingCharacter (vide)** : stats neutres, 0 coup, 0 motion (bouton explicite **+ Pack exemple** pour charger un kit de départ de 3 coups).
- Édition des coups, frame data, hitboxes/hurtboxes/pushboxes directement sur le viewport à grille adaptative, cancels, sons et VFX liés.
- **Test Live** : lance une simulation temps réel branchée sur le sous-système `WinEngine Fighting` (`Esc` quitte le mode live).

### 4. Niveau Tiled (`.tmx`)
- Connecteur `MapLoader` en lecture/placement d'objets runtime (aucune édition de tuiles).
- Vue centrée par défaut sur **`(0, 0)`**, boutons **Centrer (0,0)** et **Recadrer la carte**, case **Axes** et **Recharger depuis Tiled**.
- Visibilité des calques Tiled, inspection des objets existants, placement d'entités `.wtentity.json` ou de combattants `.fighter.json`, sauvegarde dans la couche runtime du `.tmx`.

### 5. Banque Audio (`AudioManager`) & Particules / VFX (`ParticleSystem`)
- **Banque Audio** (`.audiobank.json`) : référencement de fichiers `.wav/.ogg/.flac/.mp3`, catégories (Music/SFX/Voice/UI/Ambient), volume, pitch, pan, boucles, effets moteur et écoute live via `win::AudioManager` (sans éditeur waveform/trim).
- **Particules / VFX** : gestion des émetteurs natifs `win::Effects::ParticleSystem`, presets, aperçu sur grille unifiée et sauvegarde/chargement JSON/INI.

## Compilation (Windows)

Depuis la racine du dépôt (`C:\Dev\WinEngine`) :

```powershell
cmake --build build --target WinTools
```

Exécution des tests associés (optionnel) :

```powershell
cmake --build build --target WinToolsAssetTests
ctest --test-dir build --output-on-failure
```

Raccourcis clavier utiles :
- `Esc` : quitte le Test Live (si actif), sinon revient à l'Accueil sans fermer vos onglets.
- `Ctrl+O` / `Ctrl+S` / `Ctrl+Shift+S` : ouvrir / enregistrer / enregistrer sous (dans l'atelier Animation).
- `Ctrl+Z` / `Ctrl+Y` / `Ctrl+Shift+Z` : annuler / rétablir (Animation).
- Clic molette ou `Espace` + glisser : déplacer la vue ; molette : zoomer.

## Intégration runtime C++

### Animations et collisions (`WorldPhysics`)

```cpp
win::tools::AnimationDocument document;
std::string error;
if (!document.load("assets/characters/hero.wta.json", &error))
    throw std::runtime_error(error);
win::Animation animation;
if (!document.toRuntimeAnimation(animation, &error))
    throw std::runtime_error(error);
hero.addAnimation(animation);
hero.playAnimation(animation.name);
```

### Palettes (`.wtpal.json`) — CPU ou shader GLSL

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

## Guide développeur

Documentation détaillée en français : [Guide HTML](docs/Guide_developpeur_WinTools.html).

## GGPO loopback harness

Le harnais CLI démarre deux sessions P2P GGPO locales sur `127.0.0.1`, vérifie la synchronisation, le rollback sur 120 frames simulées et la convergence déterministe :

```powershell
cmake --build build --target GGPOHarness
.\build\WinTools\GGPOHarness.exe
```

La sortie est enregistrée dans `logs\GGPOHarness.log`.
