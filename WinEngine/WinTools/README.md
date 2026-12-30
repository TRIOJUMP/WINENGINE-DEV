# WinTools

`WinTools` est l'application de bureau dédiée d'intégration **WinEngine** (compilée séparément du jeu). Elle s'ouvre sur un **Accueil** orienté intention : vous choisissez directement ce que vous venez faire sans réinventer Tiled ni vos logiciels audio ou de dessin.

## Navigation et principes

- **Onglets persistants fermables** : sous la barre de menus, chaque atelier s'ouvre dans un onglet qui garde son état en mémoire lorsque vous basculez vers un autre atelier. Chaque onglet possède un bouton de fermeture (`×`) et un astérisque (`*`) si des modifications ne sont pas enregistrées. **Accueil** reste toujours accessible (`Esc` quitte d'abord le Test Live, puis revient à l'accueil sans fermer vos onglets).
- **« Nouveau » strictement vierge** : créer une nouvelle animation ou un nouveau combattant part d'un document vide (sans preset injecté). Les exemples (**Exemple Idle**, **+ Pack exemple**) ne sont chargés que sur clic explicite.
- **Grille, navigation et snap unifiés (`X/Y`, `0,0`)** : tous les viewports (Animation, Entité, FightingCharacter Édition/Live, Particules / VFX, Niveau Tiled) partagent la même grille adaptative (`WinToolsViewportGrid.hpp`), le widget **Snap grille** (`1/2/4/8/16/32/64 px`), le panoramique clic droit / molette / `Espace`+glisser, le zoom molette ancré sous le curseur et `Home` pour recentrer.
- **Aucune réinvention** : Tiled reste votre éditeur de cartes `.tmx` et vos DAW/logiciels audio restent externes. WinTools connecte directement les formats et sous-systèmes natifs de WinEngine.

## Ateliers disponibles

### 1. Animation, Spritesheet Cutter & Palettes (`.anim.json`)
Pan­neau gauche organisé en **4 onglets** :
- **Image & Frames** :
  - **Nouveau (vide)** pour repartir d'un clip vierge.
  - **Clips du projet (multi-clips)** pour gérer plusieurs animations dans le même espace de travail.
  - **Charger spritesheet...** (PNG, BMP, JPG, JPEG, TGA, GIF, PSD, HDR, PIC).
  - **+ Ajouter frame(s) depuis PC...** (*Add frame*, sélection multiple Windows) : empile vos images existantes dans une spritesheet packée avec pivot bas-centre `{0.5, 1.0}`.
  - **Séquence -> PNG** : crée un clip à partir d'une suite d'images et sauvegarde la spritesheet packée choisie.
  - Navigation fluide même sans frame ou en aperçu Cutter, scrub, lecture (`Play`/`Pause`/`Stop`), presets FPS ou `Custom FPS` (1–240), `Snap grille`, déplacement/redimensionnement direct du pivot et des boîtes (`Hurt`, `Hit`, `Collision`), `Undo`/`Redo` (`Ctrl+Z` / `Ctrl+Y` / `Ctrl+Shift+Z`).
- **Galerie** :
  - Conserve toutes les images importées (spritesheets et frames) sans écraser les précédentes : bascule d'image active, envoi vers le Cutter, ajout en frame ou suppression.
- **Cutter** (`win::SpriteSheetCutter` natif) :
  - Tous les 5 modes : `Grid`, `RowByRow`, `ColumnByColumn`, `Free`, `ConnectedComponents`.
  - Réglages complets (taille frame, lignes/colonnes, margin, padding, offsets, seuil alpha, couleur de fond + tolérance, taille min, ignorer vides, tri).
  - Aperçu temps réel en surimpression verte sur la spritesheet (avec caméra indépendante zoom/pan/`Home`), application en **Remplacer** ou **Ajouter à la suite** (avec Undo), import/export JSON Cutter.
- **Palettes** (`win::tools::PaletteAsset` `.wtpal.json`) :
  - Extraction **automatique** jusqu'à 256 couleurs RGBA uniques dès le chargement d'une image ou l'ajout de frames.
  - Création/duplication de palettes nommées, suppression, édition RGBA par entrée, échange de 2 couleurs, réinitialisation vers les couleurs sources.
  - Aperçu live non destructif (remapping CPU mis en cache : le PNG source sur disque n'est jamais modifié).
  - Chargement et sauvegarde `.wtpal.json`.

### 2. Entité (`.wtentity.json`) — Objets du Monde & RPG
Conçu pour les objets **non-combattants** (décors, PNJ, ennemis platformer, coffres/pickups, plateformes mobiles, zones trigger) :
- Sélecteur d'**archétypes** prêts à l'emploi.
- Liaison vers un clip `.anim.json`, des slots audio et VFX, et des propriétés clé/valeur libres.
- Édition des colliders déplaçables directement à la souris avec **Snap grille**.
- **Pont optionnel vers `FightingCharacter`** replié (uniquement si l'objet doit aussi servir de combattant).

### 3. FightingCharacter (`.fighter.json`) + Test Live 60 Hz
- **Nouveau FightingCharacter (vide)** : stats neutres, 0 coup, 0 motion (bouton explicite **+ Pack exemple** pour charger un kit de départ de 3 coups).
- Silhouette guide masquable (ne bloque ni la sélection ni la suppression des boîtes ; `Suppr`/`Retour arrière` supprime la boîte sélectionnée).
- Support complet des **8 types de `HitboxType`** (`Hurtbox`, `Hitbox`, `Pushbox`, `Grabbox`, `Clashbox`, `Guardbox`, `Throwbox`, `Custom`) avec couleurs distinctes translucides et poignées de redimensionnement fines.
- Déplacement et redimensionnement à la souris avec **Snap grille**, zoom molette ancré au curseur et `Home` pour recentrer.
- Champs **IKEMEN / Fighter Factory** par box et par coup (`properties`, `customData`, `customFloats`, `customInts`).
- **Test Live** : alignement au sol calibré (`Décalage sol (px)`), synchronisation live des boîtes et stats (**Actualiser (Sync)** + sync automatique sur **Reset Round**), `Esc` quitte le mode live.

### 4. Niveau Tiled (`.tmx`) & Assemblage / Donjon (`MapLoader` & `win::Dungeon`)
- Connecteur `MapLoader` : métadonnées de la carte, génération de collisions tuiles/objets, surimpression des collisions de debug, inspecteur d'objets et entités runtime déplaçables avec **Snap grille**.
- **Assemblage manuel et automatique** de salles `.tmx` (`RoomAssembly`) : bouton `+ Placer` par modèle, **Tout placer côte à côte**, glisser-déposer de 2+ fichiers `.tmx` côte à côte, **Envoyer vers l'Assemblage**, déplacement à la souris avec **Snap grille**, rotation ±90°, duplication, ordre Z (`Arrière`/`Avant`), aimantation porte-à-porte, suppression et sauvegarde/chargement d'assemblage (`.wtlayout.json`).
- **Donjon procédural (`win::Dungeon::Generator`)** : paramètres `generate()` / `generateCave()` / `populate()` et prévisualisation grille.

### 5. Studio Audio (`AudioManager`), Synthé & Particules / VFX (`ParticleSystem`)
- **Studio Audio** (`.audiobank.json`) : lecture exacte de la durée (décodage `miniaudio`), édition non destructive (**trim début/fin**, **fade in/out**, **gain**, **normalisation**, **inversion**, **pitch**, **effet DSP**), **export réel** (`.wav`, `.ogg`, `.flac`) et **générateur de SFX synthé** `.wav`.
- **Visualiseur en bas à droite** : forme d'onde interactive (zones trim grisées, zone boucle verte, tête de lecture synchronisée) et crête-mètre live.
- **Particules / VFX** : en pause par défaut (sans auto-spam à l'ajout), commandes explicites **Play / Pause / Rejouer / Stop**, option *Lecture auto à l'ajout*, position de l'émetteur déplaçable à la souris avec **Snap grille**, gizmo de zone d'émission et navigation unifiée (`Home`).

### 6. Studio Données & Custom (`.wtdata.json`)
- Éditeur JSON dédié aux systèmes de données de WinEngine : **Dialogues**, **Light Novel** (avec aperçu ADV live), **Quêtes**, **Succès / Achievements**, **Transitions & Effets** (aperçu animé live avec courbes d'easing) et **packs Custom** (`strings`, `floats`, `ints`).
- Liaison directe avec les IDs Audio et Particules déjà chargés dans WinTools.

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
- `Esc` : ferme le panneau Historique (s'il est ouvert), sinon quitte le Test Live, sinon revient à l'Accueil sans fermer vos onglets.
- `Ctrl+Z` / `Ctrl+Y` / `Ctrl+Shift+Z` : annuler / rétablir dans **tous** les ateliers (hors saisie texte).
- `Ctrl+H` : ouvrir / fermer le volet **Historique** (navigation par clic + bouton **Effacer l'historique**).
- `Ctrl+O` / `Ctrl+S` / `Ctrl+Shift+S` : ouvrir / enregistrer / enregistrer sous (dans l'atelier Animation).
- `Suppr` / `Retour arrière` : supprimer la boîte sélectionnée (FightingCharacter).
- Clic droit / molette ou `Espace` + glisser : déplacer la vue ; molette : zoomer sous le curseur ; `Home` : recentrer.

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
