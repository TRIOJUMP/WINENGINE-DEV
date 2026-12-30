# WinEngine — Dictionnaire Technique Exhaustif & Guide d'Apprentissage Complet

> **Reference integrale mise a jour (29 decembre 2026) directement depuis le `WinEngine.zip` actuel (17 modules : `Physics/`, `Tools/`, `Animation/AnimFormat.hpp`, `Gameplay/Fighting/`, `Audio/VoiceSystem.hpp` et suite `WinTools/`).**
> Aucun survol, aucune limite : chaque module, header, namespace, `enum`, `struct`, `class`, champ public et signature de methode est documente verbatim.

## Statistiques de l'archive analysee

- **Headers WinEngine analyses** : 92 fichiers (hors bibliotheques tierces brutes `miniaudio.h` et `GameControllerMapping.hpp`)
- **Classes & Structures extraites** : 441
- **Enums extraits (top-level + imbriques)** : 151
- **Methodes publiques / alias extraits** : 6011
- **Champs / membres publics extraits** : 2695
- **Standard C++** : C++17 (CMake >= 3.21, Ninja, MSYS2 UCRT64 / MinGW-w64)
- **Options CMake** : `WINENGINE_ENABLE_GGPO=ON`, `WINENGINE_ENABLE_SPINE=OFF`, `WINENGINE_ENABLE_EOS=OFF`

## Table des matieres

1. [Compilation, Dependances & Architecture](#compilation-dependances--architecture)

- **[Core](#core-noyau-fenetre-scenes-boucle-timers)** — Noyau : Fenetre, Scenes, Boucle, Timers (5 headers)
- **[Entity](#entity-entites-entity-et-entitymanager)** — Entites : Entity et EntityManager (2 headers)
- **[Input](#input-entrees-clavier-souris-manettes-sdl3-sfml)** — Entrees : Clavier, Souris, Manettes (SDL3 + SFML) (1 headers)
- **[Graphics](#graphics-graphismes-cameras-maps-tiled-culling-spritebatch)** — Graphismes : Cameras, Maps Tiled, Culling, SpriteBatch (5 headers)
- **[Animation](#animation-animation-spritesheets-frames-clips-format-anim-json-animformat)** — Animation : Spritesheets, Frames, Clips, Format `.anim.json` (AnimFormat) (3 headers)
- **[Audio](#audio-audio-sons-musique-miniaudio-voix-tts-voicesystem-sherpa-onnx)** — Audio : Sons, Musique, miniaudio, Voix & TTS (VoiceSystem / sherpa-onnx) (2 headers)
- **[Resources](#resources-ressources-textures-polices-audio-images-resourcemanager)** — Ressources : Textures, Polices, Audio, Images (ResourceManager) (2 headers)
- **[Physics](#physics-physique-collisionsystem-physicsbackend-worldphysics-box2d)** — Physique : CollisionSystem, PhysicsBackend & WorldPhysics (Box2D) (3 headers)
- **[Effects](#effects-effets-particules-lumieres-meteo-shaders-cinematiques)** — Effets : Particules, Lumieres, Meteo, Shaders, Cinematiques (14 headers)
- **[AI](#ai-intelligence-artificielle-fsm-bt-goap-formations-pathfinder-aimanager)** — Intelligence Artificielle : FSM, BT, GOAP, Formations, Pathfinder, AIManager (7 headers)
- **[Gameplay](#gameplay-gameplay-inventaire-rpgcore-dungeon-gameflow-succes-skilltree-quetes-questboard-combat-fighting-dialogue-lightnovel)** — Gameplay : Inventaire, RPGCore, Dungeon, GameFlow, Succes, SkillTree, Quetes, QuestBoard, Combat (`Fighting/`), Dialogue, LightNovel (17 headers)
- **[UI](#ui-interface-utilisateur-hud-boutons-debugoverlay-navigation)** — Interface Utilisateur : HUD, Boutons, DebugOverlay, Navigation (4 headers)
- **[Editor](#editor-editeur-leveleditor)** — Editeur : LevelEditor (1 headers)
- **[Scripting](#scripting-scripting-luamanager-lua-5-4-sol2)** — Scripting : LuaManager (Lua 5.4 / sol2) (1 headers)
- **[Tools](#tools-outils-integration-runtime-wintools-wintoolsassets-animations-palettes-entites-banques-audio)** — Outils : Integration runtime WinTools (WinToolsAssets : animations, palettes, entites, banques audio) (1 headers)
- **[Network](#network-reseau-peertopeerlocal-ggpo-eos)** — Reseau : PeerToPeerLocal, GGPO, EOS (4 headers)
- **[Utils](#utils-utilitaires-eventbus-fixedtimestep-gameextras-savemanager-objectpool-logger-localization-variablestore-utilities)** — Utilitaires : EventBus, FixedTimestep, GameExtras, SaveManager, ObjectPool, Logger, Localization, VariableStore, Utilities (9 headers)

## Compilation, Dependances & Architecture

### Commandes de build (Windows 64 bits, MSYS2 UCRT64)
```bat
cmake --preset winengine-ucrt64
cmake --build --preset winengine-ucrt64 --parallel 4
```

### Dependances principales (`CMakeLists.txt`)
- **SFML 3** (Graphics, Audio, Network), **SDL3**, **OpenGL**, **OpenSSL Crypto**, **zstd**
- **TGUI**, **ImGui-SFML**, **Recast/Detour** (`recastnavigation`)
- **Effekseer** (`Effekseer`, `EffekseerRendererCommon`, `EffekseerRendererGL`)
- **Box2D**, **Lua 5.4**, **tmxlite**, **pugixml**, **SimpleIni**, **nlohmann/json**
- **sherpa-onnx v1.13.8** (`WINENGINE_ENABLE_PIPER=ON`, `WINENGINE_ENABLE_ESPEAK=ON` — ne pas migrer vers v2.0.x qui supprime eSpeak NG)
- **GGPO** (`WINENGINE_ENABLE_GGPO=ON`), **EOS** (`WINENGINE_ENABLE_EOS=OFF`, SDK Epic requis), **Spine** (`WINENGINE_ENABLE_SPINE=OFF`)

### Commande de recompilation & synchronisation `dist/`
```cmd
cmake --build build --target WinEngineFull -j && copy /Y build\lib\*.a dist\WinEngine\bin\ && xcopy /Y /I /E include\win dist\WinEngine\include\win\
```

### Fichiers tiers bruts non listes ligne par ligne
- `include/win/Audio/miniaudio.h` (4.1 Mo) : moteur audio bas niveau utilise par `AudioManager`.
- `include/win/Input/GameControllerMapping.hpp` (596 Ko) : table SDL de mappings manettes utilisee par `InputManager`.

### Architecture & nettoyage des noms (version 28–29 dec. 2026)
- Les anciens defauts de nommage sont **corriges** : `src/win/UI/DebugOverlay.cpp`, `src/win/UI/NavigationSystem.cpp`, `src/win/Gameplay/AchievementSystem.cpp`, `include/win/Resources/ResourceManager.hpp`, `include/win/Utils/Utilities.hpp`, `include/win/Utils/GameExtras.hpp`.
- `Physic/` est renomme en **`Physics/`** avec `PhysicsBackend.hpp`.
- `FightingSystem` est eclate dans **`include/win/Gameplay/Fighting/`** (6 headers + facade `FightingSystem.hpp`).
- Nouveau module **`Tools/WinToolsAssets.{hpp,cpp}`** et nouveau format **`Animation/AnimFormat.{hpp,cpp}`**.

## Core — Noyau : Fenetre, Scenes, Boucle, Timers

### Guide & Test d'apprentissage complet — Core

Le module **Core** est la fondation de toute application ou jeu `WinEngine`.
Points essentiels verifies dans `src/win/Core/Window.cpp` :
- `win::RenderWindow::engineRun()` initialise automatiquement **ImGui-SFML** (`ImGui::SFML::Init(m_window)`) avant la boucle.
- A chaque image, `engineRun()` appelle dans l'ordre :
  1. `handleEvents()` (qui transmet aussi a `ImGui::SFML::ProcessEvent`)
  2. `update(dt)` (qui appelle `ImGui::SFML::Update` **juste avant** `m_sceneManager.update`)
  3. `render()` (qui dessine la scene, le HUD, le debug, le letterbox, l'editeur, puis `ImGui::SFML::Render`)
- **Consequence cle** : tout code ImGui doit etre ecrit dans `Scene::update(float& dt)`, jamais dans `render()`.
- `registerScene("nom", *scene)` attend une **reference** `win::Scene&` (pas un `shared_ptr`).
- Pour la taille de la fenetre en pixels, utilise `window.getRenderWindow().getSize()`.

```cpp
// test_core_complet.cpp — Fenetre, 2 scenes, TimerManager, transitions, ImGui
#include <win/Core/Window.hpp>
#include <win/Core/Scene.hpp>
#include <win/Core/TimerManager.hpp>
#include <SFML/Graphics.hpp>
#include <iostream>

class MenuScene : public win::Scene {
    float m_elapsed = 0.f;
public:
    MenuScene(win::SceneManager& sm, win::InputManager& in,
              win::DebugOverlay& dbg, win::RenderWindow& win)
        : win::Scene(sm, in, dbg, win) {}

    void onEnter() override {
        m_window.setClearColor(sf::Color(20, 26, 38));
        std::cout << "[MenuScene] Entree\n";
    }
    void onExit() override { std::cout << "[MenuScene] Sortie\n"; }

    void handleEvents(const sf::Event& e) override {
        if (const auto* k = e.getIf<sf::Event::KeyPressed>()) {
            if (k->code == sf::Keyboard::Key::Enter) {
                goToSceneWithFade("jeu", 0.4f);
            }
        }
    }

    void update(float& dt) override {
        m_elapsed += dt;
        updateTransition(dt);

        // UI ImGui : toujours dans update()
        ImGui::Begin("Menu Principal");
        ImGui::Text("Temps ecoule : %.1f s", m_elapsed);
        if (ImGui::Button("Lancer le jeu (Entree)")) {
            goToSceneWithFade("jeu", 0.4f);
        }
        ImGui::End();
    }

    void render(sf::RenderWindow& rw) override {
        renderTransition(rw);
    }
};

class GameScene : public win::Scene {
    int m_ticks = 0;
public:
    GameScene(win::SceneManager& sm, win::InputManager& in,
              win::DebugOverlay& dbg, win::RenderWindow& win)
        : win::Scene(sm, in, dbg, win) {}

    void onEnter() override { m_window.setClearColor(sf::Color(18, 40, 32)); }
    void onExit() override {}

    void handleEvents(const sf::Event& e) override {
        if (const auto* k = e.getIf<sf::Event::KeyPressed>()) {
            if (k->code == sf::Keyboard::Key::Escape) {
                goToSceneWithFade("menu", 0.3f);
            }
        }
    }

    void update(float& dt) override {
        updateTransition(dt);
        m_ticks++;
        ImGui::Begin("Scene Jeu");
        ImGui::Text("Frames : %d | Precedente : %s", m_ticks, getPreviousSceneName().c_str());
        if (ImGui::Button("Retour Menu (Echap)")) goToSceneWithFade("menu", 0.3f);
        ImGui::End();
    }

    void render(sf::RenderWindow& rw) override {
        renderTransition(rw);
    }
};

int main() {
    win::RenderWindow window("WinEngine - Test Core",
                             sf::VideoMode({1280, 720}),
                             sf::State::Windowed);
    window.setFrameLimit(60);
    window.setVSync(true);
    window.setResolutionPolicy(win::ResolutionPolicy::EXPAND);

    MenuScene menu(window.getScene(), window.getInput(), window.getDebug(), window);
    GameScene jeu(window.getScene(), window.getInput(), window.getDebug(), window);

    window.getScene().registerScene("menu", menu);
    window.getScene().registerScene("jeu", jeu);
    window.getScene().setScene("menu");

    window.engineRun();
    return 0;
}
```

### `win/Core/Scene.hpp` (10040 octets)

```cpp
#include <win/Core/Scene.hpp>
```
- **Namespaces** : `win`

#### Classes & Structures

##### `class win::Scene`

**Methodes publiques / signatures (76) :**
```cpp
Scene(SceneManager& sceneManager, InputManager& input, DebugOverlay& debug, RenderWindow& window) : m_sceneManager(sceneManager), m_input(input), m_debug(debug), m_window(window);
virtual void onEnter() = 0;
virtual void onExit() = 0;
virtual void update(float& dt) = 0;
virtual void handleEvents(const sf::Event& e) = 0;
virtual void render(sf::RenderWindow& window) = 0;
virtual ~Scene();
virtual void onResize(unsigned int width, unsigned int height);
std::string getPreviousSceneName() const;
bool cameFromScene(const std::string& sceneName) const;
bool cameFromOverlay() const;
bool cameFromSemiOverlay() const;
std::string getPreviousOverlayName() const;
std::string getPreviousSemiOverlayName() const;
std::string getCurrentSceneName() const;
std::string getCurrentOverlayName() const;
std::string getCurrentSemiOverlayName() const;
std::string getLastTransitionType() const;
float getLastTransitionTime() const;
bool isFirstScene() const;
bool hasPreviousScene() const;
bool hasOverlay() const;
bool hasSemiOverlay() const;
size_t getSceneHistorySize() const;
std::string getSceneHistoryAt(size_t index) const;
virtual void onBecomeActive();
virtual void onBecomeInactive();
virtual void onSceneReturn();
void startFadeOut(float duration = 0.5f, std::function<void()> onComplete = nullptr);
void startFadeIn(float duration = 0.5f, std::function<void()> onComplete = nullptr);
void startTransition(win::Effects::TransitionType type, float duration = 0.5f, std::function<void()> onComplete = nullptr);
void startCustomTransition(const std::string& name, float duration = 0.5f, std::function<void()> onComplete = nullptr);
void startSlideFromLeft(float duration = 0.5f, std::function<void()> onComplete = nullptr);
void startSlideFromRight(float duration = 0.5f, std::function<void()> onComplete = nullptr);
void startSlideFromTop(float duration = 0.5f, std::function<void()> onComplete = nullptr);
void startSlideFromBottom(float duration = 0.5f, std::function<void()> onComplete = nullptr);
void startZoomIn(float duration = 0.5f, std::function<void()> onComplete = nullptr);
void startZoomOut(float duration = 0.5f, std::function<void()> onComplete = nullptr);
void startFlipHorizontal(float duration = 0.5f, std::function<void()> onComplete = nullptr);
void startFlipVertical(float duration = 0.5f, std::function<void()> onComplete = nullptr);
void startRotate(float duration = 0.5f, float rotations = 1.f, std::function<void()> onComplete = nullptr);
void startBlur(float duration = 0.5f, std::function<void()> onComplete = nullptr);
void startMosaic(float duration = 0.5f, int startSize = 4, int endSize = 64, std::function<void()> onComplete = nullptr);
void startRadialWipe(float duration = 0.5f, std::function<void()> onComplete = nullptr);
void startCircleReveal(float duration = 0.5f, std::function<void()> onComplete = nullptr);
void startCrossFade(float duration = 0.5f, std::function<void()> onComplete = nullptr);
void updateTransition(float dt);
void renderTransition(sf::RenderWindow& window);
bool isTransitionPlaying() const;
void stopTransition();
win::Effects::Transition& getTransition();
void registerTransition(const std::string& name, std::function<void(sf::RenderWindow&, float, const win::Effects::TransitionData&)> renderFunc);
void goToScene(const std::string& name, win::Effects::TransitionType type = win::Effects::TransitionType::Fade, float duration = 0.5f);
void goToSceneWithFade(const std::string& name, float duration = 0.5f);
void goToSceneWithSlide(const std::string& name, win::Effects::TransitionType direction = win::Effects::TransitionType::SlideLeft, float duration = 0.5f);
void goToSceneWithZoom(const std::string& name, win::Effects::TransitionType type = win::Effects::TransitionType::ZoomIn, float duration = 0.5f);
void goToSceneWithFlip(const std::string& name, win::Effects::TransitionType type = win::Effects::TransitionType::FlipHorizontal, float duration = 0.5f);
void goToSceneWithCustom(const std::string& name, const std::string& transitionName, float duration = 0.5f);
void goBack(win::Effects::TransitionType type = win::Effects::TransitionType::Fade, float duration = 0.5f);
bool canGoBack() const;
void goToOverlay(const std::string& name, win::Effects::TransitionType type = win::Effects::TransitionType::Fade, float duration = 0.5f);
void goToOverlayWithFade(const std::string& name, float duration = 0.5f);
void goToOverlayWithSlide(const std::string& name, win::Effects::TransitionType direction = win::Effects::TransitionType::SlideLeft, float duration = 0.5f);
void goToOverlayWithCustom(const std::string& name, const std::string& transitionName, float duration = 0.5f);
void closeOverlay(win::Effects::TransitionType type = win::Effects::TransitionType::Fade, float duration = 0.5f);
void closeOverlayWithFade(float duration = 0.5f);
void closeOverlayWithSlide(win::Effects::TransitionType direction = win::Effects::TransitionType::SlideRight, float duration = 0.5f);
void closeOverlayWithCustom(const std::string& transitionName, float duration = 0.5f);
void goToSemiOverlay(const std::string& name, win::Effects::TransitionType type = win::Effects::TransitionType::Fade, float duration = 0.5f);
void goToSemiOverlayWithFade(const std::string& name, float duration = 0.5f);
void goToSemiOverlayWithSlide(const std::string& name, win::Effects::TransitionType direction = win::Effects::TransitionType::SlideLeft, float duration = 0.5f);
void goToSemiOverlayWithCustom(const std::string& name, const std::string& transitionName, float duration = 0.5f);
void closeSemiOverlay(win::Effects::TransitionType type = win::Effects::TransitionType::Fade, float duration = 0.5f);
void closeSemiOverlayWithFade(float duration = 0.5f);
void closeSemiOverlayWithSlide(win::Effects::TransitionType direction = win::Effects::TransitionType::SlideRight, float duration = 0.5f);
void closeSemiOverlayWithCustom(const std::string& transitionName, float duration = 0.5f);
```

### `win/Core/SceneManager.hpp` (10972 octets)

```cpp
#include <win/Core/SceneManager.hpp>
```
- **Namespaces** : `win`

#### Classes & Structures

##### `class win::SceneManager`

**Membres / champs publics (1) :**
```cpp
template <typename T> T getData(const std::string& key, const T& defaultValue = T;
```

**Methodes publiques / signatures (75) :**
```cpp
SceneManager();
~SceneManager();
void registerScene(const std::string& name, Scene& scene);
Scene* getScene(const std::string& name);
bool isRegistered(const std::string& name) const;
void unregisterScene(const std::string& name);
void unregisterScene(Scene* scene);
std::vector<std::string> getRegisteredSceneNames() const;
void setScene(Scene& scene, const std::string& transitionType = "");
void setScene(const std::string& name, const std::string& transitionType = "");
void setScene(const std::string& name, win::Effects::TransitionType type, float duration = 0.f);
void transitionToScene(const std::string& name, win::Effects::TransitionType type = win::Effects::TransitionType::Fade, float duration = 0.5f);
void requestScene(const std::string& name, const std::string& transitionType = "");
bool isTransitioning() const;
Scene* getCurrentScene() const;
const std::string& getCurrentSceneName() const;
const std::string& getPreviousSceneName() const;
const std::string& getLastTransitionType() const;
float getLastTransitionTime() const;
bool cameFromScene(const std::string& sceneName) const;
bool isInScene(const std::string& sceneName) const;
bool hasPreviousScene() const;
bool isFirstScene() const;
const std::vector<std::string>& getSceneHistory() const;
std::string getSceneHistoryAt(size_t index) const;
size_t getSceneHistorySize() const;
void clearSceneHistory();
void setMaxHistorySize(size_t size);
bool goBack(win::Effects::TransitionType type = win::Effects::TransitionType::Fade, float duration = 0.f);
bool hasBackHistory() const;
void setOverlay(Scene* scene, const std::string& transitionType = "");
void setOverlay(const std::string& name, const std::string& transitionType = "");
void setOverlay(const std::string& name, win::Effects::TransitionType type);
void toggleOverlay(const std::string& name);
void closeOverlay(const std::string& transitionType = "");
void closeOverlay(win::Effects::TransitionType type);
void requestOverlay(const std::string& name);
void requestCloseOverlay();
bool hasOverlay() const;
Scene* getCurrentOverlay() const;
const std::string& getCurrentOverlayName() const;
const std::string& getPreviousOverlayName() const;
bool cameFromOverlay(const std::string& name) const;
bool hasPreviousOverlay() const;
void setSemiOverlay(Scene* scene, const std::string& transitionType = "");
void setSemiOverlay(const std::string& name, const std::string& transitionType = "");
void setSemiOverlay(const std::string& name, win::Effects::TransitionType type);
void toggleSemiOverlay(const std::string& name);
void closeSemiOverlay(const std::string& transitionType = "");
void closeSemiOverlay(win::Effects::TransitionType type);
void requestSemiOverlay(const std::string& name);
void requestCloseSemiOverlay();
bool hasSemiOverlay() const;
Scene* getCurrentSemiOverlay() const;
const std::string& getCurrentSemiOverlayName() const;
const std::string& getPreviousSemiOverlayName() const;
bool cameFromSemiOverlay(const std::string& name) const;
bool hasPreviousSemiOverlay() const;
void setData(const std::string& key, std::any value);
bool hasData(const std::string& key) const;
void removeData(const std::string& key);
void clearData();
void setPaused(bool paused);
bool isPaused() const;
void setOnSceneChanged(std::function<void(const std::string& from, const std::string& to)> callback);
void setOnOverlayChanged(std::function<void(const std::string& from, const std::string& to)> callback);
void setOnSemiOverlayChanged(std::function<void(const std::string& from, const std::string& to)> callback);
void setOnSceneTransition(std::function<void(const std::string& sceneName, bool isEntering)> callback);
void resetTracking();
void printCurrentState() const;
std::string getFullStateString() const;
void update(float& dt, InputManager& input);
void handleEvents(const sf::Event& event);
void render(sf::RenderWindow& window);
void clear();
```

### `win/Core/Timer.hpp` (444 octets)

```cpp
#include <win/Core/Timer.hpp>
```
- **Namespaces** : `win`

#### Enums

- **`win::TimerState`** : `enum class TimerState`
  - Valeurs (4) : `Running`, `Paused`, `Stopped`, `Finished`

#### Classes & Structures

##### `struct win::Timer`

**Membres / champs publics (5) :**
```cpp
float duration = 0.f;
float elapsed = 0.f;
bool repeat = false;
TimerState state = TimerState::Running;
std::function<void()> callBack;
```

### `win/Core/TimerManager.hpp` (26906 octets)

```cpp
#include <win/Core/TimerManager.hpp>
```
- **Namespaces** : `win`

#### Classes & Structures

##### `struct win::AnimationData`

**Membres / champs publics (6) :**
```cpp
win::AnimationType type = win::AnimationType::PopIn;
float duration = 1.f;
std::function<void(float progress, float eased)> onUpdate;
std::function<void()> onComplete;
std::function<float(float)> easingFunction;
bool loop = false;
```

##### `struct win::DVDBounceData`

**Membres / champs publics (7) :**
```cpp
sf::Sprite* sprite = nullptr;
sf::Text* text = nullptr;
sf::Vector2f velocity;
sf::FloatRect bounds;
sf::Vector2f size;
std::function<void()> onHitEdge;
bool active = false;
```

##### `struct win::OrbitData`

**Membres / champs publics (7) :**
```cpp
sf::Sprite* sprite = nullptr;
sf::Text* text = nullptr;
sf::Vector2f center;
float radius;
float speed;
float angle;
bool active = false;
```

##### `struct win::GravityData`

**Membres / champs publics (7) :**
```cpp
sf::Sprite* sprite = nullptr;
sf::Text* text = nullptr;
sf::Vector2f velocity;
sf::Vector2f gravity;
sf::FloatRect bounds;
float restitution;
bool active = false;
```

##### `struct win::SpringData`

**Membres / champs publics (7) :**
```cpp
sf::Sprite* sprite = nullptr;
sf::Text* text = nullptr;
sf::Vector2f targetPos;
sf::Vector2f velocity;
float stiffness;
float damping;
bool active = false;
```

##### `struct win::TrailEffectData`

**Membres / champs publics (5) :**
```cpp
std::string trailName;
Effects::Trail* trailSystem = nullptr;
sf::Sprite* sprite = nullptr;
sf::Text* text = nullptr;
bool active = false;
```

##### `struct win::BlinkData`

**Membres / champs publics (7) :**
```cpp
sf::Sprite* sprite = nullptr;
sf::Text* text = nullptr;
float interval;
float timer;
bool visible;
std::function<void()> onComplete;
bool active;
```

##### `struct win::WobbleData`

**Membres / champs publics (9) :**
```cpp
sf::Sprite* sprite = nullptr;
sf::Text* text = nullptr;
float originalScaleX;
float originalScaleY;
float intensity;
float frequency;
float time;
std::function<void()> onComplete;
bool active;
```

##### `struct win::TypewriterData`

**Membres / champs publics (8) :**
```cpp
sf::Text* text = nullptr;
std::string fullText;
std::string currentText;
float timePerChar;
float timer;
size_t index;
std::function<void()> onComplete;
bool active;
```

##### `class win::TimerManager`

**Methodes publiques / signatures (184) :**
```cpp
TimerManager();
~TimerManager();
void add(const std::string& name, float duration, bool repeat, std::function<void()> callBack);
Timer& getTimer(const std::string& name);
bool exists(const std::string& name) const;
void update(float& dt);
void clear();
void start(const std::string& name);
void stop(const std::string& name);
void pause(const std::string& name);
void resume(const std::string& name);
void restart(const std::string& name);
TimerState getState(const std::string& name) const;
bool isRunning(const std::string& name) const;
bool isPaused(const std::string& name) const;
bool isFinished(const std::string& name) const;
float getElapsed(const std::string& name) const;
float getRemaining(const std::string& name) const;
float getProgress(const std::string& name) const;
void setDuration(const std::string& name, float duration);
void addTime(const std::string& name, float seconds);
void setRemainingTime(const std::string& name, float seconds);
void addTickTimer(const std::string& name, float duration, float tickInterval, std::function<void()> onTick, std::function<void()> onComplete);
void addDelay(const std::string& name, float delay, std::function<void()> callBack);
void addInterval(const std::string& name, float interval, std::function<void()> callBack);
void addCountdown(const std::string& name, float duration, std::function<void(float remaining)> onTick, std::function<void()> onComplete);
void addEasingTimer(const std::string& name, float duration, std::function<void(float progress)> onUpdate, std::function<void()> onComplete, std::function<float(float)> easingFunction = nullptr);
void addSequence(const std::string& name, const std::vector<std::pair<float, std::function<void()>>>& steps);
void addConditionalTimer(const std::string& name, float duration, std::function<bool()> condition, std::function<void()> callBack);
void addEveryFrame(const std::string& name, std::function<void(float dt)> callBack);
void addRepeatTimer(const std::string& name, float interval, int times, std::function<void(int count)> callBack);
void addRandomTimer(const std::string& name, float minDelay, float maxDelay, std::function<void()> callBack);
void addAnimation(const std::string& name, const AnimationData& data);
void addPopAnimation(const std::string& name, float duration, std::function<void(float scale)> onUpdate, std::function<void()> onComplete = nullptr, bool isPopIn = true);
void addSlideAnimation(const std::string& name, float duration, float startX, float startY, float endX, float endY, std::function<void(float x, float y)> onUpdate, std::function<void()> onComplete = nullptr, AnimationType type = AnimationType::SlideInLeft);
void addFadeAnimation(const std::string& name, float duration, uint8_t startAlpha, uint8_t endAlpha, std::function<void(uint8_t alpha)> onUpdate, std::function<void()> onComplete = nullptr, bool isFadeIn = true);
void addScaleAnimation(const std::string& name, float duration, float startScale, float endScale, std::function<void(float scale)> onUpdate, std::function<void()> onComplete = nullptr, AnimationType type = AnimationType::ScaleIn);
void addRotateAnimation(const std::string& name, float duration, float startAngle, float endAngle, std::function<void(float angle)> onUpdate, std::function<void()> onComplete = nullptr, AnimationType type = AnimationType::RotateIn);
void addShakeAnimation(const std::string& name, float duration, float intensity, std::function<void(float offsetX, float offsetY)> onUpdate, std::function<void()> onComplete = nullptr);
void addSequenceAnimation(const std::string& name, const std::vector<AnimationData>& sequence);
void after(float seconds, std::function<void()> callback);
void every(float seconds, std::function<void()> callback);
void repeat(int times, float seconds, std::function<void(int count)> callback);
void animate(const std::string& name, AnimationType type, float duration, std::function<void(float value)> onUpdate, std::function<void()> onComplete = nullptr);
void spritePopIn(sf::Sprite& sprite, float duration, std::function<void()> onComplete = nullptr);
void spritePopOut(sf::Sprite& sprite, float duration, std::function<void()> onComplete = nullptr);
void spriteFadeIn(sf::Sprite& sprite, float duration, std::function<void()> onComplete = nullptr);
void spriteFadeOut(sf::Sprite& sprite, float duration, std::function<void()> onComplete = nullptr);
void spriteScaleIn(sf::Sprite& sprite, float duration, std::function<void()> onComplete = nullptr);
void spriteScaleOut(sf::Sprite& sprite, float duration, std::function<void()> onComplete = nullptr);
void spriteShake(sf::Sprite& sprite, float duration, float intensity, std::function<void()> onComplete = nullptr);
void spritePulse(sf::Sprite& sprite, float duration, float minScale, float maxScale);
void spriteFlash(sf::Sprite& sprite, std::function<void()> onComplete = nullptr);
void spriteSlideLeft(sf::Sprite& sprite, float duration, float startX, float endX, std::function<void()> onComplete = nullptr);
void spriteSlideRight(sf::Sprite& sprite, float duration, float startX, float endX, std::function<void()> onComplete = nullptr);
void spriteSlideUp(sf::Sprite& sprite, float duration, float startY, float endY, std::function<void()> onComplete = nullptr);
void spriteSlideDown(sf::Sprite& sprite, float duration, float startY, float endY, std::function<void()> onComplete = nullptr);
void spriteSlideLeftBounce(sf::Sprite& sprite, float duration, float startX, float endX, std::function<void()> onComplete = nullptr);
void spriteSlideRightBounce(sf::Sprite& sprite, float duration, float startX, float endX, std::function<void()> onComplete = nullptr);
void spriteSlideUpBounce(sf::Sprite& sprite, float duration, float startY, float endY, std::function<void()> onComplete = nullptr);
void spriteSlideDownBounce(sf::Sprite& sprite, float duration, float startY, float endY, std::function<void()> onComplete = nullptr);
void spriteSlideLeftElastic(sf::Sprite& sprite, float duration, float startX, float endX, std::function<void()> onComplete = nullptr);
void spriteSlideRightElastic(sf::Sprite& sprite, float duration, float startX, float endX, std::function<void()> onComplete = nullptr);
void spriteSlideUpElastic(sf::Sprite& sprite, float duration, float startY, float endY, std::function<void()> onComplete = nullptr);
void spriteSlideDownElastic(sf::Sprite& sprite, float duration, float startY, float endY, std::function<void()> onComplete = nullptr);
void spriteSlideLeftBack(sf::Sprite& sprite, float duration, float startX, float endX, std::function<void()> onComplete = nullptr);
void spriteSlideRightBack(sf::Sprite& sprite, float duration, float startX, float endX, std::function<void()> onComplete = nullptr);
void spriteSlideUpBack(sf::Sprite& sprite, float duration, float startY, float endY, std::function<void()> onComplete = nullptr);
void spriteSlideDownBack(sf::Sprite& sprite, float duration, float startY, float endY, std::function<void()> onComplete = nullptr);
void textPopIn(sf::Text& text, float duration, std::function<void()> onComplete = nullptr);
void textPopOut(sf::Text& text, float duration, std::function<void()> onComplete = nullptr);
void textFadeIn(sf::Text& text, float duration, std::function<void()> onComplete = nullptr);
void textFadeOut(sf::Text& text, float duration, std::function<void()> onComplete = nullptr);
void textScaleIn(sf::Text& text, float duration, std::function<void()> onComplete = nullptr);
void textScaleOut(sf::Text& text, float duration, std::function<void()> onComplete = nullptr);
void textShake(sf::Text& text, float duration, float intensity, std::function<void()> onComplete = nullptr);
void textPulse(sf::Text& text, float duration, float minScale, float maxScale);
void textFlash(sf::Text& text, std::function<void()> onComplete = nullptr);
void textSlideLeft(sf::Text& text, float duration, float startX, float endX, std::function<void()> onComplete = nullptr);
void textSlideRight(sf::Text& text, float duration, float startX, float endX, std::function<void()> onComplete = nullptr);
void textSlideUp(sf::Text& text, float duration, float startY, float endY, std::function<void()> onComplete = nullptr);
void textSlideDown(sf::Text& text, float duration, float startY, float endY, std::function<void()> onComplete = nullptr);
void textSlideLeftBounce(sf::Text& text, float duration, float startX, float endX, std::function<void()> onComplete = nullptr);
void textSlideRightBounce(sf::Text& text, float duration, float startX, float endX, std::function<void()> onComplete = nullptr);
void textSlideUpBounce(sf::Text& text, float duration, float startY, float endY, std::function<void()> onComplete = nullptr);
void textSlideDownBounce(sf::Text& text, float duration, float startY, float endY, std::function<void()> onComplete = nullptr);
void textSlideLeftElastic(sf::Text& text, float duration, float startX, float endX, std::function<void()> onComplete = nullptr);
void textSlideRightElastic(sf::Text& text, float duration, float startX, float endX, std::function<void()> onComplete = nullptr);
void textSlideUpElastic(sf::Text& text, float duration, float startY, float endY, std::function<void()> onComplete = nullptr);
void textSlideDownElastic(sf::Text& text, float duration, float startY, float endY, std::function<void()> onComplete = nullptr);
void spriteSinWave(sf::Sprite& sprite, float amplitude, float frequency, bool horizontal = false);
void spriteSinWaveStop(sf::Sprite& sprite);
void spriteSinBreath(sf::Sprite& sprite, float minScale, float maxScale, float frequency);
void spriteSinBreathStop(sf::Sprite& sprite);
void spriteSinSwing(sf::Sprite& sprite, float maxAngle, float frequency);
void spriteSinSwingStop(sf::Sprite& sprite);
void textSinWave(sf::Text& text, float amplitude, float frequency, bool horizontal = false);
void textSinWaveStop(sf::Text& text);
void textSinBreath(sf::Text& text, float minScale, float maxScale, float frequency);
void textSinBreathStop(sf::Text& text);
void textSinSwing(sf::Text& text, float maxAngle, float frequency);
void textSinSwingStop(sf::Text& text);
void scaleIn(sf::Sprite& sprite, float duration, float targetScale = 1.f, std::function<void()> onComplete = nullptr);
void scaleIn(sf::Text& text, float duration, float targetScale = 1.f, std::function<void()> onComplete = nullptr);
void scaleOut(sf::Sprite& sprite, float duration, std::function<void()> onComplete = nullptr);
void scaleOut(sf::Text& text, float duration, std::function<void()> onComplete = nullptr);
void scalePulse(sf::Sprite& sprite, float duration, float minScale = 0.8f, float maxScale = 1.2f, std::function<void()> onComplete = nullptr);
void scalePulse(sf::Text& text, float duration, float minScale = 0.8f, float maxScale = 1.2f, std::function<void()> onComplete = nullptr);
void scaleBounce(sf::Sprite& sprite, float duration, float targetScale = 1.f, std::function<void()> onComplete = nullptr);
void scaleBounce(sf::Text& text, float duration, float targetScale = 1.f, std::function<void()> onComplete = nullptr);
void scaleElastic(sf::Sprite& sprite, float duration, float targetScale = 1.f, std::function<void()> onComplete = nullptr);
void scaleElastic(sf::Text& text, float duration, float targetScale = 1.f, std::function<void()> onComplete = nullptr);
void scaleCustom(sf::Sprite& sprite, float duration, float startScale, float endScale, std::function<float(float)> easingFunction, std::function<void()> onComplete = nullptr);
void scaleCustom(sf::Text& text, float duration, float startScale, float endScale, std::function<float(float)> easingFunction, std::function<void()> onComplete = nullptr);
void startDVDBounce(sf::Sprite& sprite, const sf::FloatRect& bounds, const sf::Vector2f& startVelocity, std::function<void()> onHitEdge = nullptr);
void startDVDBounce(sf::Text& text, const sf::FloatRect& bounds, const sf::Vector2f& startVelocity, std::function<void()> onHitEdge = nullptr);
void stopDVDBounce(const std::string& id);
void setDVDBounceVelocity(const std::string& id, const sf::Vector2f& velocity);
void startOrbit(sf::Sprite& sprite, const sf::Vector2f& center, float radius, float speed, float startAngle = 0.f);
void startOrbit(sf::Text& text, const sf::Vector2f& center, float radius, float speed, float startAngle = 0.f);
void stopOrbit(const std::string& id);
void startGravity(sf::Sprite& sprite, const sf::Vector2f& gravity, const sf::Vector2f& startVelocity, const sf::FloatRect& bounds, float restitution = 0.7f);
void startGravity(sf::Text& text, const sf::Vector2f& gravity, const sf::Vector2f& startVelocity, const sf::FloatRect& bounds, float restitution = 0.7f);
void stopGravity(const std::string& id);
void startSpring(sf::Sprite& sprite, const sf::Vector2f& targetPos, float stiffness = 5.f, float damping = 2.f);
void startSpring(sf::Text& text, const sf::Vector2f& targetPos, float stiffness = 5.f, float damping = 2.f);
void stopSpring(const std::string& id);
void startRainbow(sf::Sprite& sprite, float duration, float speed = 1.f);
void startRainbow(sf::Text& text, float duration, float speed = 1.f);
void stopRainbow(const std::string& id);
void startBlink(sf::Sprite& sprite, float duration, float interval = 0.2f, std::function<void()> onComplete = nullptr);
void startBlink(sf::Text& text, float duration, float interval = 0.2f, std::function<void()> onComplete = nullptr);
void stopBlink(const std::string& id);
void flipHorizontal(sf::Sprite& sprite, float duration, std::function<void()> onComplete = nullptr);
void flipHorizontal(sf::Text& text, float duration, std::function<void()> onComplete = nullptr);
void flipVertical(sf::Sprite& sprite, float duration, std::function<void()> onComplete = nullptr);
void flipVertical(sf::Text& text, float duration, std::function<void()> onComplete = nullptr);
void startWobble(sf::Sprite& sprite, float duration, float intensity = 0.1f, float frequency = 10.f, std::function<void()> onComplete = nullptr);
void startWobble(sf::Text& text, float duration, float intensity = 0.1f, float frequency = 10.f, std::function<void()> onComplete = nullptr);
void stopWobble(const std::string& id);
void startTypewriter(sf::Text& text, const std::string& finalText, float timePerChar = 0.05f, std::function<void()> onComplete = nullptr);
void startTypewriter(sf::Text& text, float timePerChar = 0.05f, std::function<void()> onComplete = nullptr);
void stopTypewriter(const std::string& id);
void setTypewriterText(const std::string& id, const std::string& text);
void startSpriteTrail(sf::Sprite& sprite, Effects::Trail& trailSystem, const std::string& trailName, float updateInterval = 0.05f);
void startTextTrail(sf::Text& text, Effects::Trail& trailSystem, const std::string& trailName, float updateInterval = 0.05f);
void stopTrail(const std::string& id);
void startTextTypewriter(Effects::TextEffect& textEffect, const std::string& textName, float timePerChar = 0.05f, std::function<void()> onComplete = nullptr);
void stopTextTypewriter(const std::string& textEffectName, const std::string& textName);
void startTextWave(Effects::TextEffect& textEffect, const std::string& textName, float speed = 1.f, std::function<void()> onComplete = nullptr);
void stopTextWave(const std::string& textEffectName, const std::string& textName);
void startTextShake(Effects::TextEffect& textEffect, const std::string& textName, float intensity = 1.f, float duration = 1.f, std::function<void()> onComplete = nullptr);
void stopTextShake(const std::string& textEffectName, const std::string& textName);
void startTextRainbow(Effects::TextEffect& textEffect, const std::string& textName, float speed = 1.f, float duration = 1.f, std::function<void()> onComplete = nullptr);
void stopTextRainbow(const std::string& textEffectName, const std::string& textName);
void startTextFadeIn(Effects::TextEffect& textEffect, const std::string& textName, float duration = 1.f, std::function<void()> onComplete = nullptr);
void stopTextFadeIn(const std::string& textEffectName, const std::string& textName);
void startTextFadeOut(Effects::TextEffect& textEffect, const std::string& textName, float duration = 1.f, std::function<void()> onComplete = nullptr);
void stopTextFadeOut(const std::string& textEffectName, const std::string& textName);
void startTextBounce(Effects::TextEffect& textEffect, const std::string& textName, float speed = 1.f, std::function<void()> onComplete = nullptr);
void stopTextBounce(const std::string& textEffectName, const std::string& textName);
void startTextGlitch(Effects::TextEffect& textEffect, const std::string& textName, float intensity = 0.1f, float duration = 1.f, std::function<void()> onComplete = nullptr);
void stopTextGlitch(const std::string& textEffectName, const std::string& textName);
void startTextNeon(Effects::TextEffect& textEffect, const std::string& textName, const sf::Color& color = sf::Color::Cyan, float pulseSpeed = 2.f, float duration = 1.f, std::function<void()> onComplete = nullptr);
void stopTextNeon(const std::string& textEffectName, const std::string& textName);
void startTextGradient(Effects::TextEffect& textEffect, const std::string& textName, const sf::Color& startColor, const sf::Color& endColor, bool horizontal = true, float duration = 1.f, std::function<void()> onComplete = nullptr);
void stopTextGradient(const std::string& textEffectName, const std::string& textName);
void startTextPopUp(Effects::TextEffect& textEffect, const std::string& textName, float duration = 0.2f, float startScale = 1.5f, std::function<void()> onComplete = nullptr);
void stopTextPopUp(const std::string& textEffectName, const std::string& textName);
void restoreTextNormal(Effects::TextEffect& textEffect, const std::string& textName);
void setTimeScale(float scale);
float getTimeScale() const;
void spriteSlowTime(sf::Sprite& sprite, float timeScale, float duration, std::function<void()> onComplete = nullptr);
void spriteFastMotion(sf::Sprite& sprite, float timeScale, float duration, std::function<void()> onComplete = nullptr);
void spriteTimeStop(sf::Sprite& sprite, float duration, std::function<void()> onComplete = nullptr);
void spriteTimeResume(sf::Sprite& sprite);
void windowSlowTime(float timeScale, float duration, std::function<void()> onComplete = nullptr);
void windowFastMotion(float timeScale, float duration, std::function<void()> onComplete = nullptr);
void windowTimeResume();
float getDeltaTime() const;
size_t getTimerCount() const;
std::vector<std::string> getTimerNames() const;
void printTimers() const;
void stopAllAnimations();
```

### `win/Core/Window.hpp` (7127 octets)

```cpp
#include <win/Core/Window.hpp>
```
- **Namespaces** : `Editor`, `Effects`, `win`

#### Enums

- **`win::AspectRatio`** : `enum class AspectRatio`
  - Valeurs (6) : `Free`, `Ratio16_9`, `Ratio16_10`, `Ratio4_3`, `Ratio21_9`, `Custom`
- **`win::ResolutionPolicy`** : `enum class ResolutionPolicy`
  - Valeurs (7) : `FIXED`, `STRETCH`, `SHOW_ALL`, `NO_BORDER`, `EXPAND`, `EXACT_FIT`, `CUSTOM`

#### Classes & Structures

##### `class win::RenderWindow`

**Methodes publiques / signatures (63) :**
```cpp
RenderWindow(const std::string& title, const sf::VideoMode& mode, const sf::State& state);
~RenderWindow();
void handleEvents();
void update(float dt);
void render();
void engineRun();
bool isOpen() const;
sf::RenderWindow& getRenderWindow();
SceneManager& getScene();
InputManager& getInput();
DebugOverlay& getDebug();
HUD& getHUD();
Editor::LevelEditor& getEditor();
sf::View& getView();
void setVirtualSize(const sf::Vector2f& size);
sf::Vector2f getVirtualSize() const;
void setOutputResolution(const sf::Vector2f& resolution);
sf::Vector2f getOutputResolution() const;
void setKeepAspectRatio(bool keep);
bool getKeepAspectRatio() const;
void setAspectRatio(AspectRatio ratio);
AspectRatio getAspectRatio() const;
void setCustomRatio(float ratio);
void setLetterboxColor(const sf::Color& color);
sf::Color getLetterboxColor() const;
float getCurrentAspectRatio() const;
void setClipToViewport(bool clip);
bool isClipToViewport() const;
void setResolutionPolicy(ResolutionPolicy policy);
ResolutionPolicy getResolutionPolicy() const;
void setDesignSize(const sf::Vector2f& size);
sf::Vector2f getDesignSize() const;
sf::Vector2f getCurrentViewSize() const;
sf::FloatRect getCurrentViewport() const;
sf::IntRect getViewportPixelRect() const;
bool isPointInViewport(const sf::Vector2i& screenPos) const;
void applyViewport(sf::View& view) const;
sf::Vector2f screenToWorld(const sf::Vector2i& screenPos) const;
sf::Vector2f screenToWorld(const sf::Vector2f& screenPos) const;
sf::Vector2i worldToScreen(const sf::Vector2f& worldPos) const;
sf::FloatRect getVisibleArea() const;
bool isLetterboxActive() const;
sf::Vector2f getScaleFactor() const;
void setCustomResolutionFunc(std::function<sf::Vector2f(const sf::Vector2u&, const sf::Vector2f&)> func);
void setOnResolutionChanged(std::function<void(const sf::Vector2f&, const sf::Vector2f&)> callback);
void setClearColor(const sf::Color& color);
sf::Color getClearColor() const;
void setView(const sf::View& view);
void setFullscreen(bool enabled);
void setWindowed(const sf::VideoMode& mode);
void setVSync(bool enabled);
bool getVSync() const;
void setFrameLimit(unsigned int limit);
unsigned int getFrameLimit() const;
void setMaxFrameTime(float seconds);
float getMaxFrameTime() const;
void setAntialiasingLevel(unsigned int level);
unsigned int getAntialiasingLevel() const;
void setTitle(const std::string& title);
bool setIcon(const std::string& iconPath);
void toggleEditor();
bool isEditorVisible() const;
void initEditor(MapLoader& mapLoader, EntityManager& entityManager, Effects::LightSystem& lightSystem, Effects::ParticleSystem* particleSystem = nullptr, TimerManager* timerManager = nullptr);
```

## Entity — Entites : Entity et EntityManager

### Guide & Test d'apprentissage complet — Entity

`win::EntityManager` gere le cycle de vie, la recherche et la mise a jour des objets `win::Entity`.
Point important verifie : la configuration (`autoRemoveDead`, `autoRemoveInactive`, `maxEntities`) passe par `EntityManagerConfig` (`getConfig()` / `setConfig(...)`).

```cpp
// test_entity_complet.cpp — Creation, configuration, tags, recherche, nettoyage
#include <win/Entity/EntityManager.hpp>
#include <iostream>

int main() {
    win::EntityManager em;

    // Configuration via EntityManagerConfig
    win::EntityManagerConfig cfg = em.getConfig();
    cfg.autoRemoveDead = true;
    cfg.autoRemoveInactive = false;
    cfg.maxEntities = 5000;
    em.setConfig(cfg);

    auto player = em.createEntity("Joueur");
    auto enemy  = em.createEntity("Gobelin");
    if (player && enemy) {
        player->setPosition({200.f, 300.f});
        player->setTag("player");
        enemy->setPosition({500.f, 300.f});
        enemy->setTag("enemy");
    }

    float dt = 1.f / 60.f;
    em.update(dt);

    std::cout << "Total entites actives : " << em.getEntityCount() << "\n";
    return 0;
}
```

### `win/Entity/Entity.hpp` (38650 octets)

```cpp
#include <win/Entity/Entity.hpp>
```
- **Namespaces** : `win`

#### Enums

- **`win::CollisionType`** : `enum class CollisionType`
  - Valeurs (4) : `None`, `Box`, `Circle`, `Pixel`
- **`win::EntityType`** : `enum class EntityType`
  - Valeurs (8) : `Player`, `Enemy`, `NPC`, `Projectile`, `Item`, `Obstacle`, `Effect`, `Custom`
- **`win::DamageEffectType`** : `enum class DamageEffectType`
  - Valeurs (3) : `None`, `FlashColor`, `SwapSprite`

#### Classes & Structures

##### `struct win::Component`

**Methodes publiques / signatures (5) :**
```cpp
virtual ~Component() = default;
virtual nlohmann::json toJson() const;
virtual bool fromJson(const nlohmann::json& j);
virtual void toIni(CSimpleIniA& ini, const std::string& section) const;
virtual bool fromIni(CSimpleIniA& ini, const std::string& section);
```

##### `struct win::HealthComponent` `: Component`

**Membres / champs publics (6) :**
```cpp
float health = 100.f;
float maxHealth = 100.f;
bool invincible = false;
float invincibleTimer = 0.f;
nlohmann::json toJson() const override;
void toIni(CSimpleIniA& ini, const std::string& section) const override;
```

**Methodes publiques / signatures (2) :**
```cpp
bool fromJson(const nlohmann::json& j) override;
bool fromIni(CSimpleIniA& ini, const std::string& section) override;
```

##### `struct win::ManaComponent` `: Component`

**Membres / champs publics (5) :**
```cpp
float mana = 100.f;
float maxMana = 100.f;
float regenRate = 0.f;
nlohmann::json toJson() const override;
void toIni(CSimpleIniA& ini, const std::string& section) const override;
```

**Methodes publiques / signatures (2) :**
```cpp
bool fromJson(const nlohmann::json& j) override;
bool fromIni(CSimpleIniA& ini, const std::string& section) override;
```

##### `struct win::ExperienceComponent` `: Component`

**Membres / champs publics (5) :**
```cpp
int level = 1;
int exp = 0;
int expNeeded = 100;
nlohmann::json toJson() const override;
void toIni(CSimpleIniA& ini, const std::string& section) const override;
```

**Methodes publiques / signatures (2) :**
```cpp
bool fromJson(const nlohmann::json& j) override;
bool fromIni(CSimpleIniA& ini, const std::string& section) override;
```

##### `struct win::CombatComponent` `: Component`

**Membres / champs publics (7) :**
```cpp
float damage = 10.f;
float defense = 0.f;
float criticalChance = 0.05f;
float criticalDamage = 1.5f;
float attackSpeed = 1.f;
nlohmann::json toJson() const override;
void toIni(CSimpleIniA& ini, const std::string& section) const override;
```

**Methodes publiques / signatures (2) :**
```cpp
bool fromJson(const nlohmann::json& j) override;
bool fromIni(CSimpleIniA& ini, const std::string& section) override;
```

##### `struct win::MovementComponent` `: Component`

**Membres / champs publics (6) :**
```cpp
float speed = 100.f;
float maxSpeed = 200.f;
float acceleration = 0.f;
float deceleration = 0.f;
nlohmann::json toJson() const override;
void toIni(CSimpleIniA& ini, const std::string& section) const override;
```

**Methodes publiques / signatures (2) :**
```cpp
bool fromJson(const nlohmann::json& j) override;
bool fromIni(CSimpleIniA& ini, const std::string& section) override;
```

##### `struct win::SpriteComponent` `: Component`

**Membres / champs publics (9) :**
```cpp
std::string textureId;
sf::IntRect textureRect;
sf::Color color = sf::Color::White;
bool visible = true;
int zOrder = 0;
bool flipX = false;
bool flipY = false;
nlohmann::json toJson() const override;
void toIni(CSimpleIniA& ini, const std::string& section) const override;
```

**Methodes publiques / signatures (2) :**
```cpp
bool fromJson(const nlohmann::json& j) override;
bool fromIni(CSimpleIniA& ini, const std::string& section) override;
```

##### `struct win::PhysicsComponent` `: Component`

**Membres / champs publics (9) :**
```cpp
float gravity = 0.f;
float friction = 0.98f;
float bounciness = 0.f;
float mass = 1.f;
bool isGrounded = false;
bool affectedByGravity = true;
bool affectedByFriction = true;
nlohmann::json toJson() const override;
void toIni(CSimpleIniA& ini, const std::string& section) const override;
```

**Methodes publiques / signatures (2) :**
```cpp
bool fromJson(const nlohmann::json& j) override;
bool fromIni(CSimpleIniA& ini, const std::string& section) override;
```

##### `struct win::CollisionComponent` `: Component`

**Membres / champs publics (7) :**
```cpp
CollisionType type = CollisionType::Box;
sf::Vector2f offset = {0.f, 0.f};
sf::Vector2f size = {0.f, 0.f};
float radius = 0.f;
bool isTrigger = false;
nlohmann::json toJson() const override;
void toIni(CSimpleIniA& ini, const std::string& section) const override;
```

**Methodes publiques / signatures (2) :**
```cpp
bool fromJson(const nlohmann::json& j) override;
bool fromIni(CSimpleIniA& ini, const std::string& section) override;
```

##### `struct win::TimerComponent` `: Component`

**Membres / champs publics (5) :**
```cpp
float lifeTimer = -1.f;
float flashTimer = 0.f;
sf::Color flashColor = sf::Color::White;
nlohmann::json toJson() const override;
void toIni(CSimpleIniA& ini, const std::string& section) const override;
```

**Methodes publiques / signatures (2) :**
```cpp
bool fromJson(const nlohmann::json& j) override;
bool fromIni(CSimpleIniA& ini, const std::string& section) override;
```

##### `struct win::CustomDataComponent` `: Component`

**Membres / champs publics (2) :**
```cpp
std::unordered_map<std::string, std::any> data;
template<typename T> T get(const std::string& key, const T& defaultValue = T;
```

**Methodes publiques / signatures (3) :**
```cpp
template<typename T> void set(const std::string& key, const T& value);
bool has(const std::string& key) const;
void remove(const std::string& key);
```

##### `class win::Behavior`

**Methodes publiques / signatures (11) :**
```cpp
virtual ~Behavior() = default;
virtual void onEnter(Entity& entity);
virtual void onExit(Entity& entity);
virtual void update(Entity& entity, float dt);
virtual void onCollision(Entity& entity, Entity& other);
virtual void onRender(Entity& entity, sf::RenderWindow& window);
virtual void onDamage(Entity& entity, float amount, Entity* source);
virtual void onDeath(Entity& entity);
virtual void onHeal(Entity& entity, float amount);
virtual void onLevelUp(Entity& entity, int newLevel);
virtual void onExpGain(Entity& entity, int amount);
```

##### `class win::Entity`

**Membres / champs publics (4) :**
```cpp
bool bindWorldPhysics( Physics::WorldPhysics& world, const Physics::BodyConfig& config = Physics::BodyConfig;
void setCollisionBox(const sf::Vector2f& size, const sf::Vector2f& offset =;
void setCollisionCircle(float radius, const sf::Vector2f& offset =;
struct Snapshot { ... };
```

**Methodes publiques / signatures (201) :**
```cpp
Entity();
virtual ~Entity();
Entity(Entity&&) noexcept;
Entity& operator=(Entity&&) noexcept;
uint64_t getUniqueId() const;
void setUniqueId(uint64_t id);
static void resetNextId();
void addTag(const std::string& tag);
void removeTag(const std::string& tag);
bool hasTag(const std::string& tag) const;
const std::vector<std::string>& getAllTags() const;
void clearTags();
HealthComponent& addHealthComponent(float maxHealth = 100.f);
ManaComponent& addManaComponent(float maxMana = 100.f);
ExperienceComponent& addExperienceComponent();
CombatComponent& addCombatComponent();
MovementComponent& addMovementComponent();
SpriteComponent& addSpriteComponent();
PhysicsComponent& addPhysicsComponent();
CollisionComponent& addCollisionComponent();
TimerComponent& addTimerComponent();
CustomDataComponent& addCustomDataComponent();
template<typename T, typename... Args> T& addComponent(Args&&... args);
template<typename T> T* getComponent();
template<typename T> const T* getComponent() const;
template<typename T> bool hasComponent() const;
template<typename T> void removeComponent();
HealthComponent* getHealth();
ManaComponent* getMana();
ExperienceComponent* getExperience();
CombatComponent* getCombat();
MovementComponent* getMovement();
SpriteComponent* getSpriteComp();
PhysicsComponent* getPhysics();
const PhysicsComponent* getPhysics() const;
CollisionComponent* getCollisionComp();
TimerComponent* getTimer();
CustomDataComponent* getCustomData();
void setHealth(float health);
float getHealth() const;
void setMaxHealth(float maxHealth);
float getMaxHealth() const;
float getHealthPercent() const;
void damage(float amount, Entity* source = nullptr);
void heal(float amount);
bool isDead() const;
void setInvincible(bool invincible, float duration = -1.f);
bool isInvincible() const;
void setMana(float mana);
float getMana() const;
void setMaxMana(float maxMana);
float getMaxMana() const;
float getManaPercent() const;
void useMana(float amount);
void restoreMana(float amount);
void setLevel(int level);
int getLevel() const;
void addExp(int exp);
int getExp() const;
int getExpNeeded() const;
void setDamage(float damage);
float getDamage() const;
void setDefense(float defense);
float getDefense() const;
void setCriticalChance(float chance);
float getCriticalChance() const;
void setSpeed(float speed);
float getSpeed() const;
void setMaxSpeed(float maxSpeed);
float getMaxSpeed() const;
void addBehavior(std::unique_ptr<Behavior> behavior);
void removeBehavior(size_t index);
void clearBehaviors();
const std::vector<std::unique_ptr<Behavior>>& getBehaviors() const;
virtual void onEnter();
virtual void onExit();
virtual void update(float dt);
virtual void render(sf::RenderWindow& window);
virtual void onCollision(Entity& other);
void notifyCollisionEnter(Entity& other);
void notifyCollisionExit(Entity& other);
void setSprite(const sf::Texture& texture, bool resetRect = true);
void setSpriteRect(const sf::IntRect& rect);
void createRect(float width, float height, const sf::Color& color);
void createCircle(float radius, const sf::Color& color);
void setTexture(const sf::Texture* texture, bool resetRect = true);
void addAnimationSpritesheet(const std::string& name, int frameWidth, int frameHeight, int frameCount, float fps, int row = 0, bool repeat = true);
void addAnimationFrames(const std::string& name, std::vector<sf::Texture*> frames, float fps, bool repeat = true);
void addAnimation(const Animation& animation);
void playAnimation(const std::string& name);
void playAnimation(const std::string& name, bool loop);
void stopAnimation();
const std::string& getCurrentAnimation() const;
void setAnimationSpeed(const std::string& name, float speed);
void unbindWorldPhysics();
bool isWorldPhysicsBound() const;
const std::string& getWorldPhysicsBodyTag() const;
void syncWorldPhysics();
bool bindCollisionSystem( Physics::CollisionSystem& system, Physics::BodyType type = Physics::BodyType::Dynamic);
void unbindCollisionSystem();
bool isCollisionSystemBound() const;
bool isPhysicsBound() const;
Physics::PhysicsBackend getPhysicsBackend() const;
const std::string& getCollisionSystemColliderTag() const;
void syncCollisionSystem();
void setPosition(float x, float y);
void setPosition(const sf::Vector2f& pos);
void move(float x, float y);
void move(const sf::Vector2f& offset);
sf::Vector2f getPosition() const;
sf::Vector2f getPreviousPosition() const;
void setVelocity(float x, float y);
void setVelocity(const sf::Vector2f& vel);
void addVelocity(float x, float y);
void addVelocity(const sf::Vector2f& vel);
sf::Vector2f getVelocity() const;
void setAcceleration(float x, float y);
void setAcceleration(const sf::Vector2f& acc);
sf::Vector2f getAcceleration() const;
void setScale(float x, float y);
void setScale(const sf::Vector2f& scale);
sf::Vector2f getScale() const;
void setRotation(float angle);
float getRotation() const;
void rotate(float angle);
void setFlipX(bool flip);
void setFlipY(bool flip);
bool getFlipX() const;
bool getFlipY() const;
void setTag(const std::string& tag);
const std::string& getTag() const;
void setName(const std::string& name);
const std::string& getName() const;
void setType(EntityType type);
EntityType getType() const;
void setActive(bool active);
bool isActive() const;
void setVisible(bool visible);
bool isVisible() const;
void setZOrder(int z);
int getZOrder() const;
void setGravity(float gravity);
float getGravity() const;
void setFriction(float friction);
float getFriction() const;
void setGrounded(bool grounded);
bool isGrounded() const;
void setAffectedByGravity(bool affected);
bool isAffectedByGravity() const;
void setAffectedByFriction(bool affected);
bool isAffectedByFriction() const;
void applyForce(const sf::Vector2f& force);
void applyImpulse(const sf::Vector2f& impulse);
void setCollisionType(CollisionType type);
CollisionType getCollisionType() const;
sf::FloatRect getCollisionBounds() const;
float getCollisionRadius() const;
sf::Vector2f getCollisionCenter() const;
bool checkCollision(const Entity& other) const;
void setTrigger(bool isTrigger);
bool isTrigger() const;
void setOnCollisionEnter(std::function<void(Entity&)> callback);
void setOnCollisionExit(std::function<void(Entity&)> callback);
void setLifeTimer(float seconds);
void flash(const sf::Color& color, float duration);
void stopFlash();
void setDamageEffectType(DamageEffectType type);
void setDamageFlashColor(const sf::Color& color);
void setDamageFlashDuration(float duration);
void setDamageSwapTexture(const sf::Texture& tex);
void setAutoInvincibleOnDamage(bool enabled);
void setDamageInvincibleDuration(float duration);
void setInvincibleBlink(bool blink);
void setParent(Entity* parent);
Entity* getParent() const;
void addChild(Entity* child);
void removeChild(Entity* child);
void clearChildren();
void setLocalOffset(const sf::Vector2f& offset);
sf::Vector2f getLocalOffset() const;
const std::vector<Entity*>& getChildren() const;
sf::Vector2f getWorldPosition() const;
sf::Sprite& getSprite();
sf::RectangleShape& getRect();
sf::CircleShape& getCircle();
void setOriginCenter();
void setOrigin(float x, float y);
void setColor(const sf::Color& color);
sf::Color getColor() const;
void setAlpha(uint8_t alpha);
void setOutline(float thickness, const sf::Color& color);
float distanceTo(const Entity& other) const;
float distanceTo(const sf::Vector2f& point) const;
sf::Vector2f directionTo(const Entity& other) const;
sf::Vector2f directionTo(const sf::Vector2f& point) const;
Snapshot createSnapshot() const;
void restoreSnapshot(const Snapshot& snapshot);
nlohmann::json toJson() const;
bool fromJson(const nlohmann::json& j);
void toIni(CSimpleIniA& ini, const std::string& section) const;
bool fromIni(CSimpleIniA& ini, const std::string& section);
```

### `win/Entity/EntityManager.hpp` (16967 octets)

```cpp
#include <win/Entity/EntityManager.hpp>
```
- **Namespaces** : `detail`, `win`

#### Classes & Structures

##### `class win::detail::RecursiveSharedMutex`

**Methodes publiques / signatures (6) :**
```cpp
void lock();
bool try_lock();
void unlock();
void lock_shared();
bool try_lock_shared();
void unlock_shared();
```

##### `struct win::EntityManagerConfig`

**Membres / champs publics (7) :**
```cpp
bool enableYSort = false;
bool enableQuadtree = false;
bool autoRemoveDead = true;
bool autoRemoveInactive = false;
bool threadSafe = false;
size_t maxEntities = 10000;
float updateRate = 0.f;
```

##### `class win::EntityManager`

**Membres / champs publics (1) :**
```cpp
struct RaycastHit { ... };
```

**Methodes publiques / signatures (107) :**
```cpp
EntityManager();
explicit EntityManager(const EntityManagerConfig& config);
~EntityManager();
void setConfig(const EntityManagerConfig& config);
const EntityManagerConfig& getConfig() const;
void setWorldBounds(const sf::FloatRect& bounds);
void enableQuadtree(bool enable);
void enableYSort(bool enable);
bool isYSort() const;
void setMaxEntities(size_t max);
bool setPhysicsBackend(Physics::PhysicsBackend backend, Physics::WorldPhysics* world = nullptr, Physics::CollisionSystem* collisionSystem = nullptr);
Physics::PhysicsBackend getPhysicsBackend() const;
bool configureMapLoader(MapLoader& mapLoader);
template<typename T, typename... Args> T& createEntity(const std::string& tag, Args&&... args);
Entity& createEntity(const std::string& tag);
Entity& createEntity(const std::string& tag, const sf::Vector2f& position);
Entity& createPlayer(const std::string& tag = "player");
Entity& createEnemy(const std::string& tag = "enemy");
Entity& createNPC(const std::string& tag = "npc");
Entity& createProjectile(const std::string& tag = "projectile");
Entity& createItem(const std::string& tag = "item");
Entity& add(const std::string& tag, std::unique_ptr<Entity> entity);
void remove(const std::string& tag);
void remove(Entity* entity);
void remove(uint64_t uniqueId);
void removeAll();
void clear();
Entity& get(const std::string& tag);
Entity* getPtr(const std::string& tag);
Entity* getById(uint64_t uniqueId);
template<typename T> T& getAs(const std::string& tag);
bool exists(const std::string& tag) const;
bool exists(uint64_t uniqueId) const;
size_t getCount() const;
size_t getActiveCount() const;
bool isEmpty() const;
std::vector<Entity*> getAll();
std::vector<Entity*> getAllActive();
std::vector<std::string> getAllTags() const;
std::vector<Entity*> getByTag(const std::string& tag);
std::vector<Entity*> getByTags(const std::vector<std::string>& tags, bool matchAll = true);
std::vector<Entity*> getByType(EntityType type);
std::vector<Entity*> getByName(const std::string& name);
std::vector<Entity*> getInRadius(const sf::Vector2f& center, float radius);
std::vector<Entity*> getInRect(const sf::FloatRect& rect);
std::vector<Entity*> getInView(const sf::View& view);
Entity* getNearest(const sf::Vector2f& point, const std::string& tag = "");
Entity* getNearest(const sf::Vector2f& point, std::function<bool(Entity*)> filter);
void addToGroup(const std::string& groupName, const std::string& entityTag);
void addToGroup(const std::string& groupName, Entity* entity);
void removeFromGroup(const std::string& groupName, const std::string& entityTag);
void removeFromGroup(const std::string& groupName, Entity* entity);
std::vector<Entity*> getGroup(const std::string& groupName);
bool isInGroup(const std::string& groupName, Entity* entity) const;
void clearGroup(const std::string& groupName);
std::vector<std::string> getGroupNames() const;
std::vector<Entity*> getByAnyTag(const std::vector<std::string>& tags);
std::vector<Entity*> getByAllTags(const std::vector<std::string>& tags);
void addTagToEntity(const std::string& entityTag, const std::string& tag);
void removeTagFromEntity(const std::string& entityTag, const std::string& tag);
void markSortDirty();
void sortEntities();
void sortByDistance(const sf::Vector2f& point);
void sortByHealth();
void sortByLevel();
void sortByCustom(std::function<bool(Entity*, Entity*)> comparator);
void checkCollisions();
std::vector<std::pair<Entity*, Entity*>> getCollisions();
std::vector<Entity*> queryPoint(const sf::Vector2f& point);
std::vector<Entity*> queryRect(const sf::FloatRect& rect);
std::vector<Entity*> queryCircle(const sf::Vector2f& center, float radius);
RaycastHit raycast(const sf::Vector2f& origin, const sf::Vector2f& direction, float maxDistance = 10000.f);
std::vector<RaycastHit> raycastAll(const sf::Vector2f& origin, const sf::Vector2f& direction, float maxDistance = 10000.f);
void update(float dt);
bool stepPhysics(float dt);
void syncPhysics();
void syncWorldPhysics();
void syncCollisionSystem();
void updateAsync(float dt);
void render(sf::RenderWindow& window);
void renderSorted(sf::RenderWindow& window);
void renderDebug(sf::RenderWindow& window);
void renderCollisions(sf::RenderWindow& window);
std::vector<Entity*> filter(std::function<bool(Entity*)> predicate);
void forEach(std::function<void(Entity&)> func);
void forEachActive(std::function<void(Entity&)> func);
void forEachInRadius(const sf::Vector2f& center, float radius, std::function<void(Entity&)> func);
void removeDeadEntities();
void removeInactiveEntities();
void removeOutOfBounds(const sf::FloatRect& bounds);
void cleanup();
nlohmann::json toJson() const;
bool fromJson(const nlohmann::json& j);
bool saveToFile(const std::string& filePath) const;
bool loadFromFile(const std::string& filePath);
void toIni(CSimpleIniA& ini, const std::string& section = "Entities") const;
bool fromIni(CSimpleIniA& ini, const std::string& section = "Entities");
void setOnEntityAdded(std::function<void(Entity&)> callback);
void setOnEntityRemoved(std::function<void(Entity&)> callback);
void setOnEntityDestroyed(std::function<void(Entity&)> callback);
void setOnCollision(std::function<void(Entity&, Entity&)> callback);
const Stats& getStats() const;
void printStats() const;
void resetStats();
void waitForPending();
void clearPending();
void setThreadSafe(bool enable);
```

## Input — Entrees : Clavier, Souris, Manettes (SDL3 + SFML)

### Guide & Test d'apprentissage complet — Input

`win::InputManager` centralise clavier, souris, manettes (via la base `GameControllerMapping.hpp`), et le mapping d'actions.

```cpp
// Extrait d'utilisation dans une win::Scene::update(float& dt)
void update(float& dt) override {
    sf::Vector2f move{0.f, 0.f};
    if (m_input.isKeyPressed(sf::Keyboard::Key::Left) || m_input.isKeyPressed(sf::Keyboard::Key::Q))  move.x -= 1.f;
    if (m_input.isKeyPressed(sf::Keyboard::Key::Right)|| m_input.isKeyPressed(sf::Keyboard::Key::D))  move.x += 1.f;
    if (m_input.isKeyPressed(sf::Keyboard::Key::Up)   || m_input.isKeyPressed(sf::Keyboard::Key::Z))  move.y -= 1.f;
    if (m_input.isKeyPressed(sf::Keyboard::Key::Down) || m_input.isKeyPressed(sf::Keyboard::Key::S))  move.y += 1.f;
    // Utiliser move * vitesse * dt pour deplacer le joueur
}
```

### `win/Input/InputManager.hpp` (27456 octets)

```cpp
#include <win/Input/InputManager.hpp>
```
- **Namespaces** : `win`

#### Enums

- **`win::Direction8Way`** : `enum class Direction8Way`
  - Valeurs (9) : `Neutral = 0`, `Up = 1`, `UpRight = 2`, `Right = 3`, `DownRight = 4`, `Down = 5`, `DownLeft = 6`, `Left = 7`, `UpLeft = 8`
- **`win::GamepadAxis`** : `enum class GamepadAxis : uint8_t`
  - Valeurs (8) : `LeftX`, `LeftY`, `RightX`, `RightY`, `TriggerL`, `TriggerR`, `DpadX`, `DpadY`
- **`win::KeyShortcut`** : `enum class KeyShortcut`
  - Valeurs (52) : `None`, `Ctrl_C`, `Ctrl_V`, `Ctrl_X`, `Ctrl_Z`, `Ctrl_Y`, `Ctrl_A`, `Ctrl_S`, `Ctrl_O`, `Ctrl_N`, `Ctrl_Q`, `Ctrl_W`, `Ctrl_E`, `Ctrl_R`, `Ctrl_T`, `Ctrl_P`, `Ctrl_F5`, `Alt_Tab`, `Alt_F4`, `Alt_Enter`, `Shift_Tab`, `Shift_Delete`, `Shift_F11`, `F1`, `F2`, `F3`, `F4`, `F5`, `F6`, `F7`, `F8`, `F9`, `F10`, `F11`, `F12`, `Space`, `Enter`, `Escape`, `Tab`, `Backspace`, `Delete`, `Insert`, `PrintScreen`, `Pause`, `Up`, `Down`, `Left`, `Right`, `Home`, `End`, `PageUp`, `PageDown`
- **`win::ReplayMode`** : `enum class ReplayMode`
  - Valeurs (4) : `None`, `Recording`, `Playing`, `Paused`

#### Classes & Structures

##### `struct win::DirectionBinding`

**Membres / champs publics (6) :**
```cpp
std::array<sf::Keyboard::Key, 4> keyboardKeys{{ sf::Keyboard::Key::Up, sf::Keyboard::Key::Down, sf::Keyboard::Key::Left, sf::Keyboard::Key::Right }};
unsigned int gamepadId = 0;
bool useKeyboard = true;
bool useGamepad = true;
bool useDpad = true;
bool useLeftStick = true;
```

##### `struct win::GamepadAxisMapping`

**Membres / champs publics (2) :**
```cpp
GamepadAxis source = GamepadAxis::LeftX;
bool inverted = false;
```

##### `struct win::GamepadMapping`

**Membres / champs publics (4) :**
```cpp
std::string name;
std::unordered_map<std::string, unsigned int> actions;
std::string gamepadId;
std::array<GamepadAxisMapping, 8> axes{{ {GamepadAxis::LeftX, false}, {GamepadAxis::LeftY, false}, {GamepadAxis::RightX, false}, {GamepadAxis::RightY, false}, {GamepadAxis::TriggerL, false}, {GamepadAxis::TriggerR, false}, {GamepadAxis::DpadX, false}, {GamepadAxis::DpadY, false} }};
```

##### `struct win::TimedInput`

**Membres / champs publics (18) :**
```cpp
sf::Keyboard::Key key = sf::Keyboard::Key::Unknown;
sf::Mouse::Button mouseButton = sf::Mouse::Button::Left;
sf::Mouse::Wheel mouseWheel = sf::Mouse::Wheel::Vertical;
unsigned int gamepadButton = 0;
int gamepadId = 0;
GamepadAxis gamepadAxis = GamepadAxis::LeftX;
float axisValue = 0.f;
float wheelDelta = 0.f;
Direction8Way direction = Direction8Way::Neutral;
float timestamp = 0.f;
uint64_t seqId = 0;
bool isKeyboard = false;
bool isMouse = false;
bool isMouseWheel = false;
bool isGamepad = false;
bool isGamepadAxis = false;
bool isDirection = false;
bool isPressed = false;
```

**Methodes publiques / signatures (4) :**
```cpp
nlohmann::json toJson() const;
static TimedInput fromJson(const nlohmann::json& j);
void toIni(CSimpleIniA& ini, const std::string& section, int index) const;
static TimedInput fromIni(CSimpleIniA& ini, const std::string& section, int index);
```

##### `struct win::InputEvent`

**Enums imbriques :**
- `Type` : `KeyPressed`, `KeyReleased`, `MousePressed`, `MouseReleased`, `GamepadPressed`, `GamepadReleased`, `GamepadConnected`, `GamepadDisconnected`, `MouseWheelScrolled`

**Membres / champs publics (5) :**
```cpp
Type type = Type::KeyPressed;
int code = 0;
int gamepadId = 0;
float timestamp = 0.f;
float value = 0.f;
```

**Methodes publiques / signatures (4) :**
```cpp
nlohmann::json toJson() const;
static InputEvent fromJson(const nlohmann::json& j);
void toIni(CSimpleIniA& ini, const std::string& section, int index) const;
static InputEvent fromIni(CSimpleIniA& ini, const std::string& section, int index);
```

##### `struct win::ComboElement`

**Enums imbriques :**
- `Type` : `Key`, `Direction`, `AnyKey`, `AnyDirection`, `Hold`, `Release`, `MouseButton`, `GamepadButton`, `MouseWheel`

**Membres / champs publics (11) :**
```cpp
Type type = Type::Key;
sf::Keyboard::Key key = sf::Keyboard::Key::Unknown;
sf::Mouse::Button mouseButton = sf::Mouse::Button::Left;
sf::Mouse::Wheel mouseWheel = sf::Mouse::Wheel::Vertical;
unsigned int gamepadButton = 0;
int gamepadId = 0;
int wheelSign = 1;
Direction8Way direction = Direction8Way::Neutral;
float maxTime = 0.3f;
float holdTime = 0.f;
bool optional = false;
```

**Methodes publiques / signatures (5) :**
```cpp
std::string toString() const;
nlohmann::json toJson() const;
static ComboElement fromJson(const nlohmann::json& j);
void toIni(CSimpleIniA& ini, const std::string& section, int index) const;
static ComboElement fromIni(CSimpleIniA& ini, const std::string& section, int index);
```

##### `struct win::Combo`

**Membres / champs publics (10) :**
```cpp
std::string id;
std::string name;
std::vector<ComboElement> sequence;
std::function<void()> onTrigger;
std::function<void(float)> onProgress;
int priority = 0;
bool cancelable = true;
bool once = true;
float maxTotalTime = 1.f;
std::vector<std::string> requiredTags;
```

**Methodes publiques / signatures (5) :**
```cpp
std::string getSequenceString() const;
nlohmann::json toJson() const;
static Combo fromJson(const nlohmann::json& j);
void toIni(CSimpleIniA& ini, const std::string& section) const;
static Combo fromIni(CSimpleIniA& ini, const std::string& section);
```

##### `struct win::ReplayFrame`

**Membres / champs publics (5) :**
```cpp
uint32_t frameNumber = 0;
float deltaTime = 0.f;
std::vector<TimedInput> inputs;
std::vector<InputEvent> events;
uint32_t randomSeed = 0;
```

**Methodes publiques / signatures (4) :**
```cpp
nlohmann::json toJson() const;
static ReplayFrame fromJson(const nlohmann::json& j);
void toIni(CSimpleIniA& ini, const std::string& section, int index) const;
static ReplayFrame fromIni(CSimpleIniA& ini, const std::string& section, int index);
```

##### `struct win::ReplayMetadata`

**Membres / champs publics (8) :**
```cpp
std::string gameVersion;
std::string sceneName;
std::chrono::system_clock::time_point startTime;
float totalDuration = 0.f;
uint32_t totalFrames = 0;
uint32_t inputCount = 0;
std::string playerName;
int playerLevel = 1;
```

**Methodes publiques / signatures (4) :**
```cpp
nlohmann::json toJson() const;
static ReplayMetadata fromJson(const nlohmann::json& j);
void toIni(CSimpleIniA& ini, const std::string& section) const;
static ReplayMetadata fromIni(CSimpleIniA& ini, const std::string& section);
```

##### `struct win::InputCallbacks`

**Membres / champs publics (12) :**
```cpp
std::function<void(sf::Keyboard::Key)> onKeyPressed;
std::function<void(sf::Keyboard::Key)> onKeyReleased;
std::function<void(sf::Mouse::Button)> onMousePressed;
std::function<void(sf::Mouse::Button)> onMouseReleased;
std::function<void(int, unsigned int)> onGamepadButtonPressed;
std::function<void(int, unsigned int)> onGamepadButtonReleased;
std::function<void(int)> onGamepadConnected;
std::function<void(int)> onGamepadDisconnected;
std::function<void(const std::string&)> onAnyKey;
std::function<void(const std::string&)> onComboTriggered;
std::function<void(const ReplayFrame&)> onFrameRecorded;
std::function<void(const ReplayFrame&)> onFramePlayed;
```

##### `class win::InputManager`

**Membres / champs publics (1) :**
```cpp
void startRecording(const ReplayMetadata& metadata =;
```

**Methodes publiques / signatures (198) :**
```cpp
InputManager();
~InputManager();
InputManager(const InputManager&) = delete;
InputManager& operator=(const InputManager&) = delete;
InputManager(InputManager&&) = delete;
InputManager& operator=(InputManager&&) = delete;
void setInputsBlocked(bool blocked);
bool areInputsBlocked() const;
void bindShortcut(KeyShortcut shortcut, std::function<void()> callback);
void unbindShortcut(KeyShortcut shortcut);
bool isShortcutPressed(KeyShortcut shortcut) const;
void clearShortcuts();
void bindCommonShortcuts();
void bindEditorShortcuts();
void bindDebugShortcuts();
void bind(const std::string& action, sf::Keyboard::Key key);
void unbind(const std::string& action);
bool isActionPressed(const std::string& action) const;
bool isActionHeld(const std::string& action) const;
bool isActionReleased(const std::string& action) const;
bool isKeyPressed(sf::Keyboard::Key key) const;
bool isKeyHeld(sf::Keyboard::Key key) const;
bool isKeyReleased(sf::Keyboard::Key key) const;
bool isKeyJustPressed(sf::Keyboard::Key key) const;
bool isKeyJustReleased(sf::Keyboard::Key key) const;
bool isMouseJustPressed(sf::Mouse::Button button) const;
bool isMouseJustReleased(sf::Mouse::Button button) const;
bool isAnyKeyJustPressed() const;
bool isAnyKeyJustReleased() const;
bool isAnyMouseJustPressed() const;
bool isAnyMouseJustReleased() const;
bool isAnyKeyPressed() const;
bool isAnyKeyReleased() const;
sf::Keyboard::Key getLastKeyPressed() const;
bool isAnyMousePressed() const;
bool isAnyMouseReleased() const;
sf::Mouse::Button getLastMousePressed() const;
bool isAnyGamepadPressed() const;
bool isAnyGamepadReleased() const;
unsigned int getLastGamepadButton() const;
int getLastGamepadId() const;
bool isAnyInputPressed() const;
void setBufferDuration(float seconds);
float getBufferDuration() const;
void clearInputBuffer();
const std::vector<TimedInput>& getInputBuffer() const;
std::vector<TimedInput> getInputsSince(float seconds) const;
bool wasKeyPressedInBuffer(sf::Keyboard::Key key, float seconds) const;
bool wasSequenceInBuffer(const std::vector<sf::Keyboard::Key>& sequence, float seconds) const;
void addCombo(const Combo& combo);
void removeCombo(const std::string& id);
bool hasCombo(const std::string& id) const;
Combo* getCombo(const std::string& id);
void clearCombos();
Combo& createCombo(const std::string& id, const std::string& name);
Combo& addKeyElement(Combo& combo, sf::Keyboard::Key key, float maxTime = 0.3f, bool optional = false);
Combo& addDirectionElement(Combo& combo, Direction8Way dir, float maxTime = 0.3f, bool optional = false);
Combo& addAnyKeyElement(Combo& combo, float maxTime = 0.3f, bool optional = false);
Combo& addHoldElement(Combo& combo, sf::Keyboard::Key key, float holdTime, bool optional = false);
Combo& addReleaseElement(Combo& combo, sf::Keyboard::Key key, bool optional = false);
Combo& addMouseButtonElement(Combo& combo, sf::Mouse::Button button, float maxTime = 0.3f, bool optional = false);
Combo& addGamepadButtonElement(Combo& combo, unsigned int gamepadId, unsigned int button, float maxTime = 0.3f, bool optional = false);
Combo& addMouseWheelElement(Combo& combo, sf::Mouse::Wheel wheel, int sign, float maxTime = 0.3f, bool optional = false);
void addPlayerTag(const std::string& tag);
void removePlayerTag(const std::string& tag);
bool hasPlayerTag(const std::string& tag) const;
void clearPlayerTags();
Direction8Way getCurrentDirection() const;
std::string getDirectionName(Direction8Way dir) const;
void setDirectionBinding(const DirectionBinding& binding);
DirectionBinding getDirectionBinding() const;
bool isMousePressed(sf::Mouse::Button button) const;
bool isMouseHeld(sf::Mouse::Button button) const;
bool isMouseReleased(sf::Mouse::Button button) const;
sf::Vector2i getMousePosition() const;
sf::Vector2f getMousePositionWorld(const sf::RenderWindow& window) const;
sf::Vector2f getMouseDelta() const;
void resetMouseDelta();
void startTextInput(size_t maxLength = 64);
void stopTextInput();
void clearText();
void setText(const std::string& text);
const std::string& getText() const;
bool textChanged() const;
bool isTextActive() const;
void bindButton(const std::string& action, unsigned int button);
void setDeadzone(float deadzone);
bool isGamepadConnected(unsigned int id = 0) const;
std::string getGamepadName(unsigned int id = 0) const;
bool rumbleGamepad(unsigned int id, uint16_t lowFrequency, uint16_t highFrequency, uint32_t durationMs);
int getConnectedGamepadsCount() const;
std::vector<int> getConnectedGamepadIds() const;
bool isButtonPressed(unsigned int button, unsigned int id = 0) const;
bool isButtonHeld(unsigned int button, unsigned int id = 0) const;
bool isButtonReleased(unsigned int button, unsigned int id = 0) const;
bool isGamepadActionPressed(const std::string& action, unsigned int id = 0) const;
bool isGamepadActionHeld(const std::string& action, unsigned int id = 0) const;
bool isGamepadActionReleased(const std::string& action, unsigned int id = 0) const;
float getLeftX(unsigned int id = 0) const;
float getLeftY(unsigned int id = 0) const;
float getRightX(unsigned int id = 0) const;
float getRightY(unsigned int id = 0) const;
float getTriggerL(unsigned int id = 0) const;
float getTriggerR(unsigned int id = 0) const;
sf::Vector2f getLeftStick(unsigned int id = 0) const;
sf::Vector2f getRightStick(unsigned int id = 0) const;
float getDpadX(unsigned int id = 0) const;
float getDpadY(unsigned int id = 0) const;
bool isGamepadLeft(unsigned int id = 0) const;
bool isGamepadRight(unsigned int id = 0) const;
bool isGamepadUp(unsigned int id = 0) const;
bool isGamepadDown(unsigned int id = 0) const;
bool isDpadLeftPressed(unsigned int id = 0) const;
bool isDpadLeftHeld(unsigned int id = 0) const;
bool isDpadLeftReleased(unsigned int id = 0) const;
bool isDpadRightPressed(unsigned int id = 0) const;
bool isDpadRightHeld(unsigned int id = 0) const;
bool isDpadRightReleased(unsigned int id = 0) const;
bool isDpadUpPressed(unsigned int id = 0) const;
bool isDpadUpHeld(unsigned int id = 0) const;
bool isDpadUpReleased(unsigned int id = 0) const;
bool isDpadDownPressed(unsigned int id = 0) const;
bool isDpadDownHeld(unsigned int id = 0) const;
bool isDpadDownReleased(unsigned int id = 0) const;
std::string getGamepadButtonName(unsigned int id, unsigned int button) const;
bool saveGamepadMappings(const std::string& filePath) const;
bool loadGamepadMappings(const std::string& filePath);
void setGamepadMapping(unsigned int id, const GamepadMapping& mapping);
GamepadMapping getGamepadMapping(unsigned int id) const;
void bindGamepadAction(unsigned int id, const std::string& action, unsigned int button);
void setGamepadAxisMapping(unsigned int id, GamepadAxis target, GamepadAxis source, bool inverted = false);
void clearGamepadMapping(unsigned int id);
GamepadMapping getDefaultMapping(const std::string& gamepadName) const;
void startRemapping(const std::string& action, unsigned int gamepadId = 0);
void stopRemapping();
void startKeyboardRemapping(const std::string& action);
void stopKeyboardRemapping();
bool isKeyboardRemapping() const;
std::string getKeyboardRemappingAction() const;
bool isRemapping() const;
std::string getRemappingAction() const;
bool isGamepadSupported(unsigned int id) const;
std::vector<std::string> getSupportedGamepadNames() const;
GamepadMapping getXboxMapping() const;
GamepadMapping getPlayStationMapping() const;
GamepadMapping getNintendoMapping() const;
GamepadMapping getGenericMapping() const;
void stopRecording();
bool saveReplay(const std::string& filePath);
bool loadReplay(const std::string& filePath);
void startPlayback();
void pausePlayback();
void resumePlayback();
void stopPlayback();
void seekToFrame(uint32_t frame);
void seekToTime(float seconds);
ReplayMode getReplayMode() const;
bool isRecording() const;
bool isPlaying() const;
bool isReplayPaused() const;
uint32_t getCurrentReplayFrame() const;
uint32_t getTotalReplayFrames() const;
float getReplayProgress() const;
void setTargetFrameRate(float fps);
float getTargetFrameRate() const;
void setOnReplayStart(std::function<void()> callback);
void setOnReplayEnd(std::function<void()> callback);
void setOnReplayProgress(std::function<void(uint32_t,uint32_t)> callback);
bool exportReplayToJson(const std::string& filePath);
bool importReplayFromJson(const std::string& filePath);
std::string getReplayAsJson() const;
bool loadReplayFromJsonString(const std::string& jsonString);
bool saveBindingsToIni(const std::string& filePath);
bool loadBindingsFromIni(const std::string& filePath);
bool saveCombosToIni(const std::string& filePath);
bool loadCombosFromIni(const std::string& filePath);
bool saveReplayToIni(const std::string& filePath);
bool loadReplayFromIni(const std::string& filePath);
bool saveShortcutsToIni(const std::string& filePath);
bool loadShortcutsFromIni(const std::string& filePath);
void toIni(CSimpleIniA& ini) const;
void fromIni(CSimpleIniA& ini);
void setCallbacks(const InputCallbacks& callbacks);
void onAnyKey(std::function<void(const std::string&)> callback);
void onComboTriggered(std::function<void(const std::string&)> callback);
void onGamepadConnection(std::function<void(int,bool)> callback);
void debugGamepadAxes(unsigned int id = 0) const;
void debugAllGamepadInputs(unsigned int id = 0) const;
void handleEvents(const sf::Event& event);
bool injectInput(const TimedInput& input);
void clearInjectedInputs();
void update(float dt);
void update();
void updateReplay(float dt);
const std::vector<InputEvent>& getPendingEvents() const;
void clearPendingEvents();
uint32_t getRandomSeed() const;
void setRandomSeed(uint32_t seed);
```

## Graphics — Graphismes : Cameras, Maps Tiled, Culling, SpriteBatch

### Guide & Test d'apprentissage complet — Graphics

Regroupe `Camera2D`, `CameraManager`, `FrustumCulling`, `MapLoader` (Tiled `.tmx` via `tmxlite`) et `SpriteBatch`.
**Astuce verifiee (`Camera2D.cpp`)** : `Camera2D` initialise sa vue centree sur `{0, 0}` et `setPosition()` ne met pas a jour `m_view` tant que `update(dt)` n'a pas ete appele. Pour une interface ou scene en `0..1920 x 0..1080`, configure explicitement :
```cpp
sf::View uiView;
uiView.setSize({1920.f, 1080.f});
uiView.setCenter({960.f, 540.f});
window.setView(uiView);
```

### `win/Graphics/Camera2D.hpp` (3034 octets)

```cpp
#include <win/Graphics/Camera2D.hpp>
```
- **Namespaces** : `win`

#### Classes & Structures

##### `class win::Camera2D`

**Methodes publiques / signatures (38) :**
```cpp
Camera2D(float width, float height);
void update(float dt);
void setPosition(float x, float y);
void setPosition(const sf::Vector2f& pos);
void move(float x, float y);
void move(const sf::Vector2f& offset);
sf::Vector2f getPosition() const;
void follow(const sf::Vector2f& target);
void stopFollow();
void setLerpSpeed(float speed);
void setFollowTargets(const std::vector<sf::Vector2f>& targets);
void stopFollowMultiple();
void setMultiPadding(float padding);
void setMultiMaxZoom(float maxZoom);
void setMultiMinZoom(float minZoom);
void setZoom(float zoom);
void zoomIn(float amount);
void zoomOut(float amount);
float getZoom() const;
void setZoomLimits(float minZoom, float maxZoom);
void setZoomLerpSpeed(float speed);
void fixAspectRatio(float viewportW, float viewportH);
void enableDeadzone(float x, float y, float w, float h);
void disableDeadzone();
void enableLookAhead(float distance = 80.f);
void disableLookAhead();
void shake(float duration, float intensity);
void setBounds(float x, float y, float width, float height);
void setBounds(const sf::FloatRect& bounds);
void removeBounds();
void moveTo(float x, float y, float speed);
void moveTo(const sf::Vector2f& pos, float speed);
void setViewport(float left, float top, float width, float height);
sf::FloatRect getViewport() const;
const sf::View& getView() const;
void apply(sf::RenderWindow& window);
bool isFollowingMultiple() const;
bool shouldSplit() const;
```

### `win/Graphics/CameraManager.hpp` (2438 octets)

```cpp
#include <win/Graphics/CameraManager.hpp>
```
- **Namespaces** : `win`

#### Enums

- **`win::SplitScreenType`** : `enum class SplitScreenType`
  - Valeurs (7) : `None`, `Horizontal`, `Vertical`, `Quad`, `ThreeTop`, `ThreeBottom`, `Dynamic`

#### Classes & Structures

##### `class win::CameraManager`

**Methodes publiques / signatures (21) :**
```cpp
CameraManager() = default;
void addCamera(const std::string& name, float width, float height);
void removeCamera(const std::string& name);
Camera2D& getCamera(const std::string& name);
void setActive(const std::string& name);
Camera2D& getActive();
bool hasCamera(const std::string& name) const;
void setupSinglePlayer(float width, float height);
void setupTwoPlayers(float width, float height, SplitScreenType type = SplitScreenType::Vertical);
void setupThreePlayers(float width, float height, SplitScreenType type = SplitScreenType::ThreeTop);
void setupFourPlayers(float width, float height);
void enableDynamicSplit(float width, float height, float splitThreshold = 600.f, float mergeThreshold = 400.f);
void disableDynamicSplit();
void updateDynamicSplit(const std::vector<sf::Vector2f>& playerPositions, float dt);
bool isSplit() const;
bool isDynamic() const;
void setOnSplitChanged(std::function<void(bool)> cb);
void update(float dt);
void apply(const std::string& name, sf::RenderWindow& window);
void applyAll(sf::RenderWindow& window);
size_t getCount() const;
```

### `win/Graphics/FrustumCulling.hpp` (2222 octets)

```cpp
#include <win/Graphics/FrustumCulling.hpp>
```
- **Namespaces** : `win`

#### Classes & Structures

##### `class win::FrustumCulling`

**Methodes publiques / signatures (7) :**
```cpp
void update(const sf::RenderWindow& window);
void update(const sf::View& view);
bool isVisible(const sf::FloatRect& bounds) const;
bool isVisible(const sf::Vector2f& pos, const sf::Vector2f& size) const;
bool isVisible(const sf::Vector2f& pos, float radius) const;
template<typename T> std::vector<T*> filter(std::vector<T*>& entities, std::function<sf::FloatRect(T*)> getBounds) const;
const sf::FloatRect& getView() const;
```

### `win/Graphics/MapLoader.hpp` (14184 octets)

```cpp
#include <win/Graphics/MapLoader.hpp>
```
- **Namespaces** : `Physics`, `win`

#### Enums

- **`win::CollisionShape`** : `enum class CollisionShape`
  - Valeurs (4) : `None`, `Box`, `Circle`, `Polygon`

#### Classes & Structures

##### `struct win::CollisionData`

**Membres / champs publics (11) :**
```cpp
CollisionShape shape = CollisionShape::None;
sf::FloatRect bounds;
sf::Vector2f center;
float radius = 0.f;
std::vector<sf::Vector2f> points;
std::string tag;
bool isTrigger = false;
bool enabled = true;
float density = 1.f;
float friction = 0.3f;
float restitution = 0.f;
```

##### `struct win::MapObject`

**Membres / champs publics (9) :**
```cpp
std::string name;
std::string type;
sf::FloatRect bounds;
sf::Vector2f position;
sf::Vector2f size;
float rotation = 0.f;
bool visible = true;
std::unordered_map<std::string, std::string> properties;
CollisionData collision;
```

**Methodes publiques / signatures (5) :**
```cpp
bool hasProperty(const std::string& key) const;
std::string getProperty(const std::string& key, const std::string& defaultValue = "") const;
int getIntProperty(const std::string& key, int defaultValue = 0) const;
float getFloatProperty(const std::string& key, float defaultValue = 0.f) const;
bool getBoolProperty(const std::string& key, bool defaultValue = false) const;
```

##### `struct win::TiledRuntimeObjects`

**Membres / champs publics (4) :**
```cpp
static constexpr const char* LayerName = "WinEngine Runtime Objects";
static constexpr const char* EntityType = "winengine.entity";
static constexpr const char* EntityMarkerProperty = "winengineRuntimeEntity";
static constexpr const char* EntityTypeProperty = "entityType";
```

##### `struct win::MapLoaderConfig`

**Membres / champs publics (7) :**
```cpp
Physics::PhysicsBackend collisionBackend = Physics::PhysicsBackend::Auto;
bool autoGenerateCollisions = true;
bool autoGenerateWorldPhysics = false;
bool debugCollisions = false;
std::string collisionLayerName = "collision";
std::string solidTilesProperty = "solid";
int collisionTileValue = 1;
```

**Methodes publiques / signatures (1) :**
```cpp
sf::Color debugColor = sf::Color(0, 255, 0, 128);
```

##### `class win::MapLoader`

**Membres / champs publics (1) :**
```cpp
bool saveRuntimeObjects(const std::vector<MapObject>& objects, const std::string& outputPath =;
```

**Methodes publiques / signatures (67) :**
```cpp
MapLoader() = default;
~MapLoader();
bool load(const std::string& filePath);
bool loadFromManager(const std::string& name, win::ResourceManager& manager);
bool reload();
void setMap(const std::string& filePath);
void unload();
const std::string& getCurrentFile() const;
void setResourceManager(win::ResourceManager& manager);
void cacheTexture(const std::string& key, const sf::Texture& texture);
void setConfig(const MapLoaderConfig& config);
MapLoaderConfig& getConfig();
void setCollisionSystem(win::Physics::CollisionSystem* system);
void setWorldPhysics(win::Physics::WorldPhysics* physics);
bool setPhysicsBackend(Physics::PhysicsBackend backend, win::Physics::WorldPhysics* world = nullptr, win::Physics::CollisionSystem* collisionSystem = nullptr);
win::Physics::CollisionSystem* getCollisionSystem() const;
win::Physics::WorldPhysics* getWorldPhysics() const;
void setColliderTagPrefix(const std::string& prefix);
const std::string& getColliderTagPrefix() const;
void setPosition(float x, float y);
void setPosition(const sf::Vector2f& pos);
void setScale(float x, float y);
void setScale(const sf::Vector2f& scale);
void setRotation(float angle);
sf::Vector2f getPosition() const;
sf::Vector2f getScale() const;
float getRotation() const;
sf::Vector2f toWorld(const sf::Vector2f& local) const;
sf::Vector2f toLocal(const sf::Vector2f& world) const;
CollisionData toWorldCollision(const CollisionData& local) const;
MapObject toWorldObject(const MapObject& local) const;
void setShader(sf::Shader* shader);
void clearShader();
sf::Vector2f getMapSize() const;
sf::Vector2u getTileSize() const;
sf::Vector2u getTileCount() const;
int getLayerCount() const;
bool isLoaded() const;
sf::Vector2f worldToTile(const sf::Vector2f& worldPos) const;
sf::Vector2f tileToWorld(int tileX, int tileY) const;
int getTileIdAt(int x, int y, int layer = 0) const;
void setLayerVisible(int index, bool visible);
void setLayerVisible(const std::string& name, bool visible);
bool isLayerVisible(int index) const;
int getLayerIndex(const std::string& name) const;
const std::vector<std::string>& getLayerNames() const;
const std::vector<MapObject>& getObjects() const;
std::vector<MapObject> getObjectsByType(const std::string& type) const;
std::vector<MapObject> getObjectsByName(const std::string& name) const;
std::vector<MapObject> getObjectsByProperty(const std::string& key, const std::string& value) const;
void onObjectType(const std::string& type, std::function<void(const MapObject&)> handler);
void clearObjectTypeHandlers();
const std::vector<CollisionData>& getCollisions() const;
void generateCollisions();
void clearCollisions();
void addCustomCollision(const CollisionData& collision);
void applyCollisionsToSystem();
void removeCollisionsFromSystem();
void updateCollisionsPosition();
void setDebugCollisions(bool enabled);
void render(sf::RenderWindow& window);
void renderLayer(sf::RenderWindow& window, int index);
void renderLayer(sf::RenderWindow& window, const std::string& name);
void renderCollisions(sf::RenderWindow& window);
void renderDebug(sf::RenderWindow& window);
void onObjectLoaded(std::function<void(const MapObject&)> callback);
void onCollisionGenerated(std::function<void(const CollisionData&)> callback);
```

### `win/Graphics/SpriteBatch.hpp` (2693 octets)

```cpp
#include <win/Graphics/SpriteBatch.hpp>
```
- **Namespaces** : `win`

#### Classes & Structures

##### `class win::SpriteBatch`

**Methodes publiques / signatures (5) :**
```cpp
SpriteBatch();
void draw(const sf::Texture& texture, const sf::Vector2f& pos, const sf::FloatRect& texRect, const sf::Vector2f& size, const sf::Color& color = sf::Color::White);
void flush(sf::RenderWindow& window);
void clear();
size_t getCount() const;
```

## Animation — Animation : Spritesheets, Frames, Clips, Format `.anim.json` (AnimFormat)

### Guide & Test d'apprentissage complet — Animation

`AnimationSystem.hpp` gere les animations 2D par spritesheet (frames, vitesse, boucles, callbacks de fin).
Reportez-vous au dictionnaire complet ci-dessous pour chaque methode exacte extraite de `include/win/Animation/AnimationSystem.hpp`.

### `win/Animation/AnimFormat.hpp` (873 octets)

```cpp
#include <win/Animation/AnimFormat.hpp>
```
- **Namespaces** : `win`

#### Enums

- **`win::AnimBoxType`** : `enum class AnimBoxType`
  - Valeurs (3) : `Hurt`, `Hit`, `Collision`

#### Classes & Structures

##### `struct win::AnimBox`

**Membres / champs publics (5) :**
```cpp
AnimBoxType type = AnimBoxType::Hurt;
int x = 0;
int y = 0;
int w = 0;
int h = 0;
```

##### `struct win::AnimFrame`

**Membres / champs publics (9) :**
```cpp
int x = 0;
int y = 0;
int w = 0;
int h = 0;
float duration = 0.f;
float pivotX = 0.f;
float pivotY = 0.f;
std::vector<std::string> tags;
std::vector<AnimBox> boxes;
```

##### `struct win::AnimClip`

**Membres / champs publics (5) :**
```cpp
int version = 1;
std::string name;
std::string sheet;
bool loop = false;
std::vector<AnimFrame> frames;
```

### `win/Animation/Animation.hpp` (13 octets)

```cpp
#include <win/Animation/Animation.hpp>
```

_Ce header sert de point d'entree / declaration minimale ou redirection._

### `win/Animation/AnimationSystem.hpp` (39879 octets)

```cpp
#include <win/Animation/AnimationSystem.hpp>
```
- **Namespaces** : `win`

#### Enums

- **`win::AnimationType`** : `enum class AnimationType`
  - Valeurs (27) : `Spritesheet`, `Frames`, `PopIn`, `PopOut`, `Bounce`, `Elastic`, `ScaleIn`, `ScaleOut`, `ScalePulse`, `SlideInLeft`, `SlideInRight`, `SlideInTop`, `SlideInBottom`, `SlideOutLeft`, `SlideOutRight`, `SlideOutTop`, `SlideOutBottom`, `RotateIn`, `RotateOut`, `Spin`, `FadeIn`, `FadeOut`, `Shake`, `Wobble`, `#ifdef WINENGINE_ENABLE_SPINE Spine`, `#endif Procedural`, `Custom`
- **`win::AnimationDirection`** : `enum class AnimationDirection`
  - Valeurs (3) : `Forward`, `Backward`, `PingPong`
- **`win::AnimationTransitionType`** : `enum class AnimationTransitionType`
  - Valeurs (6) : `CrossFade`, `Cut`, `Blend`, `Additive`, `Override`, `Smooth`
- **`win::AnimationEventType`** : `enum class AnimationEventType`
  - Valeurs (8) : `Start`, `Complete`, `Loop`, `Frame`, `Sound`, `Effect`, `Callback`, `Custom`
- **`win::BlendMode`** : `enum class BlendMode`
  - Valeurs (5) : `Normal`, `Additive`, `Multiply`, `Screen`, `Overlay`
- **`win::IKMode`** : `enum class IKMode`
  - Valeurs (4) : `CCD`, `FABRIK`, `TwoBone`, `FullBody`
- **`win::AnimationQuality`** : `enum class AnimationQuality`
  - Valeurs (4) : `Low`, `Medium`, `High`, `Ultra`

#### Classes & Structures

##### `struct win::SquashStretchConfig`

**Membres / champs publics (8) :**
```cpp
bool enabled = false;
float squashFactor = 0.7f;
float stretchFactor = 1.3f;
float speed = 12.f;
float bounceBack = 0.8f;
bool autoDetectImpact = true;
float impactThreshold = 5.f;
bool preserveVolume = true;
```

**Methodes publiques / signatures (4) :**
```cpp
nlohmann::json toJson() const;
void fromJson(const nlohmann::json& j);
void toIni(CSimpleIniA& ini, const std::string& section) const;
void fromIni(CSimpleIniA& ini, const std::string& section);
```

##### `struct win::SquashStretchState`

**Membres / champs publics (10) :**
```cpp
float currentScaleX = 1.f;
float currentScaleY = 1.f;
float targetScaleX = 1.f;
float targetScaleY = 1.f;
float velocity = 0.f;
sf::Vector2f lastPosition;
float lastVelocity = 0.f;
sf::Vector2f baseScale = {1.f, 1.f};
sf::Vector2f lastWritten = {1.f, 1.f};
bool hasBase = false;
```

##### `struct win::IKBone2D`

**Membres / champs publics (9) :**
```cpp
std::string name;
sf::Vector2f position;
float length = 20.f;
float angle = 0.f;
float minAngle = -180.f;
float maxAngle = 180.f;
float weight = 1.f;
IKBone2D* parent = nullptr;
std::vector<IKBone2D*> children;
```

**Methodes publiques / signatures (5) :**
```cpp
sf::Vector2f getEndPosition() const;
void setAngle(float newAngle);
void rotate(float delta);
nlohmann::json toJson() const;
void fromJson(const nlohmann::json& j);
```

##### `struct win::IKChain2D`

**Membres / champs publics (14) :**
```cpp
std::string name;
std::vector<IKBone2D*> bones;
sf::Vector2f target;
sf::Vector2f poleVector = {0.f, -1.f};
int iterations = 10;
float tolerance = 0.01f;
bool enabled = true;
bool useFABRIK = true;
float stiffness = 0.5f;
IKMode mode = IKMode::FABRIK;
bool enableAngleConstraints = true;
bool relativeAngleConstraints = true;
bool enableStretch = false;
float maxStretch = 1.2f;
```

**Methodes publiques / signatures (10) :**
```cpp
void solveCCD();
void solveFABRIK();
void solveTwoBone();
void solveFullBody();
void solve();
void setBoneAngle(IKBone2D* bone, float degrees) const;
nlohmann::json toJson() const;
void fromJson(const nlohmann::json& j);
void toIni(CSimpleIniA& ini, const std::string& section) const;
void fromIni(CSimpleIniA& ini, const std::string& section);
```

##### `struct win::AnimationTransition`

**Membres / champs publics (9) :**
```cpp
std::string fromAnimation;
std::string toAnimation;
AnimationTransitionType type = AnimationTransitionType::CrossFade;
float duration = 0.2f;
float delay = 0.f;
std::string condition;
std::function<float(float)> easing = nullptr;
std::function<void()> onStart;
std::function<void()> onComplete;
```

**Methodes publiques / signatures (4) :**
```cpp
nlohmann::json toJson() const;
void fromJson(const nlohmann::json& j);
void toIni(CSimpleIniA& ini, const std::string& section) const;
void fromIni(CSimpleIniA& ini, const std::string& section);
```

##### `struct win::BlendCurve`

**Enums imbriques :**
- `CurveType` : `Linear`, `EaseIn`, `EaseOut`, `EaseInOut`, `Custom`

**Membres / champs publics (3) :**
```cpp
CurveType type = CurveType::Linear;
std::vector<sf::Vector2f> controlPoints;
std::function<float(float)> customFunc;
```

**Methodes publiques / signatures (3) :**
```cpp
float evaluate(float t) const;
nlohmann::json toJson() const;
void fromJson(const nlohmann::json& j);
```

##### `struct win::AnimationLayer`

**Membres / champs publics (12) :**
```cpp
std::string name;
int weight = 100;
float currentWeight = 100.f;
float targetWeight = 100.f;
float blendSpeed = 5.f;
bool additive = false;
bool enabled = true;
BlendMode blendMode = BlendMode::Normal;
std::vector<std::string> masks;
std::string currentAnimation;
float timeScale = 1.f;
float timeOffset = 0.f;
```

**Methodes publiques / signatures (2) :**
```cpp
nlohmann::json toJson() const;
void fromJson(const nlohmann::json& j);
```

##### `struct win::FrameEvent`

**Membres / champs publics (9) :**
```cpp
int frameIndex = 0;
std::string eventName;
std::string soundId;
float soundVolume = 1.f;
std::string effectId;
std::function<void()> callback;
bool once = true;
bool triggered = false;
float delay = 0.f;
```

**Methodes publiques / signatures (2) :**
```cpp
nlohmann::json toJson() const;
void fromJson(const nlohmann::json& j);
```

##### `struct win::AnimationMarker`

**Membres / champs publics (5) :**
```cpp
std::string name;
float time = 0.f;
int frame = 0;
std::string event;
nlohmann::json data;
```

**Methodes publiques / signatures (2) :**
```cpp
nlohmann::json toJson() const;
void fromJson(const nlohmann::json& j);
```

##### `struct win::SpriteSheetCutterConfig`

**Enums imbriques :**
- `CutMode` : `Grid`, `RowByRow`, `ColumnByColumn`, `Free`, `ConnectedComponents`

**Membres / champs publics (19) :**
```cpp
int frameWidth = 0;
int frameHeight = 0;
int rows = 0;
int cols = 0;
int margin = 0;
int padding = 0;
int offsetX = 0;
int offsetY = 0;
bool autoDetectByColor = false;
sf::Color cutColor = sf::Color::Magenta;
int tolerance = 10;
bool autoDetectByAlpha = true;
uint8_t alphaThreshold = 10;
bool removeEmptyFrames = true;
bool sortByPosition = true;
int minFrameSize = 4;
CutMode mode = CutMode::Grid;
bool generateMetadata = true;
std::string metadataFile = "";
```

**Methodes publiques / signatures (4) :**
```cpp
nlohmann::json toJson() const;
void fromJson(const nlohmann::json& j);
void toIni(CSimpleIniA& ini, const std::string& section) const;
void fromIni(CSimpleIniA& ini, const std::string& section);
```

##### `struct win::SpriteFrame`

**Membres / champs publics (9) :**
```cpp
sf::IntRect rect;
std::string name;
int index = 0;
int row = 0;
int col = 0;
bool trimmed = false;
sf::IntRect sourceSize;
sf::Vector2f pivot = {0.5f, 0.5f};
float duration = 0.f;
```

**Methodes publiques / signatures (2) :**
```cpp
nlohmann::json toJson() const;
void fromJson(const nlohmann::json& j);
```

##### `class win::SpriteSheetCutter`

**Methodes publiques / signatures (13) :**
```cpp
SpriteSheetCutter() = default;
bool loadFromFile(const std::string& filePath);
bool loadFromTexture(const sf::Texture& texture);
void setConfig(const SpriteSheetCutterConfig& config);
const SpriteSheetCutterConfig& getConfig() const;
const sf::Texture& getTexture() const;
void cut();
const std::vector<SpriteFrame>& getFrames() const;
std::vector<sf::IntRect> getFrameRects() const;
int getFrameCount() const;
void exportToJson(const std::string& filePath);
bool importFromJson(const std::string& filePath);
void generateAnimation(AnimationSystem& animSystem, const std::string& animName, float fps);
```

##### `struct win::Animation`

**Membres / champs publics (61) :**
```cpp
std::string name;
AnimationType type = AnimationType::Spritesheet;
std::shared_ptr<sf::Texture> texture;
int frameWidth = 0;
int frameHeight = 0;
int row = 0;
sf::IntRect textureRect;
SpriteSheetCutterConfig cutterConfig;
std::vector<SpriteFrame> cutFrames;
bool useAutoCut = false;
std::vector<std::shared_ptr<sf::Texture>> frames;
std::vector<std::string> frameTextureIds;
std::vector<float> customFrameTimes;
std::string texturePath;
std::vector<sf::IntRect> frameRects;
bool tintApplied = false;
unsigned instanceId = 0;
std::function<void()> onceCallback;
int frameCount = 0;
float frameTime = 0.f;
float elapsed = 0.f;
int currentFrame = 0;
bool repeat = true;
AnimationDirection direction = AnimationDirection::Forward;
int pingPongDir = 1;
float speed = 1.f;
float timeScale = 1.f;
bool playing = true;
bool paused = false;
bool finished = false;
std::function<void()> onStart;
std::function<void()> onComplete;
std::function<void(int)> onFrameChange;
std::function<void(int)> onLoop;
std::function<void(const AnimationMarker&)> onMarker;
std::vector<FrameEvent> frameEvents;
std::unordered_map<std::string, std::function<void()>> customEvents;
std::vector<AnimationMarker> markers;
std::vector<AnimationTransition> transitions;
float blendWeight = 1.f;
float blendTarget = 1.f;
BlendCurve blendCurve;
SquashStretchConfig squashStretch;
std::string soundId;
float soundVolume = 1.f;
int soundFrame = 0;
bool loopSound = false;
sf::Color tintColor = sf::Color::White;
sf::Vector2f shakeIntensity = {0.f, 0.f};
int shakeFrames = 0;
int currentShakeFrame = 0;
sf::Vector2f lastShakeOffset = {0.f, 0.f};
bool enableGlow = false;
float glowIntensity = 0.5f;
std::vector<std::pair<int, std::string>> particleEvents;
bool procedural = false;
std::function<void(float, float, sf::Sprite&)> proceduralFunc;
int loopCount = 0;
float totalTime = 0.f;
float duration = 0.f;
std::vector<std::pair<float, std::function<void()>>> delayedActions;
```

**Methodes publiques / signatures (9) :**
```cpp
void reset();
float getCurrentFrameTime() const;
float getProgress() const;
int getFrameAtTime(float time) const;
float getTotalDuration() const;
nlohmann::json toJson() const;
void fromJson(const nlohmann::json& j);
void toIni(CSimpleIniA& ini, const std::string& section) const;
void fromIni(CSimpleIniA& ini, const std::string& section);
```

##### `struct win::AnimationStateMachine`

**Membres / champs publics (9) :**
```cpp
std::string name;
std::string initialState;
std::unordered_map<std::string, std::vector<AnimationTransition>> transitions;
std::unordered_map<std::string, std::string> stateAnimations;
std::string currentState;
std::string previousState;
std::string target = "default";
std::unordered_map<std::string, float> params;
std::unordered_set<std::string> triggers;
```

**Methodes publiques / signatures (10) :**
```cpp
void setParam(const std::string& name, float value);
float getParam(const std::string& name) const;
void setTrigger(const std::string& name);
bool evaluateCondition(const std::string& condition, AnimationSystem& animSystem, bool consume);
void addState(const std::string& state, const std::string& animation);
void addTransition(const std::string& from, const std::string& to, const std::string& condition, float duration = 0.2f);
void update(float dt, AnimationSystem& animSystem);
void setState(const std::string& state);
nlohmann::json toJson() const;
void fromJson(const nlohmann::json& j);
```

##### `struct win::QueuedAnimation`

**Membres / champs publics (5) :**
```cpp
std::string name;
bool loop = false;
float blendTime = 0.f;
std::function<void()> onComplete;
int priority = 0;
```

##### `class win::SpineTextureLoader` `: public spine::TextureLoader`

**Methodes publiques / signatures (4) :**
```cpp
SpineTextureLoader() = default;
void setCustomLoader(std::function<sf::Texture*(const std::string&)> loader);
void load(spine::AtlasPage& page, const spine::String& path) override;
void unload(void* texture) override;
```

##### `struct win::SpineSkinSlot`

**Membres / champs publics (5) :**
```cpp
std::string slotName;
std::string attachmentName;
sf::Vector2f offset;
float rotation = 0.f;
sf::Vector2f scale = {1.f, 1.f};
```

##### `class win::SpineSkeleton`

**Membres / champs publics (1) :**
```cpp
void setCustomAttachment(const std::string& slotName, const std::string& attachmentName, const sf::Vector2f& offset =;
```

**Methodes publiques / signatures (42) :**
```cpp
SpineSkeleton();
~SpineSkeleton();
bool load(const std::string& atlasPath, const std::string& skeletonPath);
bool loadFromMemory(const std::string& atlasData, const std::string& skeletonData);
void unload();
bool isLoaded() const;
void setPosition(float x, float y);
void setPosition(const sf::Vector2f& pos);
void setScale(float x, float y);
void setRotation(float angle);
void setFlip(bool flipX, bool flipY);
void setDebug(bool debug);
sf::Vector2f getPosition() const;
sf::Vector2f getScale() const;
float getRotation() const;
void setAnimation(int track, const std::string& name, bool loop, float delay = 0.f);
void addAnimation(int track, const std::string& name, bool loop, float delay);
void setEmptyAnimation(int track, float mixDuration);
void setSkin(const std::string& skinName);
void setAttachment(const std::string& slotName, const std::string& attachmentName);
void setMix(const std::string& from, const std::string& to, float duration);
void setTimeScale(float scale);
float getTimeScale() const;
void setTrackTime(int track, float time);
float getTrackTime(int track) const;
std::string getCurrentAnimation(int track = 0) const;
bool isAnimationComplete(int track = 0) const;
float getAnimationProgress(int track = 0) const;
spine::Bone* findBone(const std::string& name);
spine::Slot* findSlot(const std::string& name);
sf::Vector2f getBoneWorldPosition(const std::string& boneName);
float getBoneWorldRotation(const std::string& boneName);
spine::Skeleton* getSkeleton();
spine::AnimationState* getAnimationState();
void update(float dt);
void render(sf::RenderWindow& window);
void setOnStart(std::function<void(const std::string&)> cb);
void setOnComplete(std::function<void(const std::string&)> cb);
void setOnEvent(std::function<void(const std::string&, const std::string&)> cb);
void setOnTrackEnd(std::function<void(const std::string&, const std::string&)> cb);
nlohmann::json toJson() const;
void fromJson(const nlohmann::json& j);
```

##### `class win::AnimationSystem`

**Membres / champs publics (2) :**
```cpp
bool cutSpriteSheet(const std::string& cutterName, const SpriteSheetCutterConfig& config =;
void enableSquashStretch(const std::string& animName, const SquashStretchConfig& config =;
```

**Methodes publiques / signatures (170) :**
```cpp
AnimationSystem();
~AnimationSystem();
SpriteSheetCutter& createCutter(const std::string& name, const std::string& imagePath);
SpriteSheetCutter* getCutter(const std::string& name);
bool loadSpriteSheetFrames(const std::string& cutterName, const std::string& jsonPath);
void addAnimationFromCutter(const std::string& animName, const std::string& cutterName, int startFrame = -1, int endFrame = -1, float fps = 12.f);
void addAnimationFromCutterWithConfig(const std::string& animName, const std::string& cutterName, const SpriteSheetCutterConfig& config, float fps = 12.f);
void addSpritesheet(const std::string& name, int frameWidth, int frameHeight, int frameCount, float fps, int row = 0, bool repeat = true, AnimationDirection direction = AnimationDirection::Forward);
void addSpritesheet(const std::string& name, const std::string& texturePath, int frameWidth, int frameHeight, int frameCount, float fps, int row = 0, bool repeat = true, AnimationDirection direction = AnimationDirection::Forward);
void addSpritesheetAuto(const std::string& name, const std::string& texturePath, const SpriteSheetCutterConfig& config, float fps = 12.f);
void addFrames(const std::string& name, std::vector<sf::Texture*> frames, float fps, bool repeat = true, AnimationDirection direction = AnimationDirection::Forward);
void addFrames(const std::string& name, std::vector<std::shared_ptr<sf::Texture>> frames, float fps, bool repeat = true, AnimationDirection direction = AnimationDirection::Forward);
void addFramesWithIds(const std::string& name, const std::vector<std::string>& textureIds, float fps, bool repeat = true, AnimationDirection direction = AnimationDirection::Forward);
void addFramesWithTimes(const std::string& name, std::vector<sf::Texture*> frames, std::vector<float> frameTimes, bool repeat = true, AnimationDirection direction = AnimationDirection::Forward);
void addProceduralAnimation(const std::string& name, int frameCount, float duration, std::function<void(float, float, sf::Sprite&)> func, bool repeat = true);
void addAnimation(const Animation& anim);
void removeAnimation(const std::string& name);
bool hasAnimation(const std::string& name) const;
Animation& getAnimation(const std::string& name);
void disableSquashStretch(const std::string& animName);
void applySquashStretch(sf::Sprite& sprite, float velocity = 0.f, const std::string& target = "default");
void applyImpact(sf::Sprite& sprite, float force = 1.f, const std::string& target = "default");
void updateSquashStretch(float dt);
IKChain2D& createIKChain(const std::string& name, const sf::Vector2f& start, float boneLength, int boneCount);
void addIKBone(const std::string& chainName, float length, float minAngle = -180.f, float maxAngle = 180.f);
void setIKTarget(const std::string& chainName, const sf::Vector2f& target);
void setIKPoleVector(const std::string& chainName, const sf::Vector2f& pole);
void setIKEnabled(const std::string& chainName, bool enabled);
void setIKMode(const std::string& chainName, IKMode mode);
void updateIK(const std::string& chainName);
void updateAllIK(float dt);
IKChain2D* getIKChain(const std::string& name);
void addLayer(const std::string& name, int weight = 100, bool additive = false);
void removeLayer(const std::string& name);
void setLayerWeight(const std::string& name, int weight);
void setLayerBlendSpeed(const std::string& name, float speed);
void setLayerEnabled(const std::string& name, bool enabled);
void setLayerBlendMode(const std::string& name, BlendMode mode);
void playOnLayer(const std::string& layerName, const std::string& animName, bool loop = true);
void setLayerMask(const std::string& layerName, const std::vector<std::string>& boneNames);
AnimationLayer* getLayer(const std::string& name);
void addTransition(const std::string& fromAnim, const std::string& toAnim, AnimationTransitionType type = AnimationTransitionType::CrossFade, float duration = 0.2f);
void addTransitionWithEasing(const std::string& fromAnim, const std::string& toAnim, float duration, std::function<float(float)> easing);
void addTransition(const AnimationTransition& transition);
void removeTransition(const std::string& fromAnim, const std::string& toAnim);
void playWithTransition(const std::string& name, float blendTime = 0.2f, const std::string& target = "default");
void setTransitionCallback(const std::string& fromAnim, const std::string& toAnim, std::function<void()> onStart, std::function<void()> onComplete);
void queueAnimation(const std::string& name, bool loop = false, float blendTime = 0.f, std::function<void()> onComplete = nullptr, int priority = 0, const std::string& target = "default");
void queueAnimations(const std::vector<QueuedAnimation>& animations, const std::string& target = "default");
void clearQueue(const std::string& target = "default");
void skipToNextInQueue(const std::string& target = "default");
bool isQueueEmpty(const std::string& target = "default") const;
void addStateMachine(const std::string& name, const AnimationStateMachine& sm);
void setActiveStateMachine(const std::string& name);
void setStateMachineState(const std::string& state);
std::string getStateMachineState() const;
void updateStateMachine(float dt);
void addFrameEvent(const std::string& animName, int frameIndex, std::function<void()> callback, bool once = true, float delay = 0.f);
void addSoundEvent(const std::string& animName, int frameIndex, const std::string& soundId, float volume = 1.f, float delay = 0.f);
void addEffectEvent(const std::string& animName, int frameIndex, const std::string& effectId, float delay = 0.f);
void addParticleEvent(const std::string& animName, int frameIndex, const std::string& particleId);
void addCustomEvent(const std::string& animName, int frameIndex, const std::string& eventName, float delay = 0.f);
void addMarker(const std::string& animName, const std::string& markerName, float time);
void clearFrameEvents(const std::string& animName);
void setOnStart(const std::string& name, std::function<void()> callback);
void setOnComplete(const std::string& name, std::function<void()> callback);
void setOnLoop(const std::string& name, std::function<void(int)> callback);
void setOnFrameChange(const std::string& name, std::function<void(int)> callback);
void setOnMarker(const std::string& name, std::function<void(const AnimationMarker&)> callback);
void play(const std::string& name, const std::string& target = "default");
void playLoop(const std::string& name, const std::string& target = "default");
void playOnce(const std::string& name, std::function<void()> onComplete = nullptr, const std::string& target = "default");
void stop(const std::string& target = "default");
void pause(const std::string& target = "default");
void resume(const std::string& target = "default");
void restart(const std::string& target = "default");
void setFrame(int frame, const std::string& target = "default");
int getCurrentFrame(const std::string& target = "default") const;
void setSpeed(const std::string& name, float speed);
float getSpeed(const std::string& name) const;
void setDirection(const std::string& name, AnimationDirection direction);
AnimationDirection getDirection(const std::string& name) const;
void setGlobalSpeed(float speed);
float getGlobalSpeed() const;
void setTimeScale(float scale);
float getTimeScale() const;
void setTint(const std::string& name, const sf::Color& color);
void setShake(const std::string& name, const sf::Vector2f& intensity, int frames);
void setGlow(const std::string& name, bool enable, float intensity = 0.5f);
#ifdef WINENGINE_ENABLE_SPINE bool loadSpine(const std::string& name, const std::string& atlasPath, const std::string& skeletonPath);
bool loadSpineFromMemory(const std::string& name, const std::string& atlasData, const std::string& skeletonData);
void unloadSpine(const std::string& name);
bool hasSpine(const std::string& name) const;
SpineSkeleton& getSpine(const std::string& name);
void setActiveSpine(const std::string& name);
SpineSkeleton* getActiveSpine();
void playSpineAnimation(const std::string& animName, bool loop = true, int track = 0);
void addSpineAnimation(const std::string& animName, bool loop = true, float delay = 0.f, int track = 0);
void setSpineSkin(const std::string& skinName);
void setSpineAttachment(const std::string& slotName, const std::string& attachmentName);
void setSpineMix(const std::string& from, const std::string& to, float duration);
void setSpineTimeScale(float scale);
void setSpinePosition(const sf::Vector2f& pos);
void setSpineScale(const sf::Vector2f& scale);
void setSpineRotation(float angle);
void setSpineFlip(bool flipX, bool flipY);
#endif void setQuality(AnimationQuality quality);
AnimationQuality getQuality() const;
void setResolutionScale(float scale);
float getResolutionScale() const;
void setSquashStretchEnabled(bool enabled);
bool isSquashStretchEnabled() const;
void setEffectsEnabled(bool enabled);
bool isEffectsEnabled() const;
void setIKIterationsMultiplier(float mult);
float getIKIterationsMultiplier() const;
void update(float dt);
void update(float dt, sf::Sprite& sprite, const std::string& target = "default");
void applyToSprite(sf::Sprite& sprite, const std::string& target = "default");
void updateLayered(float dt, sf::Sprite& sprite);
void render(sf::RenderWindow& window);
#ifdef WINENGINE_ENABLE_SPINE void renderSpine(sf::RenderWindow& window);
#endif const std::string& getCurrent(const std::string& target = "default") const;
bool isPlaying(const std::string& target = "default") const;
bool isPaused(const std::string& target = "default") const;
bool isFinished(const std::string& target = "default") const;
float getProgress(const std::string& target = "default") const;
float getRemainingTime(const std::string& target = "default") const;
int getLoopCount(const std::string& target = "default") const;
float getGlobalTime() const;
nlohmann::json toJson() const;
bool fromJson(const nlohmann::json& j);
bool loadFromJsonFile(const std::string& filePath);
bool saveToJsonFile(const std::string& filePath);
std::string exportToJsonString() const;
bool importFromJsonString(const std::string& jsonString);
void toIni(CSimpleIniA& ini, const std::string& section = "Animations") const;
bool fromIni(CSimpleIniA& ini, const std::string& section = "Animations");
bool loadFromIniFile(const std::string& filePath);
bool saveToIniFile(const std::string& filePath);
bool saveToBinary(const std::string& filePath);
bool loadFromBinary(const std::string& filePath);
bool exportToPack(const std::string& filePath);
bool importFromPack(const std::string& filePath);
void bindToLua(sol::state& lua);
void clear();
void reset();
void printStats() const;
std::vector<std::string> getAnimationNames() const;
void preloadTextures(const std::vector<std::string>& texturePaths);
void setOnAnimationStart(std::function<void(const std::string&)> cb);
void setOnAnimationComplete(std::function<void(const std::string&)> cb);
void setOnFrameChange(std::function<void(const std::string&, int)> cb);
#ifdef WINENGINE_ENABLE_SPINE void setOnSpineEvent(std::function<void(const std::string&, const std::string&)> cb);
#endif void setOnMarker(std::function<void(const std::string&, const AnimationMarker&)> cb);
void setOnSoundEvent(std::function<void(const std::string& soundId, float volume)> cb);
void setOnEffectEvent(std::function<void(const std::string& effectId)> cb);
void setOnParticleEvent(std::function<void(const std::string& particleId)> cb);
void setOnCustomEvent(std::function<void(const std::string& animName, const std::string& eventName)> cb);
void setTextureProvider(std::function<sf::Texture*(const std::string&)> provider);
void renderBlended(sf::RenderTarget& target, sf::Sprite& sprite, const std::string& animTarget = "default");
void renderLayers(sf::RenderTarget& target, sf::Sprite& sprite);
bool isTransitioning(const std::string& target = "default") const;
float getTransitionProgress(const std::string& target = "default") const;
float getBlendWeight(const std::string& target = "default") const;
void setStateMachineParam(const std::string& name, float value);
void setStateMachineBool(const std::string& name, bool value);
void setStateMachineTrigger(const std::string& name);
float getStateMachineParam(const std::string& name) const;
bool has(const std::string& name) const;
```

## Audio — Audio : Sons, Musique, miniaudio, Voix & TTS (VoiceSystem / sherpa-onnx)

### Guide & Test d'apprentissage complet — Audio

`AudioManager` encapsule **miniaudio** (`miniaudio.h` + `stb_vorbis.c` pour OGG/WAV/MP3/FLAC) : effets sonores, musique de fond, bus de volume, fade in/out.
Consulte la liste complete de toutes les signatures extraites de `AudioManager.hpp` ci-dessous.

### `win/Audio/AudioManager.hpp` (18007 octets)

```cpp
#include <win/Audio/AudioManager.hpp>
```
- **Namespaces** : `win`

#### Enums

- **`win::SoundCategory`** : `enum class SoundCategory`
  - Valeurs (7) : `Master = 0`, `Music`, `SFX`, `Voice`, `UI`, `Ambient`, `Count`
- **`win::AudioEffectType`** : `enum class AudioEffectType`
  - Valeurs (17) : `None`, `Lowpass`, `Highpass`, `Bandpass`, `Reverb`, `Delay`, `Echo`, `Flanger`, `Chorus`, `Underwater`, `Phone`, `Distortion`, `Tremolo`, `Bitcrusher`, `Robot`, `AutoWah`, `BassBoost`

#### Classes & Structures

##### `struct win::AudioConfig`

**Membres / champs publics (17) :**
```cpp
int sampleRate = 48000;
int channels = 2;
float masterVolume = 1.0f;
float musicVolume = 0.7f;
float sfxVolume = 1.0f;
float voiceVolume = 1.0f;
float uiVolume = 1.0f;
float ambientVolume = 0.5f;
int maxConcurrentSFX = 32;
bool enableSpatialization = true;
bool enableDoppler = true;
float dopplerFactor = 1.0f;
float speedOfSound = 343.3f;
bool autoInitialize = true;
std::string soundDirectory;
std::string musicDirectory;
std::vector<std::string> autoLoadExtensions = {".wav", ".ogg", ".flac", ".mp3"};
```

##### `struct win::Sound3DParams`

**Membres / champs publics (8) :**
```cpp
float posX = 0, posY = 0, posZ = 0;
float velX = 0, velY = 0, velZ = 0;
float minDistance = 1.0f;
float maxDistance = 50.0f;
float rolloff = 1.0f;
float coneInnerAngle = 360.0f;
float coneOuterAngle = 360.0f;
float coneOuterGain = 0.0f;
```

##### `struct win::RecordingData`

**Membres / champs publics (9) :**
```cpp
std::vector<float> samples;
std::string fileName;
int sampleRate = 48000;
int channels = 2;
bool isRecording = false;
bool isPlaying = false;
float duration = 0.f;
std::function<void(const std::string&)> onRecordComplete;
std::function<void(float)> onRecordProgress;
```

##### `struct win::SoundInfo`

**Membres / champs publics (14) :**
```cpp
std::string name;
SoundCategory category;
bool loaded = false;
bool playing = false;
bool paused = false;
bool looping = false;
float volume = 1.0f;
float pitch = 1.0f;
float pan = 0.0f;
float duration = 0.f;
float position = 0.f;
bool hasLoopPoints = false;
float loopStart = 0.f;
float loopEnd = 0.f;
```

##### `struct win::AudioEffectParams`

**Membres / champs publics (5) :**
```cpp
AudioEffectType type = AudioEffectType::None;
float mix = 0.5f;
float param1 = 0.f;
float param2 = 0.f;
float param3 = 0.f;
```

##### `class win::AudioManager`

**Membres / champs publics (1) :**
```cpp
static constexpr size_t VIS_BUFFER_FRAMES = 2048;
```

**Methodes publiques / signatures (121) :**
```cpp
AudioManager();
explicit AudioManager(const AudioConfig& config);
~AudioManager();
bool initialize(const AudioConfig& config = AudioConfig());
void shutdown();
void update();
bool isInitialized() const;
void setSoundDirectory(const std::string& dir);
void setMusicDirectory(const std::string& dir);
const std::string& getSoundDirectory() const;
const std::string& getMusicDirectory() const;
bool loadSound(const std::string& name, const std::string& filePath);
bool loadMusic(const std::string& name, const std::string& filePath);
void loadSoundAuto(const std::string& name);
void loadMusicAuto(const std::string& name);
void loadSoundFromMemory(const std::string& name, const float* data, size_t frameCount, int sampleRate, int channels);
void scanDirectory(const std::string& directory, SoundCategory category = SoundCategory::SFX);
void scanSoundDirectory();
void scanMusicDirectory();
void scanAllDirectories();
void unload(const std::string& name);
void unloadAll();
void unloadByCategory(SoundCategory category);
bool isLoaded(const std::string& name) const;
void play(const std::string& name, float volume = 1.0f, bool loop = false);
void playSFX(const std::string& name, float volume = 1.0f);
void playMusic(const std::string& name, float volume = 0.7f, bool loop = true);
void playOneShot(const std::string& filePath, float volume = 1.0f);
void playRandom(const std::vector<std::string>& names, float volume = 1.0f);
void stop(const std::string& name);
void stopAll();
void stopCategory(SoundCategory category);
void pause(const std::string& name);
void resume(const std::string& name);
void pauseAll();
void resumeAll();
void stopMusic();
void pauseMusic();
void resumeMusic();
void setVolume(const std::string& name, float volume);
void setMasterVolume(float volume);
void setMusicVolume(float volume);
void setSFXVolume(float volume);
void setCategoryVolume(SoundCategory category, float volume);
void fadeVolume(const std::string& name, float targetVolume, float duration);
void fadeOutAndStop(const std::string& name, float duration);
void fadeMasterVolume(float targetVolume, float duration);
void fadeCategoryVolume(SoundCategory category, float targetVolume, float duration);
void crossfadeMusic(const std::string& name, float fadeDuration = 1.0f, float targetVolume = -1.f);
void fadeInMusic(const std::string& name, float duration = 1.0f, bool loop = true);
void fadeOutMusic(float duration = 1.0f);
float getMasterVolume() const;
float getMusicVolume() const;
float getSFXVolume() const;
float getCategoryVolume(SoundCategory category) const;
void setPitch(const std::string& name, float pitch);
void setPan(const std::string& name, float pan);
void setLooping(const std::string& name, bool loop);
void setLoopPoints(const std::string& name, float startSeconds, float endSeconds);
void setPitchBend(const std::string& name, float targetPitch, float duration);
void setBPM(float bpm);
float getBPM() const;
float getBeatTime() const;
float getBarTime() const;
int getCurrentBeat() const;
int getCurrentBar() const;
void resetTempoClock();
void setTempoCallback(std::function<void(int beat, int bar)> callback);
void playAtBeat(const std::string& name, int beatNumber, float volume = 1.0f, bool loop = false);
void playAtBar(const std::string& name, int barNumber, float beatOffset = 0.f, float volume = 1.0f, bool loop = false);
void addEffect(const std::string& name, AudioEffectType type, float mix = 0.5f, float param1 = 0.f, float param2 = 0.f, float param3 = 0.f);
void removeEffect(const std::string& name);
void clearEffects(const std::string& name);
void setEffectPreset(const std::string& name, AudioEffectType preset, float mix = 0.5f);
std::vector<float> getWaveform(int sampleCount = 128) const;
std::vector<float> getSpectrumBands(int bandCount = 32) const;
float getPeakLevel() const;
float getRMSLevel() const;
void renderVisualizer(sf::RenderTarget& target, const sf::FloatRect& bounds, int bandCount = 32, const sf::Color& barColor = sf::Color(0, 220, 255), bool drawWaveform = true) const;
bool isPlaying(const std::string& name) const;
bool isPaused(const std::string& name) const;
float getSoundVolume(const std::string& name) const;
float getSoundDuration(const std::string& name) const;
float getSoundPosition(const std::string& name) const;
void setSoundPosition(const std::string& name, float seconds);
std::optional<SoundInfo> getSoundInfo(const std::string& name) const;
std::vector<SoundInfo> getAllSoundInfos() const;
std::vector<std::string> getLoadedNames() const;
std::vector<std::string> getLoadedNamesByCategory(SoundCategory cat) const;
std::string getCurrentMusic() const;
int getActiveSoundCount() const;
void setListenerPosition(float x, float y, float z);
void setListenerDirection(float x, float y, float z);
void setListenerVelocity(float x, float y, float z);
void setListenerOrientation(float forwardX, float forwardY, float forwardZ, float upX, float upY, float upZ);
void setSound3DParams(const std::string& name, const Sound3DParams& params);
void setSoundPosition3D(const std::string& name, float x, float y, float z);
void setSoundVelocity3D(const std::string& name, float x, float y, float z);
bool startRecording(const std::string& fileName = "recording.wav", std::function<void(const std::string&)> onComplete = nullptr, std::function<void(float)> onProgress = nullptr);
void stopRecording();
bool isRecording() const;
bool saveRecording(const std::string& filePath);
void playRecording();
void stopRecordingPlayback();
bool isRecordingPlaying() const;
std::vector<float> getRecordedSamples() const;
float getRecordingDuration() const;
void printStatus() const;
void playBeep(float frequency = 440.0f, float duration = 0.5f, float volume = 0.5f);
void playClick();
void playNotification();
void setOnComplete(const std::string& name, std::function<void()> callback);
void setOnAllSoundsStopped(std::function<void()> callback);
void setOnMusicChanged(std::function<void(const std::string&)> callback);
void Play(const std::string& name);
void PlayMusic(const std::string& name);
void Stop(const std::string& name);
void StopAll();
void SetVolume(float volume);
void Pause();
void Resume();
```

### `win/Audio/VoiceSystem.hpp` (10762 octets)

```cpp
#include <win/Audio/VoiceSystem.hpp>
```
- **Namespaces** : `win`

#### Enums

- **`win::VoiceMode`** : `enum class VoiceMode`
  - Valeurs (3) : `Bleep`, `Synthetic`, `Natural`

#### Classes & Structures

##### `struct win::VoiceEffects`

**Membres / champs publics (13) :**
```cpp
float pitch = 1.0f;
float speed = 1.0f;
bool enableRobot = false;
float robotFreqHz = 55.0f;
bool enableVibrato = false;
float vibratoFreqHz = 6.0f;
float vibratoDepth = 0.015f;
bool enableEcho = false;
float echoDelaySec = 0.14f;
float echoDecay = 0.35f;
bool enableBitcrush = false;
int bitcrushSteps = 12;
float gain = 1.0f;
```

##### `struct win::VoiceProfile`

**Membres / champs publics (13) :**
```cpp
std::string name = "Default";
VoiceMode mode = VoiceMode::Bleep;
std::string language = "fr";
std::string espeakVoice = "fr";
int espeakPitch = 50;
int espeakRange = 65;
int espeakRate = 175;
int piperSpeakerId = 0;
float piperLengthScale = 1.0f;
float bleepBaseFreqHz = 240.0f;
float bleepCharDuration = 0.055f;
float volume = 85.0f;
VoiceEffects effects;
```

**Methodes publiques / signatures (4) :**
```cpp
static VoiceProfile makeNaturalFR(float volume = 90.0f);
static VoiceProfile makeVocaloid(float pitch = 1.28f, float volume = 85.0f);
static VoiceProfile makeRobot(float volume = 85.0f);
static VoiceProfile makeCuteBleep(float baseFreqHz = 320.0f, float volume = 75.0f);
```

##### `struct win::PiperConfig`

**Membres / champs publics (9) :**
```cpp
std::string modelPath;
std::string tokensPath;
std::string dataDir;
std::string voicesPath;
std::string lexiconPath;
std::string lang;
std::string supertonicDir;
int supertonicNumSteps = 8;
int numThreads = 2;
```

##### `struct win::SustainNote`

**Membres / champs publics (6) :**
```cpp
char vowel = 'A';
float freqHz = 261.63f;
float durationSec = 0.4f;
float vibratoDepth = 0.012f;
float vibratoFreqHz = 5.5f;
float glideSec = 0.06f;
```

##### `struct win::VoiceUtterance`

**Membres / champs publics (3) :**
```cpp
std::vector<std::int16_t> samples;
unsigned int sampleRate = 22050;
VoiceProfile profile;
```

**Methodes publiques / signatures (2) :**
```cpp
bool valid() const;
float durationSec() const;
```

##### `class win::VoiceSystem`

**Membres / champs publics (1) :**
```cpp
bool initialize(const PiperConfig& piperCfg =;
```

**Methodes publiques / signatures (22) :**
```cpp
VoiceSystem();
~VoiceSystem();
VoiceSystem(const VoiceSystem&) = delete;
VoiceSystem& operator=(const VoiceSystem&) = delete;
void shutdown();
static bool isEspeakCompiled();
static bool isPiperCompiled();
void speak(const std::string& text, const VoiceProfile& profile, bool interrupt = false);
void speakSustain(char vowel, float freqHz, float durationSec, const VoiceProfile& profile, bool interrupt = true);
void speakMelody(const std::vector<SustainNote>& notes, const VoiceProfile& profile, bool interrupt = true);
void stop();
void update(float dt);
bool isInitialized() const;
bool hasAudioDevice() const;
bool isSpeaking() const;
bool isSynthesizing() const;
std::size_t getPendingCount() const;
float getMouthOpenLevel() const;
void setAudioManager(AudioManager* audioManager);
void setMaxQueueSize(std::size_t maxSize);
bool saveLastToWav(const std::string& filePath) const;
void setOnFinished(std::function<void()> callback);
```

## Resources — Ressources : Textures, Polices, Audio, Images (ResourceManager)

### Guide & Test d'apprentissage complet — Resources

`RessourceManager` centralise le cache des textures, polices, sons et maps pour eviter les chargements en double. `ImageManager` ajoute des outils de manipulation d'images (`sf::Image`).

### `win/Resources/ImageManager.hpp` (8336 octets)

```cpp
#include <win/Resources/ImageManager.hpp>
```
- **Namespaces** : `win`

#### Classes & Structures

##### `struct win::ImageCapturedEvent` `: public Event`

**Membres / champs publics (5) :**
```cpp
std::string name;
unsigned int width = 0;
unsigned int height = 0;
bool isScreenshot = false;
std::string getName() const override;
```

##### `struct win::ImageLoadedEvent` `: public Event`

**Membres / champs publics (4) :**
```cpp
std::string name;
std::string path;
bool success = false;
std::string getName() const override;
```

##### `struct win::ThumbnailReadyEvent` `: public Event`

**Membres / champs publics (4) :**
```cpp
std::string ownerSystem;
std::string base64Data;
int slot = -1;
std::string getName() const override;
```

##### `class win::ImageManager`

**Methodes publiques / signatures (16) :**
```cpp
static ImageManager& instance();
void setEventBus(EventBus& bus);
void setResourceManager(ResourceManager& res);
void setSaveManager(SaveManager& save);
bool captureScreenshot(sf::RenderWindow& window, const std::string& registerAs = "lastScreenshot");
bool captureFromRenderTexture(const sf::RenderTexture& source, const std::string& registerAs);
bool makeThumbnail(const std::string& sourceName, const std::string& thumbName, unsigned int maxWidth = 320, unsigned int maxHeight = 180);
std::string textureToBase64(const std::string& textureName, const std::string& format = "png") const;
std::string imageToBase64(const sf::Image& img, const std::string& format = "png") const;
bool base64ToTexture(const std::string& base64Data, sf::Texture& outTexture) const;
bool saveTextureToFile(const std::string& textureName, const std::string& path) const;
bool loadTextureFromFile(const std::string& path, const std::string& registerAs);
sf::Texture& getTexture(const std::string& name);
bool hasTexture(const std::string& name) const;
void removeTexture(const std::string& name);
bool captureAndSetSaveThumbnail(sf::RenderWindow& window, int slot = -1);
```

### `win/Resources/ResourceManager.hpp` (17659 octets)

```cpp
#include <win/Resources/ResourceManager.hpp>
```
- **Namespaces** : `fs`, `win`

#### Enums

- **`win::ResourceType`** : `enum class ResourceType`
  - Valeurs (23) : `Texture`, `Font`, `SoundBuffer`, `Music`, `AudioEngineSound`, `AudioEngineMusic`, `Image`, `Shader`, `ShaderVert`, `ShaderFrag`, `INI`, `Map`, `JSON`, `Tileset`, `Animation`, `ParticleConfig`, `Dialogue`, `Quest`, `Achievement`, `Character`, `TGUIFont`, `TGUITexture`, `Custom`

#### Classes & Structures

##### `struct win::ResourceInfo`

**Membres / champs publics (12) :**
```cpp
std::string name;
ResourceType type = ResourceType::Custom;
std::string filePath;
std::chrono::system_clock::time_point loadTime;
std::chrono::system_clock::time_point lastUsed;
size_t sizeBytes = 0;
int refCount = 0;
bool persistent = false;
bool compressed = false;
std::string checksum;
std::vector<std::string> tags;
std::any userData;
```

##### `struct win::LoadOptions`

**Membres / champs publics (9) :**
```cpp
bool async = false;
bool persistent = false;
bool compressInMemory = false;
int priority = 0;
std::string group = "default";
std::vector<std::string> tags;
std::function<void(float)> onProgress;
std::function<void()> onComplete;
std::function<void(const std::string&)> onError;
```

##### `struct win::PendingResource`

**Membres / champs publics (6) :**
```cpp
std::string name;
std::string path;
ResourceType type;
LoadOptions options;
bool loaded = false;
std::chrono::steady_clock::time_point addedAt;
```

##### `class win::ResourceManager`

**Membres / champs publics (34) :**
```cpp
struct BatchItem { ... };
bool loadTexture(const std::string& name, const std::string& filePath, const LoadOptions& options =;
bool loadFont(const std::string& name, const std::string& filePath, const LoadOptions& options =;
bool loadSoundBuffer(const std::string& name, const std::string& filePath, const LoadOptions& options =;
bool loadMusic(const std::string& name, const std::string& filePath, const LoadOptions& options =;
bool loadImage(const std::string& name, const std::string& filePath, const LoadOptions& options =;
bool loadShader(const std::string& name, const std::string& vertPath, const std::string& fragPath, const LoadOptions& options =;
bool loadShaderVert(const std::string& name, const std::string& filePath, const LoadOptions& options =;
bool loadShaderFrag(const std::string& name, const std::string& filePath, const LoadOptions& options =;
bool loadINI(const std::string& name, const std::string& filePath, const LoadOptions& options =;
bool loadJSON(const std::string& name, const std::string& filePath, const LoadOptions& options =;
bool loadMap(const std::string& name, const std::string& filePath, const LoadOptions& options =;
bool loadTGUIFont(const std::string& name, const std::string& filePath, const LoadOptions& options =;
bool loadTGUITexture(const std::string& name, const std::string& filePath, const LoadOptions& options =;
bool loadTextureFromMemory(const std::string& name, const void* data, size_t size, const LoadOptions& options =;
bool loadFontFromMemory(const std::string& name, const void* data, size_t size, const LoadOptions& options =;
bool loadSoundFromMemory(const std::string& name, const void* data, size_t size, const LoadOptions& options =;
bool loadAudioEngineSound(const std::string& name, const std::string& filePath, const LoadOptions& options =;
bool loadAudioEngineMusic(const std::string& name, const std::string& filePath, const LoadOptions& options =;
bool loadDirectory(const std::string& directory, ResourceType type, const LoadOptions& options =;
std::future<bool> loadTextureAsync(const std::string& name, const std::string& filePath, const LoadOptions& options =;
std::future<bool> loadFontAsync(const std::string& name, const std::string& filePath, const LoadOptions& options =;
std::future<bool> loadSoundAsync(const std::string& name, const std::string& filePath, const LoadOptions& options =;
void registerTexture(const std::string& name, const std::string& path, const LoadOptions& options =;
void registerFont(const std::string& name, const std::string& path, const LoadOptions& options =;
void registerSound(const std::string& name, const std::string& path, const LoadOptions& options =;
void registerMusic(const std::string& name, const std::string& path, const LoadOptions& options =;
void registerAudioEngineSound(const std::string& name, const std::string& path, const LoadOptions& options =;
void registerAudioEngineMusic(const std::string& name, const std::string& path, const LoadOptions& options =;
void registerMap(const std::string& name, const std::string& path, const LoadOptions& options =;
void registerJSON(const std::string& name, const std::string& path, const LoadOptions& options =;
void registerTGUIFont(const std::string& name, const std::string& path, const LoadOptions& options =;
void registerTGUITexture(const std::string& name, const std::string& path, const LoadOptions& options =;
void registerResource(const std::string& name, const std::string& path, ResourceType type, const LoadOptions& options =;
```

**Methodes publiques / signatures (130) :**
```cpp
using ProgressCallback = std::function<void(int loaded, int total, const std::string& current)>;
ResourceManager();
~ResourceManager();
void init(const std::string& cacheDirectory = "cache/", bool enableCache = false);
void shutdown();
void setDefaultPath(ResourceType type, const std::string& path);
void setCacheEnabled(bool enabled);
void setCacheDirectory(const std::string& dir);
void setAudioManager(AudioManager* am);
bool loadBatch(const std::vector<BatchItem>& items, ProgressCallback onProgress = nullptr);
bool loadFromManifest(const std::string& manifestPath);
void waitForAsync();
void cancelAsync();
void setAlias(const std::string& alias, const std::string& realName);
void removeAlias(const std::string& alias);
bool loadWithAlias(const std::string& alias, const std::string& filePath, ResourceType type);
sf::Texture& getTexture(const std::string& name);
sf::Font& getFont(const std::string& name);
sf::SoundBuffer& getSoundBuffer(const std::string& name);
sf::Music& getMusic(const std::string& name);
sf::Image& getImage(const std::string& name);
sf::Shader& getShader(const std::string& name);
sf::Shader& getShaderVert(const std::string& name);
sf::Shader& getShaderFrag(const std::string& name);
CSimpleIniA* getINI(const std::string& name);
nlohmann::json& getJSON(const std::string& name);
tgui::Font& getTGUIFont(const std::string& name);
tgui::Texture& getTGUITexture(const std::string& name);
template<typename T> T& getCustom(const std::string& name);
bool hasTexture(const std::string& name) const;
bool hasFont(const std::string& name) const;
bool hasSoundBuffer(const std::string& name) const;
bool hasMusic(const std::string& name) const;
bool hasImage(const std::string& name) const;
bool hasShader(const std::string& name) const;
bool hasINI(const std::string& name) const;
bool hasJSON(const std::string& name) const;
bool hasMap(const std::string& name) const;
bool hasTGUIFont(const std::string& name) const;
bool hasTGUITexture(const std::string& name) const;
bool has(const std::string& name) const;
bool hasAlias(const std::string& alias) const;
void unload(const std::string& name);
void unloadByType(ResourceType type);
void unloadByTag(const std::string& tag);
void unloadByGroup(const std::string& group);
void unloadUnused();
void unloadAll();
void clearCache();
void addToGroup(const std::string& group, const std::string& resource);
void removeFromGroup(const std::string& group, const std::string& resource);
std::vector<std::string> getGroup(const std::string& group) const;
void addTag(const std::string& resource, const std::string& tag);
void removeTag(const std::string& resource, const std::string& tag);
std::vector<std::string> getByTag(const std::string& tag) const;
void setPersistent(const std::string& name, bool persistent);
bool isPersistent(const std::string& name) const;
void makeAllPersistent();
void makeNonePersistent();
ResourceInfo getInfo(const std::string& name) const;
std::vector<std::string> getAllNames() const;
std::vector<ResourceInfo> getAllInfos() const;
size_t getMemoryUsage() const;
size_t getResourceCount() const;
size_t getResourceCount(ResourceType type) const;
const Stats& getStats() const;
void renderMap(const std::string& name, sf::RenderWindow& window);
void setMapPosition(const std::string& name, float x, float y);
void setMapScale(const std::string& name, float x, float y);
void onLoad(std::function<void(const std::string&, ResourceType)> callback);
void onUnload(std::function<void(const std::string&, ResourceType)> callback);
void onProgress(std::function<void(const std::string&, float)> callback);
void onError(std::function<void(const std::string&, const std::string&)> callback);
bool createDirectory(const std::string& path);
bool createFile(const std::string& path, const std::string& content);
bool createFileBinary(const std::string& path, const std::vector<char>& data);
bool createFileBinary(const std::string& path, const void* data, size_t size);
bool copyFile(const std::string& source, const std::string& destination);
bool moveFile(const std::string& source, const std::string& destination);
bool deleteFile(const std::string& path);
bool deleteDirectory(const std::string& path);
bool fileExists(const std::string& path) const;
bool directoryExists(const std::string& path) const;
std::string readFile(const std::string& path) const;
std::vector<char> readFileBinary(const std::string& path) const;
std::vector<std::string> listFiles(const std::string& directory, const std::string& extension = "") const;
std::vector<std::string> listDirectories(const std::string& directory) const;
std::string getFileName(const std::string& path) const;
std::string getFileStem(const std::string& path) const;
std::string getFileExtension(const std::string& path) const;
std::string getFileDirectory(const std::string& path) const;
std::string getAbsolutePath(const std::string& path) const;
size_t getFileSize(const std::string& path) const;
std::string getTempDirectory() const;
std::string getCurrentDirectory() const;
bool setCurrentDirectory(const std::string& path);
std::string generateTempFileName(const std::string& prefix = "temp", const std::string& extension = "");
void printStats() const;
void printResources() const;
void dumpToFile(const std::string& filePath) const;
bool loadFromDump(const std::string& filePath);
std::string getResourcePath(const std::string& name) const;
nlohmann::json serializeState() const;
bool deserializeState(const nlohmann::json& j);
bool saveState(const std::string& filePath) const;
bool loadState(const std::string& filePath);
bool reload(const std::string& name);
int reloadAll();
int reloadByType(ResourceType type);
void watchFile(const std::string& path, std::function<void()> callback);
void updateFileWatcher(float dt);
std::unordered_map<std::string, sf::Texture>& getAllTextures();
std::unordered_map<std::string, sf::Font>& getAllFonts();
std::unordered_map<std::string, sf::SoundBuffer>& getAllSoundBuffers();
std::unordered_map<std::string, sf::Image>& getAllImages();
std::unordered_map<std::string, sf::Music>& getAllMusics();
std::unordered_map<std::string, sf::Shader>& getAllShaders();
std::unordered_map<std::string, std::unique_ptr<CSimpleIniA>>& getAllINIs();
std::unordered_map<std::string, nlohmann::json>& getAllJSONs();
std::unordered_map<std::string, tgui::Font>& getAllTGUIFonts();
std::unordered_map<std::string, tgui::Texture>& getAllTGUITextures();
int loadAllPending(bool async = false);
std::future<int> loadAllPendingAsync();
void clearPending();
float getLoadingProgress() const;
std::string getCurrentLoadingFile() const;
int getLoadedCount() const;
int getTotalPendingCount() const;
int getFailedCount() const;
bool isAllLoaded() const;
```

## Physics — Physique : CollisionSystem, PhysicsBackend & WorldPhysics (Box2D)

### `win/Physics/CollisionSystem.hpp` (17318 octets)

```cpp
#include <win/Physics/CollisionSystem.hpp>
```
- **Namespaces** : `Physics`, `win`

#### Enums

- **`win::Physics::CollisionSide`** : `enum class CollisionSide`
  - Valeurs (5) : `None`, `Top`, `Bottom`, `Left`, `Right`
- **`win::Physics::CollisionShape`** : `enum class CollisionShape`
  - Valeurs (6) : `Box`, `Circle`, `Capsule`, `Polygon`, `Line`, `Point`
- **`win::Physics::BodyType`** : `enum class BodyType`
  - Valeurs (4) : `Static`, `Dynamic`, `Kinematic`, `Trigger`
- **`win::Physics::CollisionLayerValues`** : `enum CollisionLayerValues : CollisionLayerMask`
  - Valeurs (18) : `CollisionLayer_None = 0`, `CollisionLayer_Default = 1 << 0`, `CollisionLayer_Player = 1 << 1`, `CollisionLayer_Enemy = 1 << 2`, `CollisionLayer_Wall = 1 << 3`, `CollisionLayer_Floor = 1 << 4`, `CollisionLayer_Ceiling = 1 << 5`, `CollisionLayer_Bullet = 1 << 6`, `CollisionLayer_Item = 1 << 7`, `CollisionLayer_Trigger = 1 << 8`, `CollisionLayer_Projectile = 1 << 9`, `CollisionLayer_Destructible = 1 << 10`, `CollisionLayer_PlayerAttack = 1 << 11`, `CollisionLayer_EnemyAttack = 1 << 12`, `CollisionLayer_Custom1 = 1 << 13`, `CollisionLayer_Custom2 = 1 << 14`, `CollisionLayer_Custom3 = 1 << 15`, `CollisionLayer_All = 0xFFFFFFFF`

#### Alias de types

- `using CollisionLayerMask = uint32_t;`

#### Classes & Structures

##### `struct win::Physics::RaycastHit`

**Membres / champs publics (7) :**
```cpp
bool hit = false;
sf::Vector2f point;
sf::Vector2f normal;
float distance = 0.f;
std::string tag;
void* userData = nullptr;
int hitEdgeIndex = -1;
```

##### `struct win::Physics::Contact`

**Membres / champs publics (8) :**
```cpp
std::string tagA;
std::string tagB;
sf::Vector2f point;
sf::Vector2f normal;
float penetration = 0.f;
float impulse = 0.f;
void* userDataA = nullptr;
void* userDataB = nullptr;
```

##### `struct win::Physics::CollisionShapeData`

**Membres / champs publics (13) :**
```cpp
CollisionShape type = CollisionShape::Box;
sf::Vector2f size = {0.f, 0.f};
float radius = 0.f;
float capsuleRadius = 0.f;
float capsuleHeight = 0.f;
std::vector<sf::Vector2f> vertices;
std::vector<sf::Vector2f> normals;
std::vector<float> edges;
sf::Vector2f start;
sf::Vector2f end;
sf::Vector2f point;
sf::Vector2f offset = {0.f, 0.f};
float rotation = 0.f;
```

##### `struct win::Physics::Collider`

**Membres / champs publics (27) :**
```cpp
std::string tag;
CollisionShapeData shape;
sf::FloatRect bounds;
BodyType bodyType = BodyType::Static;
CollisionLayerMask layer = CollisionLayer_Default;
CollisionLayerMask mask = CollisionLayer_All;
bool isTrigger = false;
bool enabled = true;
void* userData = nullptr;
float density = 1.f;
float friction = 0.3f;
float restitution = 0.f;
float gravityScale = 1.f;
sf::Vector2f velocity = {0.f, 0.f};
sf::Vector2f acceleration = {0.f, 0.f};
float mass = 1.f;
float invMass = 1.f;
std::function<void(const Contact&)> onCollisionEnter;
std::function<void(const Contact&)> onCollisionStay;
std::function<void(const Contact&)> onCollisionExit;
std::function<void(const std::string&)> onTriggerEnter;
std::function<void(const std::string&)> onTriggerExit;
bool pendingRemoval = false;
bool justEntered = false;
bool justExited = false;
std::vector<std::string> currentContacts;
std::vector<std::string> previousContacts;
```

##### `struct win::Physics::CollisionResult`

**Membres / champs publics (6) :**
```cpp
bool collided = false;
CollisionSide side = CollisionSide::None;
sf::Vector2f overlap = {0.f, 0.f};
sf::Vector2f normal = {0.f, 0.f};
float penetration = 0.f;
sf::Vector2f contactPoint = {0.f, 0.f};
```

##### `class win::Physics::Quadtree`

**Methodes publiques / signatures (8) :**
```cpp
Quadtree(const sf::FloatRect& bounds, int maxDepth = 5, int maxObjects = 4);
~Quadtree();
void insert(Collider* collider);
void remove(Collider* collider);
void update(Collider* collider);
std::vector<Collider*> query(const sf::FloatRect& bounds);
std::vector<Collider*> queryPoint(const sf::Vector2f& point);
void clear();
```

##### `struct win::Physics::MoveResult`

**Membres / champs publics (4) :**
```cpp
sf::Vector2f position;
bool collided = false;
sf::Vector2f normal{0.f, 0.f};
std::vector<std::string> hits;
```

##### `class win::Physics::CollisionSystem`

**Membres / champs publics (4) :**
```cpp
Collider* addBox(const std::string& tag, const sf::Vector2f& size, const sf::Vector2f& offset =;
Collider* addCircle(const std::string& tag, float radius, const sf::Vector2f& offset =;
Collider* addCapsule(const std::string& tag, float radius, float height, const sf::Vector2f& offset =;
Collider* addPolygon(const std::string& tag, const std::vector<sf::Vector2f>& vertices, const sf::Vector2f& offset =;
```

**Methodes publiques / signatures (36) :**
```cpp
CollisionSystem();
~CollisionSystem();
void init(const sf::FloatRect& worldBounds);
void setWorldBounds(const sf::FloatRect& bounds);
void setUseQuadtree(bool use);
void setDebugEnabled(bool enabled);
void setDebugColor(const sf::Color& color);
Collider* addLine(const std::string& tag, const sf::Vector2f& start, const sf::Vector2f& end, BodyType type = BodyType::Static);
Collider* addPoint(const std::string& tag, const sf::Vector2f& point, BodyType type = BodyType::Static);
void removeCollider(const std::string& tag);
Collider* getCollider(const std::string& tag);
bool hasCollider(const std::string& tag) const;
void clear();
void update(float dt);
void updateCollider(const std::string& tag, const sf::Vector2f& position, float rotation = 0.f);
void setVelocity(const std::string& tag, const sf::Vector2f& velocity);
void applyForce(const std::string& tag, const sf::Vector2f& force);
void applyImpulse(const std::string& tag, const sf::Vector2f& impulse);
MoveResult moveAndSlide(const std::string& tag, const sf::Vector2f& delta, bool includeDynamic = false);
bool depenetrate(const std::string& tag, bool includeDynamic = false);
void setResolveCollisions(bool enabled);
bool getResolveCollisions() const;
CollisionResult checkCollision(const Collider& a, const Collider& b);
std::vector<Contact> checkAllCollisions();
std::vector<Collider*> queryPoint(const sf::Vector2f& point, CollisionLayerMask layerMask = CollisionLayer_All);
std::vector<Collider*> queryRect(const sf::FloatRect& rect, CollisionLayerMask layerMask = CollisionLayer_All);
std::vector<Collider*> queryCircle(const sf::Vector2f& center, float radius, CollisionLayerMask layerMask = CollisionLayer_All);
RaycastHit raycast(const sf::Vector2f& origin, const sf::Vector2f& direction, float maxDistance = 10000.f, CollisionLayerMask layerMask = CollisionLayer_All);
std::vector<RaycastHit> raycastAll(const sf::Vector2f& origin, const sf::Vector2f& direction, float maxDistance = 10000.f, CollisionLayerMask layerMask = CollisionLayer_All);
void setOnCollision(std::function<void(const Contact&)> callback);
void setOnTrigger(std::function<void(const std::string&, const std::string&)> callback);
void renderDebug(sf::RenderWindow& window);
size_t getColliderCount() const;
size_t getActiveContactCount() const;
const std::vector<Contact>& getContactsThisFrame() const;
void printStats() const;
```

### `win/Physics/PhysicsBackend.hpp` (199 octets)

```cpp
#include <win/Physics/PhysicsBackend.hpp>
```
- **Namespaces** : `Physics`, `win`

#### Enums

- **`win::Physics::PhysicsBackend`** : `enum class PhysicsBackend`
  - Valeurs (4) : `Auto`, `Legacy`, `CollisionSystem`, `WorldPhysics`

### `win/Physics/WorldPhysics.hpp` (9646 octets)

```cpp
#include <win/Physics/WorldPhysics.hpp>
```
- **Namespaces** : `Physics`, `win`

#### Enums

- **`win::Physics::Box2DBodyType`** : `enum class Box2DBodyType`
  - Valeurs (3) : `Static`, `Dynamic`, `Kinematic`
- **`win::Physics::Box2DShapeType`** : `enum class Box2DShapeType`
  - Valeurs (6) : `Box`, `Circle`, `Polygon`, `Chain`, `Edge`, `Capsule`

#### Classes & Structures

##### `struct win::Physics::BodyConfig`

**Membres / champs publics (9) :**
```cpp
Box2DBodyType type = Box2DBodyType::Static;
sf::Vector2f position = {0.f, 0.f};
float angle = 0.f;
float linearDamping = 0.f;
float angularDamping = 0.f;
bool fixedRotation = false;
bool isBullet = false;
bool isEnabled = true;
float gravityScale = 1.f;
```

##### `struct win::Physics::ShapeConfig`

**Membres / champs publics (21) :**
```cpp
Box2DShapeType type = Box2DShapeType::Box;
sf::Vector2f size = {1.f, 1.f};
float radius = 0.5f;
std::vector<sf::Vector2f> vertices;
std::vector<sf::Vector2f> chainVertices;
bool isLoop = false;
sf::Vector2f start = {-0.5f, 0.f};
sf::Vector2f end = {0.5f, 0.f};
float capsuleRadius = 0.5f;
float capsuleHeight = 1.f;
float density = 1.f;
float friction = 0.3f;
float restitution = 0.f;
sf::Vector2f offset = {0.f, 0.f};
float angle = 0.f;
bool isSensor = false;
uint16_t categoryBits = 0x0001;
uint16_t maskBits = 0xFFFF;
int16_t groupIndex = 0;
std::string colliderName;
std::string semantic;
```

##### `struct win::Physics::Box2DContact`

**Membres / champs publics (10) :**
```cpp
std::string tagA;
std::string tagB;
sf::Vector2f point;
sf::Vector2f normal;
float impulse = 0.f;
bool isSensor = false;
std::string colliderNameA;
std::string colliderNameB;
std::string semanticA;
std::string semanticB;
```

##### `struct win::Physics::Box2DContactEvent`

**Membres / champs publics (2) :**
```cpp
Box2DContact contact;
bool began = false;
```

##### `class win::Physics::WorldPhysics`

**Methodes publiques / signatures (58) :**
```cpp
WorldPhysics();
~WorldPhysics();
WorldPhysics(const WorldPhysics&) = delete;
WorldPhysics& operator=(const WorldPhysics&) = delete;
void init(float gravityX = 0.f, float gravityY = 9.8f);
void setGravity(float x, float y);
void setScale(float pixelsPerMeter);
void setAutoClearForces(bool autoClear);
void setContactListener(std::function<void(const Box2DContact&)> callback);
void setTriggerListener(std::function<void(const std::string&, const std::string&)> callback);
void setTriggerContactListener(std::function<void(const Box2DContact&)> callback);
b2BodyId createBody(const std::string& tag, const BodyConfig& config = BodyConfig());
void destroyBody(const std::string& tag);
b2ShapeId addBox(const std::string& bodyTag, const ShapeConfig& config);
b2ShapeId addCircle(const std::string& bodyTag, const ShapeConfig& config);
b2ShapeId addPolygon(const std::string& bodyTag, const ShapeConfig& config);
b2ShapeId addCapsule(const std::string& bodyTag, const ShapeConfig& config);
b2ShapeId addEdge(const std::string& bodyTag, const ShapeConfig& config);
bool replaceShapes(const std::string& bodyTag, const std::vector<ShapeConfig>& configs);
b2BodyId createBox(const std::string& tag, float x, float y, float width, float height, Box2DBodyType type = Box2DBodyType::Dynamic, float density = 1.f, float friction = 0.3f, float restitution = 0.f);
b2BodyId createCircle(const std::string& tag, float x, float y, float radius, Box2DBodyType type = Box2DBodyType::Dynamic, float density = 1.f, float friction = 0.3f, float restitution = 0.f);
b2BodyId createCapsule(const std::string& tag, float x, float y, float radius, float height, Box2DBodyType type = Box2DBodyType::Dynamic, float density = 1.f, float friction = 0.3f, float restitution = 0.f);
b2BodyId getBody(const std::string& tag);
bool exists(const std::string& tag) const;
std::vector<std::string> getAllBodyTags() const;
size_t getShapeCount(const std::string& bodyTag) const;
void setPosition(const std::string& tag, float x, float y);
void setPosition(const std::string& tag, const sf::Vector2f& pos);
sf::Vector2f getPosition(const std::string& tag) const;
void setRotation(const std::string& tag, float angleDegrees);
float getRotation(const std::string& tag) const;
void setTransform(const std::string& tag, float x, float y, float angleDegrees);
void setLinearVelocity(const std::string& tag, float x, float y);
void setLinearVelocity(const std::string& tag, const sf::Vector2f& vel);
sf::Vector2f getLinearVelocity(const std::string& tag) const;
void setAngularVelocity(const std::string& tag, float omega);
float getAngularVelocity(const std::string& tag) const;
void applyForce(const std::string& tag, float fx, float fy);
void applyForce(const std::string& tag, const sf::Vector2f& force);
void applyForceToPoint(const std::string& tag, const sf::Vector2f& force, const sf::Vector2f& point);
void applyImpulse(const std::string& tag, float ix, float iy);
void applyImpulse(const std::string& tag, const sf::Vector2f& impulse);
void applyImpulseToPoint(const std::string& tag, const sf::Vector2f& impulse, const sf::Vector2f& point);
void applyTorque(const std::string& tag, float torque);
void setLinearDamping(const std::string& tag, float damping);
void setAngularDamping(const std::string& tag, float damping);
void setGravityScale(const std::string& tag, float scale);
void setFixedRotation(const std::string& tag, bool fixed);
void setBullet(const std::string& tag, bool bullet);
void setEnabled(const std::string& tag, bool enabled);
void setCollisionFilter(const std::string& bodyTag, uint16_t categoryBits, uint16_t maskBits, int16_t groupIndex = 0);
void step(float dt, int subStepCount = 4);
const std::vector<Box2DContactEvent>& getContactEventsThisStep() const;
void renderDebug(sf::RenderWindow& window);
void setDebugEnabled(bool enabled);
void setDebugColor(const sf::Color& color);
size_t getBodyCount() const;
void printStats() const;
```

## Effects — Effets : Particules, Lumieres, Meteo, Shaders, Cinematiques

### Guide & Test d'apprentissage complet — Effects

Suite complete d'effets visuels : `ParticleSystem`, `LightSystem`, `Weather`, `ParallaxSystem`, `ReflectionsSystem`, `Trail`, `TextEffect`, `Transition`, `Shaders`, `EffectManager`, `EffekseerManager` (effets 3D/2D Effekseer), `CinematicSystem` et `CutsceneSystem`.

### `win/Effects/CinematicSystem.hpp` (14471 octets)

```cpp
#include <win/Effects/CinematicSystem.hpp>
```
- **Namespaces** : `Effects`, `win`

#### Enums

- **`win::Effects::CinematicCameraType`** : `enum class CinematicCameraType`
  - Valeurs (8) : `Fixed`, `Follow`, `Path`, `Spline`, `Shake`, `Zoom`, `Pan`, `Custom`
- **`win::Effects::CinematicEventType`** : `enum class CinematicEventType`
  - Valeurs (26) : `None`, `Wait`, `Dialogue`, `MoveCamera`, `ZoomCamera`, `ShakeCamera`, `FadeIn`, `FadeOut`, `PlaySound`, `PlayMusic`, `StopMusic`, `ShowText`, `HideText`, `ShowImage`, `HideImage`, `SetVariable`, `Callback`, `SpawnEntity`, `MoveEntity`, `AnimateEntity`, `StartEffect`, `StopEffect`, `Letterbox`, `RemoveLetterbox`, `Subtitle`, `Custom`
- **`win::Effects::ScreenEffectType`** : `enum class ScreenEffectType`
  - Valeurs (15) : `None`, `Fade`, `Shake`, `ChromaticAberration`, `Vignette`, `Pixelate`, `Blur`, `Bloom`, `Grayscale`, `Sepia`, `Invert`, `RadialBlur`, `Ripple`, `Dissolve`, `Shatter`

#### Classes & Structures

##### `struct win::Effects::CinematicVariableChanged` `: Event`

**Membres / champs publics (3) :**
```cpp
std::string name;
int value = 0;
std::string getName() const override;
```

**Methodes publiques / signatures (1) :**
```cpp
CinematicVariableChanged(const std::string& variableName, int variableValue) : name(variableName), value(variableValue);
```

##### `struct win::Effects::CinematicCustomEvent` `: Event`

**Membres / champs publics (4) :**
```cpp
std::string cinematicId;
std::string eventId;
std::string targetId;
std::string getName() const override;
```

**Methodes publiques / signatures (1) :**
```cpp
CinematicCustomEvent(const std::string& cinematic, const std::string& event, const std::string& target) : cinematicId(cinematic), eventId(event), targetId(target);
```

##### `struct win::Effects::Waypoint`

**Membres / champs publics (6) :**
```cpp
sf::Vector2f position;
float duration = 0.f;
float delay = 0.f;
std::function<float(float)> easing = nullptr;
std::string easingName = "linear";
std::string name;
```

##### `struct win::Effects::CinematicEvent`

**Membres / champs publics (44) :**
```cpp
std::string id;
CinematicEventType type = CinematicEventType::None;
float startTime = 0.f;
float duration = 0.f;
float endTime = 0.f;
sf::Vector2f startValue = {0.f, 0.f};
sf::Vector2f endValue = {0.f, 0.f};
bool hasExplicitStart = false;
std::function<float(float)> easing = nullptr;
std::string easingName = "linear";
bool relative = false;
std::string targetId;
sf::Vector2f offset = {0.f, 0.f};
std::vector<Waypoint> waypoints;
std::string dialogueId;
std::string speaker;
std::string text;
std::string soundId;
float volume = 1.f;
float fadeTime = 0.f;
std::string textContent;
sf::Vector2f textPosition = {0.f, 0.f};
unsigned int textSize = 24;
sf::Color textColor = sf::Color::White;
std::string imageId;
std::string textureId;
sf::Vector2f imagePosition = {0.f, 0.f};
sf::Vector2f imageScale = {1.f, 1.f};
float letterboxHeight = 100.f;
sf::Color letterboxColor = sf::Color::Black;
std::string variableName;
int variableValue = 0;
std::function<void()> callback;
std::string entityTag;
std::string entityType;
sf::Vector2f spawnPosition = {0.f, 0.f};
std::string animationName;
bool loop = false;
ScreenEffectType effectType = ScreenEffectType::None;
float effectIntensity = 1.f;
std::string subtitleText;
float subtitleDuration = 2.f;
bool completed = false;
bool started = false;
```

**Methodes publiques / signatures (2) :**
```cpp
nlohmann::json toJson() const;
static CinematicEvent fromJson(const nlohmann::json& j);
```

##### `struct win::Effects::Cinematic`

**Membres / champs publics (15) :**
```cpp
std::string id;
std::string name;
std::string description;
std::vector<CinematicEvent> events;
float totalDuration = 0.f;
bool loop = false;
bool autoStart = false;
int priority = 0;
bool skippable = true;
std::function<bool()> canSkip;
std::function<void()> onStart;
std::function<void()> onComplete;
std::function<void(float)> onProgress;
std::function<void(const CinematicEvent&)> onEventStart;
std::function<void(const CinematicEvent&)> onEventComplete;
```

**Methodes publiques / signatures (4) :**
```cpp
nlohmann::json toJson() const;
bool fromJson(const nlohmann::json& j);
bool saveToFile(const std::string& filePath) const;
bool loadFromFile(const std::string& filePath);
```

##### `class win::Effects::CinematicSystem`

**Enums imbriques :**
- `SkipMode` : `Instant`, `Smooth`

**Membres / champs publics (2) :**
```cpp
static CinematicEvent createShowText(const std::string& text, float duration, const sf::Vector2f& position =;
static CinematicEvent createSubtitle(const std::string& text, float duration = 2.f, const sf::Vector2f& position =;
```

**Methodes publiques / signatures (77) :**
```cpp
CinematicSystem();
~CinematicSystem();
void setCamera(Camera2D& camera);
void setTimerManager(TimerManager& manager);
void setEventBus(EventBus& bus);
void setAudioManager(AudioManager& manager);
void setDialogueManager(Dialogue::DialogueManager& manager);
void setEntityManager(EntityManager& manager);
void setEffectsManager(EffectsManager& manager);
void setResourceManager(ResourceManager& manager);
void setRestoreCameraOnComplete(bool restore);
void setRestoreCameraOnSkip(bool restore);
void setSkipMode(SkipMode mode);
SkipMode getSkipMode() const;
void setSmoothSkipDuration(float seconds);
void setPlaybackSpeed(float speed);
float getPlaybackSpeed() const;
void setShowProgressBar(bool show);
bool loadCinematic(const std::string& id, const std::string& filePath);
bool loadCinematic(const Cinematic& cinematic);
void unloadCinematic(const std::string& id);
void unloadAll();
bool hasCinematic(const std::string& id) const;
Cinematic* getCinematic(const std::string& id);
Cinematic& createCinematic(const std::string& id, const std::string& name);
void addEvent(const std::string& cinematicId, const CinematicEvent& event);
void removeEvent(const std::string& cinematicId, const std::string& eventId);
void play(const std::string& id, bool queue = false);
void stop();
void pause();
void resume();
void skip();
void skip(SkipMode mode);
void setSkipDelay(float seconds);
bool isPlaying() const;
bool isPaused() const;
bool isSkipping() const;
bool isActive() const;
float getProgress() const;
std::string getCurrentCinematicId() const;
void queueCinematic(const std::string& id);
void clearQueue();
bool hasQueue() const;
void playNext();
static CinematicEvent createWait(float duration);
static CinematicEvent createMoveCamera(const sf::Vector2f& target, float duration, std::function<float(float)> easing = nullptr);
static CinematicEvent createZoomCamera(float targetZoom, float duration, std::function<float(float)> easing = nullptr);
static CinematicEvent createShakeCamera(float intensity, float duration);
static CinematicEvent createFadeIn(float duration);
static CinematicEvent createFadeOut(float duration);
static CinematicEvent createPlaySound(const std::string& soundId, float volume = 1.f);
static CinematicEvent createPlayMusic(const std::string& musicId, float volume = 0.7f, bool loop = true);
static CinematicEvent createStopMusic(float fadeTime = 0.f);
static CinematicEvent createHideText(const std::string& textId = "");
static CinematicEvent createShowImage(const std::string& imageId, const std::string& textureId, const sf::Vector2f& position, float duration = 0.f);
static CinematicEvent createHideImage(const std::string& imageId = "");
static CinematicEvent createLetterbox(float height, float duration = 0.5f);
static CinematicEvent createRemoveLetterbox(float duration = 0.5f);
static CinematicEvent createCallback(std::function<void()> callback);
static CinematicEvent createDialogue(const std::string& dialogueId);
static CinematicEvent createSetVariable(const std::string& name, int value);
static CinematicEvent createSpawnEntity(const std::string& tag, const std::string& entityType, const sf::Vector2f& position);
static CinematicEvent createMoveEntity(const std::string& tag, const sf::Vector2f& target, float duration, bool relative = false, std::function<float(float)> easing = nullptr);
static CinematicEvent createAnimateEntity(const std::string& tag, const std::string& animationName, bool loop = true);
static CinematicEvent createStartEffect(ScreenEffectType type, float duration, float intensity = 1.f);
static CinematicEvent createStopEffect(ScreenEffectType type);
static CinematicEvent createCustom(const std::string& eventId, const std::string& targetId = "", std::function<void()> callback = nullptr);
void setSkipText(const std::string& text, const sf::Font& font, unsigned int size = 20);
void setSubtitleStyle(const sf::Font& font, unsigned int size = 24, const sf::Color& color = sf::Color::White);
void setLetterboxColor(const sf::Color& color);
void setFadeColor(const sf::Color& color);
void update(float dt);
void render(sf::RenderWindow& window);
void setOnCinematicStart(std::function<void(const std::string&)> cb);
void setOnCinematicComplete(std::function<void(const std::string&)> cb);
void setOnProgress(std::function<void(float)> cb);
void setOnSkip(std::function<void(const std::string&)> cb);
```

### `win/Effects/CutsceneSystem.hpp` (9605 octets)

```cpp
#include <win/Effects/CutsceneSystem.hpp>
```
- **Namespaces** : `Effects`, `win`

#### Enums

- **`win::Effects::CutsceneState`** : `enum class CutsceneState`
  - Valeurs (4) : `Idle`, `Playing`, `Paused`, `Finished`

#### Classes & Structures

##### `struct win::Effects::CutsceneEvent`

**Membres / champs publics (18) :**
```cpp
std::string type;
float duration = 0.f;
bool waitForEnd = true;
sf::Vector2f cameraTarget = {0.f, 0.f};
float cameraZoom = 1.f;
float shakeIntensity = 0.f;
bool moveCamera = false;
bool changeZoom = false;
std::string easing = "linear";
float letterboxHeight = 100.f;
bool triggered = false;
std::string dialogueId;
std::string speaker;
std::string text;
sf::Color flashColor = sf::Color::White;
std::string soundId;
float volume = 1.f;
std::function<void()> callback;
```

##### `struct win::Effects::Cutscene`

**Membres / champs publics (6) :**
```cpp
std::string id;
std::string name;
std::vector<CutsceneEvent> events;
bool skippable = true;
std::function<void()> onStart;
std::function<void()> onComplete;
```

##### `class win::Effects::CutsceneManager`

**Enums imbriques :**
- `SkipMode` : `Instant`, `Smooth`

**Methodes publiques / signatures (55) :**
```cpp
CutsceneManager();
~CutsceneManager();
void setCamera(Camera2D& camera);
void setTimerManager(TimerManager& timer);
void setAudioManager(AudioManager& audio);
void setDialogueManager(Dialogue::DialogueManager& dialogue);
void setTransition(Transition& transition);
void setEntityManager(EntityManager& entities);
void setRestoreCameraOnEnd(bool restore);
void setRestoreCameraOnSkip(bool restore);
void setSkipMode(SkipMode mode);
SkipMode getSkipMode() const;
void setSmoothSkipDuration(float seconds);
void setPlaybackSpeed(float speed);
float getPlaybackSpeed() const;
void addCutscene(const Cutscene& cutscene);
void removeCutscene(const std::string& id);
bool hasCutscene(const std::string& id) const;
Cutscene* getCutscene(const std::string& id);
Cutscene& createCutscene(const std::string& id, const std::string& name);
void addWait(const std::string& cutsceneId, float duration);
void addMoveCamera(const std::string& cutsceneId, const sf::Vector2f& target, float duration, const std::string& easing = "linear", bool waitForEnd = true);
void addZoomCamera(const std::string& cutsceneId, float targetZoom, float duration, const std::string& easing = "linear", bool waitForEnd = true);
void addShakeCamera(const std::string& cutsceneId, float intensity, float duration, bool waitForEnd = false);
void addSubtitle(const std::string& cutsceneId, const std::string& text, float duration, bool waitForEnd = true);
void addFlash(const std::string& cutsceneId, float duration, const sf::Color& color = sf::Color::White, bool waitForEnd = false);
void addDialogue(const std::string& cutsceneId, const std::string& dialogueId);
void addFadeIn(const std::string& cutsceneId, float duration);
void addFadeOut(const std::string& cutsceneId, float duration);
void addPlaySound(const std::string& cutsceneId, const std::string& soundId, float volume = 1.f);
void addCallback(const std::string& cutsceneId, std::function<void()> callback);
void addLetterbox(const std::string& cutsceneId, float height = 100.f, float duration = 0.5f, bool waitForEnd = true);
void addHideLetterbox(const std::string& cutsceneId, float duration = 0.5f, bool waitForEnd = true);
void play(const std::string& id, bool queue = false);
void stop();
void pause();
void resume();
void skip();
void skip(SkipMode mode);
bool isPlaying() const;
bool isPaused() const;
bool isSkipping() const;
bool isActive() const;
float getProgress() const;
std::string getCurrentId() const;
void queue(const std::string& id);
void clearQueue();
void playNext();
void setSkipText(const std::string& text, const sf::Font& font, unsigned int size = 20);
void setSubtitleStyle(const sf::Font& font, unsigned int size = 26, const sf::Color& color = sf::Color::White);
void setLetterboxColor(const sf::Color& color);
void update(float dt);
void render(sf::RenderWindow& window);
void setOnStart(std::function<void(const std::string&)> cb);
void setOnComplete(std::function<void(const std::string&)> cb);
```

### `win/Effects/Effect.hpp` (3645 octets)

```cpp
#include <win/Effects/Effect.hpp>
```
- **Namespaces** : `Effects`, `win`

#### Enums

- **`win::Effects::EffectTarget`** : `enum class EffectTarget`
  - Valeurs (2) : `Screen`, `Object`
- **`win::Effects::DissolveStyle`** : `enum class DissolveStyle`
  - Valeurs (9) : `RunicFlux = 0`, `PrismShatter`, `BlightVapor`, `EmberAsh`, `VoidRift`, `FrostCrystal`, `CyberSweep`, `GoldenDust`, `AcidMelt`

#### Classes & Structures

##### `struct win::Effects::EffectParams`

**Membres / champs publics (12) :**
```cpp
std::string shaderName;
EffectTarget target = EffectTarget::Screen;
sf::Texture* texture = nullptr;
float duration = 1.f;
float intensity = 1.f;
sf::Color color = sf::Color::White;
sf::Vector2f origin = {0.5f, 0.5f};
DissolveStyle dissolveStyle = DissolveStyle::RunicFlux;
std::unordered_map<std::string, float> floatParams;
std::function<void()> onComplete = nullptr;
bool loop = false;
std::string objectId;
```

##### `class win::Effects::Effect`

**Methodes publiques / signatures (17) :**
```cpp
explicit Effect(EffectParams params) : m_params(std::move(params));
void update(float dt);
void update(float dt, std::vector<std::function<void()>>& callbacks);
float progress() const;
float elapsed() const;
bool isFinished() const;
void restart();
const EffectParams& getParams() const;
EffectTarget getTarget() const;
const std::string& getShaderName() const;
const std::string& getObjectId() const;
sf::Texture* getTexture() const;
float getIntensity() const;
const sf::Color& getColor() const;
const sf::Vector2f& getOrigin() const;
DissolveStyle getDissolveStyle() const;
float getFloatParam(const std::string& key, float def = 0.f) const;
```

### `win/Effects/EffectManager.hpp` (4748 octets)

```cpp
#include <win/Effects/EffectManager.hpp>
```
- **Namespaces** : `Effects`, `win`

#### Classes & Structures

##### `class win::Effects::EffectsManager`

**Methodes publiques / signatures (46) :**
```cpp
void init(sf::Vector2u windowSize);
void onResize(sf::Vector2u newSize);
void setResolutionScale(float scale);
float getResolutionScale() const;
void shake(float duration, float intensity = 1.f);
void flash(sf::Color color, float duration = 0.25f);
void chromaticAberration(float amount = 1.f, float duration = 0.6f);
void vignette(float intensity = 0.7f, float duration = 1.f);
void pixelate(float pixelSize = 12.f, float duration = 0.8f);
void gaussianBlur(float amount = 2.5f, float duration = 0.8f);
void bloom(float intensity = 1.f, float duration = -1.f);
void dissolve(sf::Texture& mask, float duration = 1.2f, std::function<void()> onComplete = nullptr);
void dissolve(float duration = 1.2f, DissolveStyle style = DissolveStyle::RunicFlux, sf::Color edgeColor = sf::Color::Transparent, std::function<void()> onComplete = nullptr);
void screenShatter(sf::Vector2f originNormalized, float duration = 1.2f, float intensity = 1.2f, std::function<void()> onComplete = nullptr);
void pixelExplosion(sf::Vector2f originNormalized, float duration = 1.1f, float intensity = 1.f, std::function<void()> onComplete = nullptr);
void ripple(sf::Vector2f originNormalized, float duration = 1.f, float intensity = 1.f);
void radialBlur(sf::Vector2f originNormalized, float intensity = 1.f, float duration = 0.6f);
void grayscale(float intensity = 1.f, float duration = 1.f);
void sepia(float intensity = 1.f, float duration = 1.f);
void invertColors(float duration = 0.5f);
void glitch(float intensity = 1.f, float duration = 0.7f);
void crt(float intensity = 0.75f, float duration = -1.f);
void shockwave(sf::Vector2f originNormalized, float duration = 0.8f, float intensity = 1.f);
void heatHaze(float intensity = 1.f, float duration = -1.f);
void cinemaBars(float ratio = 0.12f, float duration = -1.f);
void underwater(float intensity = 1.f, float duration = -1.f);
void speedLines(float intensity = 1.f, float duration = 1.f);
void stopBloom();
void stopEffect(const std::string& shaderName);
void stopObjectEffect(const std::string& objectId);
void clear();
size_t getActiveScreenEffectCount() const;
size_t getActiveObjectEffectCount() const;
void shatterObject(const std::string& objectId, sf::Vector2f originNormalized, float duration = 1.1f, float intensity = 1.f);
void dissolveObject(const std::string& objectId, sf::Texture& mask, float duration = 1.2f, std::function<void()> onComplete = nullptr);
void dissolveObject(const std::string& objectId, float duration = 1.2f, DissolveStyle style = DissolveStyle::RunicFlux, sf::Color edgeColor = sf::Color::Transparent, std::function<void()> onComplete = nullptr);
void flashObject(const std::string& objectId, sf::Color color, float duration = 0.25f);
void outlineObject(const std::string& objectId, sf::Color color = sf::Color(80, 240, 255), float thickness = 2.5f, float duration = -1.f);
void hologramObject(const std::string& objectId, sf::Color color = sf::Color(60, 220, 255), float duration = -1.f);
void ghostObject(const std::string& objectId, sf::Color color = sf::Color(150, 220, 255), float duration = -1.f);
void iceObject(const std::string& objectId, float duration = -1.f);
void play(EffectParams params);
void drawObject(sf::RenderTarget& target, const sf::Sprite& sprite, const std::string& objectId);
bool hasObjectEffect(const std::string& objectId) const;
void update(float dt);
void render(sf::RenderWindow& window, const std::function<void(sf::RenderTarget&)>& drawScene);
```

### `win/Effects/EffekseerManager.hpp` (9904 octets)

```cpp
#include <win/Effects/EffekseerManager.hpp>
```
- **Namespaces** : `Effects`, `win`

#### Classes & Structures

##### `class win::Effects::EffectData`

**Methodes publiques / signatures (7) :**
```cpp
EffectData(const std::string& name, const std::string& filePath);
bool load(::Effekseer::ManagerRef manager);
void unload();
const std::string& getName() const;
const std::string& getFilePath() const;
const ::Effekseer::EffectRef& getEffectRef() const;
bool isLoaded() const;
```

##### `struct win::Effects::EffectTransform`

**Membres / champs publics (7) :**
```cpp
::Effekseer::Vector3D position = {0.0f, 0.0f, 0.0f};
::Effekseer::Vector3D rotation = {0.0f, 0.0f, 0.0f};
::Effekseer::Vector3D scale = {1.0f, 1.0f, 1.0f};
::Effekseer::Color color = {255, 255, 255, 255};
float speed = 1.0f;
bool loop = false;
int maxFrame = 0;
```

**Methodes publiques / signatures (1) :**
```cpp
void updateMatrix(::Effekseer::Matrix43& out, float pixelsPerUnit = 1.0f) const;
```

##### `class win::Effects::EffectInstance`

**Methodes publiques / signatures (14) :**
```cpp
EffectInstance(const std::string& id, std::shared_ptr<EffectData> data);
~EffectInstance();
void setHandle(::Effekseer::Handle handle);
::Effekseer::Handle getHandle() const;
void setTransform(std::shared_ptr<EffectTransform> transform);
std::shared_ptr<EffectTransform> getTransform() const;
std::shared_ptr<EffectData> getData() const;
const std::string& getId() const;
void setPlaying(bool playing);
bool isPlaying() const;
void update(float dt);
void stop();
double getElapsedTime() const;
void setElapsedTime(double time);
```

##### `class win::Effects::EffekseerManager`

**Membres / champs publics (1) :**
```cpp
std::string play(const std::string& effectName, const sf::Vector3f& position =;
```

**Methodes publiques / signatures (48) :**
```cpp
EffekseerManager();
~EffekseerManager();
bool init(sf::RenderWindow& window, int maxInstances = 2000);
void shutdown();
bool isInitialized() const;
void setViewportSize(const sf::Vector2u& size);
void setPixelsPerUnit(float ppu);
float getPixelsPerUnit() const;
void setVisible(bool visible);
bool isVisible() const;
void setHDREnabled(bool enabled);
bool isHDREnabled() const;
void setBloomEnabled(bool enabled, float intensity = 1.15f, float threshold = 1.0f);
bool isBloomEnabled() const;
void setExposure(float exposure);
void setResolutionScale(float scale);
float getResolutionScale() const;
bool loadEffect(const std::string& name, const std::string& filePath);
bool reloadEffect(const std::string& name);
void unloadEffect(const std::string& name);
void unloadAllEffects();
bool hasEffect(const std::string& name) const;
std::shared_ptr<EffectData> getEffect(const std::string& name);
std::string playAt(const std::string& effectName, const sf::Vector2f& position, bool loop = false, float speed = 1.0f);
void stop(const std::string& instanceId);
void stopAll();
void stopByEffectName(const std::string& effectName);
void pause(const std::string& instanceId);
void resume(const std::string& instanceId);
void setPosition(const std::string& instanceId, const sf::Vector3f& position);
void setPosition(const std::string& instanceId, const sf::Vector2f& position);
void setRotation(const std::string& instanceId, const sf::Vector3f& rotation);
void setScale(const std::string& instanceId, const sf::Vector3f& scale);
void setColor(const std::string& instanceId, const sf::Color& color);
void setSpeed(const std::string& instanceId, float speed);
void setCameraPosition(const sf::Vector3f& position);
void setCameraLookAt(const sf::Vector3f& target);
void setCameraView(const sf::Vector3f& position, const sf::Vector3f& target, const sf::Vector3f& up);
void syncWithView(const sf::View& view, bool perspective3D = true, float fovDeg = 45.0f);
bool isPlaying(const std::string& instanceId) const;
bool isPlayingEffect(const std::string& effectName) const;
std::vector<std::string> getActiveInstances() const;
int getActiveInstanceCount() const;
int getLoadedEffectCount() const;
void update(float dt);
void render();
void setOnEffectFinished(std::function<void(const std::string&)> callback);
void printStats() const;
```

### `win/Effects/LightSystem.hpp` (9835 octets)

```cpp
#include <win/Effects/LightSystem.hpp>
```
- **Namespaces** : `Effects`, `win`

#### Classes & Structures

##### `struct win::Effects::AnimatedLightData`

**Membres / champs publics (5) :**
```cpp
std::function<sf::Color(float)> colorFunc;
std::function<float(float)> intensityFunc;
float speed = 1.f;
float time = 0.f;
bool active = false;
```

##### `struct win::Effects::SoftShadowConfig`

**Membres / champs publics (3) :**
```cpp
bool enabled = false;
float softness = 0.5f;
int samples = 4;
```

##### `struct win::Effects::LightEffect`

**Membres / champs publics (5) :**
```cpp
bool glow = false;
float glowIntensity = 0.5f;
bool lensFlare = false;
bool volumetric = false;
float volumetricIntensity = 0.3f;
```

##### `struct win::Effects::PointLight`

**Membres / champs publics (24) :**
```cpp
std::string name;
sf::Vector2f position = {0.f,0.f};
sf::Color color = sf::Color::White;
float radius = 300.f;
float intensity = 1.f;
float beamAngle = 360.f;
float rotation = 0.f;
bool active = true;
bool flicker = false;
float flickerSpeed = 8.f;
float flickerAmount = 0.1f;
float flickerTimer = 0.f;
float flickerIntensity = 1.f;
bool animated = false;
float animationTime = 0.f;
float animationSpeed = 1.f;
bool glow = false;
float glowIntensity = 0.5f;
bool pulse = false;
float pulseSpeed = 2.f;
float pulseAmount = 0.3f;
bool isRectLight = false;
float rectWidth = 100.f;
float rectHeight = 100.f;
```

##### `struct win::Effects::Edge`

**Membres / champs publics (3) :**
```cpp
sf::Vector2f start;
sf::Vector2f end;
Edge(const sf::Vector2f& s =;
```

##### `class win::Effects::RadialLight` `: public sf::Drawable`

**Membres / champs publics (1) :**
```cpp
void draw(sf::RenderTarget& target, sf::RenderStates states) const override;
```

**Methodes publiques / signatures (9) :**
```cpp
RadialLight();
void setPosition(const sf::Vector2f& pos);
void setRange(float r);
void setColor(const sf::Color& c);
void setIntensity(float i);
void setBeamAngle(float deg);
void setRotation(sf::Angle angle);
void setFade(bool f);
void castLight(const std::vector<Edge>& edges);
```

##### `class win::Effects::LightSystem`

**Methodes publiques / signatures (69) :**
```cpp
LightSystem() = default;
bool init(unsigned w, unsigned h);
void setResolutionScale(float scale);
float getResolutionScale() const;
void setAmbientColor(const sf::Color& c);
sf::Color getAmbientColor() const;
void setBlurPasses(int passes);
void setBlurSpread(float spread);
int getBlurPasses() const;
float getBlurSpread() const;
void enableSoftShadows(bool enable, float softness = 0.5f, int samples = 4);
bool isSoftShadowsEnabled() const;
void setShadowSoftness(float softness);
void enableGlow(bool enable, float intensity = 0.5f);
void enableLensFlare(bool enable);
void enableVolumetricLight(bool enable, float intensity = 0.3f);
void enableDayNightCycle(bool enable, float speed = 0.1f);
void setDayNightTime(float time);
float getDayNightTime() const;
void setDayNightSpeed(float speed);
void animateLight(const std::string& name, std::function<sf::Color(float)> colorFunc, std::function<float(float)> intensityFunc, float speed = 1.f);
void stopLightAnimation(const std::string& name);
void setLightPulse(const std::string& name, bool enable, float speed = 2.f, float amount = 0.3f);
void setLightGlow(const std::string& name, bool enable, float intensity = 0.5f);
void addLight(const std::string& n, float x, float y, const sf::Color& c = sf::Color::White, float r = 300.f, float i = 1.f, float b = 360.f);
void removeLight(const std::string& n);
bool hasLight(const std::string& n) const;
void setLightPosition(const std::string& n, float x, float y);
void setLightPosition(const std::string& n, const sf::Vector2f& p);
void setLightColor(const std::string& n, const sf::Color& c);
void setLightRadius(const std::string& n, float r);
void setLightIntensity(const std::string& n, float v);
void setLightRotation(const std::string& n, float deg);
void setLightBeamAngle(const std::string& n, float deg);
void setLightActive(const std::string& n, bool a);
void setLightFlicker(const std::string& n, bool f, float s = 8.f, float a = 0.1f);
void addRectLight(const std::string& name, float x, float y, float width, float height, const sf::Color& color = sf::Color::White, float intensity = 1.f);
void removeRectLight(const std::string& name);
void setRectLightPosition(const std::string& name, float x, float y);
void setRectLightSize(const std::string& name, float width, float height);
void setRectLightColor(const std::string& name, const sf::Color& color);
void setRectLightIntensity(const std::string& name, float intensity);
void addPointLight(const std::string& n, float x, float y, const sf::Color& c = sf::Color::White, float r = 300.f, float i = 1.f);
void removePointLight(const std::string& n);
void setPointLightPosition(const std::string& n, float x, float y);
void setPointLightFlicker(const std::string& n, bool f, float s = 8.f, float a = 0.1f);
void setPointLightActive(const std::string& n, bool a);
void setPointLightColor(const std::string& n, const sf::Color& c);
void setPointLightRadius(const std::string& n, float r);
void setPointLightIntensity(const std::string& n, float v);
void addSpotLight(const std::string& n, float x, float y, float dx, float dy, const sf::Color& c = sf::Color::White, float r = 300.f, float angle = 45.f, float i = 1.f);
void removeSpotLight(const std::string& n);
void setSpotLightPosition(const std::string& n, float x, float y);
void addShadowEdge(float x1, float y1, float x2, float y2);
void addShadowRect(const sf::FloatRect& r);
void addShadowRect(float x, float y, float w, float h);
void clearShadowEdges();
void clearShadowSegments();
void addShadowSegment(float x1, float y1, float x2, float y2);
void addDynamicShadowRect(const sf::FloatRect& r);
void addDynamicShadowRect(float x, float y, float w, float h);
void addDynamicShadowEdge(float x1, float y1, float x2, float y2);
void clearDynamicShadows();
void update(float dt);
void render(sf::RenderWindow& window);
void renderDebug(sf::RenderWindow& window);
size_t getLightCount() const;
size_t getPointLightCount() const;
size_t getSpotLightCount() const;
```

### `win/Effects/ParallaxSystem.hpp` (8745 octets)

```cpp
#include <win/Effects/ParallaxSystem.hpp>
```
- **Namespaces** : `Effects`, `detail`, `win`

#### Enums

- **`win::Effects::ParallaxLayerType`** : `enum class ParallaxLayerType`
  - Valeurs (6) : `Static`, `Scrolling`, `Fixed`, `Parallax`, `Foreground`, `Background`
- **`win::Effects::LoopMode`** : `enum class LoopMode`
  - Valeurs (4) : `None`, `Horizontal`, `Vertical`, `Both`

#### Classes & Structures

##### `struct win::Effects::ParallaxLayer`

**Membres / champs publics (33) :**
```cpp
std::string id;
std::string textureId;
sf::Texture* texture = nullptr;
sf::Sprite sprite;
sf::Vector2f basePosition = {0.f, 0.f};
sf::Vector2f position = {0.f, 0.f};
sf::Vector2f autoOffset = {0.f, 0.f};
sf::Vector2f scale = {1.f, 1.f};
float rotation = 0.f;
sf::Color color = sf::Color::White;
int zOrder = 0;
ParallaxLayerType type = ParallaxLayerType::Parallax;
sf::Vector2f scrollSpeed = {0.5f, 0.5f};
sf::Vector2f autoScroll = {0.f, 0.f};
bool followZoom = true;
sf::Vector2f waveAmplitude = {0.f, 0.f};
sf::Vector2f waveFrequency = {0.f, 0.f};
float waveTime = 0.f;
LoopMode loopMode = LoopMode::None;
sf::Vector2f loopOffset = {0.f, 0.f};
bool autoLoopOffset = true;
bool animated = false;
float animationSpeed = 1.f;
float animationTime = 0.f;
std::vector<sf::IntRect> animationFrames;
int currentFrame = 0;
float opacity = 1.f;
bool fadeOnEdges = false;
float fadeDistance = 100.f;
sf::Shader* shader = nullptr;
sf::BlendMode blendMode = sf::BlendAlpha;
std::function<void(ParallaxLayer&, float)> onUpdate;
sf::Vector2u originalSize = {0u, 0u};
```

**Methodes publiques / signatures (3) :**
```cpp
ParallaxLayer() : sprite(detail::getDummyParallaxTexture());
explicit ParallaxLayer(sf::Texture& tex) : sprite(tex);
ParallaxLayer(const std::string& n, const std::string& texId) : id(n), textureId(texId), sprite(detail::getDummyParallaxTexture());
```

##### `class win::Effects::ParallaxSystem`

**Membres / champs publics (3) :**
```cpp
void addBackground(const std::string& id, const std::string& textureId, const sf::Vector2f& scrollSpeed =;
void addForeground(const std::string& id, const std::string& textureId, const sf::Vector2f& scrollSpeed =;
void addScrollingBackground(const std::string& id, const std::string& textureId, const sf::Vector2f& autoScroll =;
```

**Methodes publiques / signatures (48) :**
```cpp
ParallaxSystem();
~ParallaxSystem();
void setCamera(Camera2D& camera);
void setCameraPosition(const sf::Vector2f& pos, float zoom = 1.f);
void setResourceManager(ResourceManager& manager);
void setTimerManager(TimerManager& manager);
void setWorldSize(const sf::Vector2f& size);
void setClearColor(const sf::Color& color);
void setEnabled(bool enabled);
bool isEnabled() const;
bool addLayer(const std::string& id, const std::string& textureId, ParallaxLayerType type = ParallaxLayerType::Parallax, int zOrder = 0);
bool addLayerFromFile(const std::string& id, const std::string& filePath, ParallaxLayerType type = ParallaxLayerType::Parallax, int zOrder = 0);
void removeLayer(const std::string& id);
void clearLayers();
bool hasLayer(const std::string& id) const;
ParallaxLayer& getLayer(const std::string& id);
const ParallaxLayer& getLayerConst(const std::string& id) const;
void setLayerPosition(const std::string& id, const sf::Vector2f& position);
void setLayerScale(const std::string& id, const sf::Vector2f& scale);
void setLayerRotation(const std::string& id, float rotation);
void setLayerColor(const std::string& id, const sf::Color& color);
void setLayerOpacity(const std::string& id, float opacity);
void setLayerZOrder(const std::string& id, int zOrder);
void setLayerType(const std::string& id, ParallaxLayerType type);
void setLayerScrollSpeed(const std::string& id, const sf::Vector2f& speed);
void setLayerAutoScroll(const std::string& id, const sf::Vector2f& speed);
void setLayerFollowZoom(const std::string& id, bool follow);
void setLayerWave(const std::string& id, const sf::Vector2f& amplitude, const sf::Vector2f& frequency);
void setLayerLoopMode(const std::string& id, LoopMode mode);
void setLayerShader(const std::string& id, sf::Shader& shader);
void setLayerBlendMode(const std::string& id, const sf::BlendMode& mode);
void setLayerFadeOnEdges(const std::string& id, bool enable, float distance = 100.f);
void setLayerAnimationFrames(const std::string& id, const std::vector<sf::IntRect>& frames, float speed = 1.f);
void setLayerAnimationEnabled(const std::string& id, bool enabled);
void setLayerAnimationSpeed(const std::string& id, float speed);
void setLayerUpdateCallback(const std::string& id, std::function<void(ParallaxLayer&, float)> callback);
void update(float dt);
void render(sf::RenderWindow& window);
void renderLayer(sf::RenderWindow& window, const std::string& id);
void reset();
void setRenderOrder(const std::vector<std::string>& order);
std::vector<std::string> getRenderOrder() const;
nlohmann::json toJson() const;
bool fromJson(const nlohmann::json& j);
bool saveToFile(const std::string& filePath) const;
bool loadFromFile(const std::string& filePath);
const Stats& getStats() const;
void printStats() const;
```

### `win/Effects/ParticleSystem.hpp` (16291 octets)

```cpp
#include <win/Effects/ParticleSystem.hpp>
```
- **Namespaces** : `Effects`, `win`

#### Enums

- **`win::Effects::ParticleEngine`** : `enum class ParticleEngine`
  - Valeurs (1) : `BuiltIn`
- **`win::Effects::ParticleShape`** : `enum class ParticleShape`
  - Valeurs (7) : `Circle`, `Rectangle`, `Line`, `Triangle`, `Star`, `Sprite`, `Heart`
- **`win::Effects::EmitterShape`** : `enum class EmitterShape`
  - Valeurs (7) : `Point`, `Circle`, `Rectangle`, `Line`, `Ring`, `Cone`, `Burst`
- **`win::Effects::ParticleQuality`** : `enum class ParticleQuality`
  - Valeurs (4) : `Low`, `Medium`, `High`, `Ultra`
- **`win::Effects::PresetType`** : `enum class PresetType`
  - Valeurs (14) : `Fire`, `Smoke`, `Explosion`, `Spark`, `Magic`, `Blood`, `Bubble`, `Stars`, `Rain`, `Snow`, `Confetti`, `Hearts`, `Portal`, `Electric`

#### Classes & Structures

##### `struct win::Effects::ParticleAttractor`

**Membres / champs publics (5) :**
```cpp
std::string id;
sf::Vector2f position = {0.f, 0.f};
float strength = 250.f;
float radius = 320.f;
bool vortex = false;
```

##### `struct win::Effects::ParticlePhysicsConfig`

**Membres / champs publics (10) :**
```cpp
bool enabled = false;
bool useWorldPhysics = false;
bool useCollisionSystem = false;
bool isTrigger = false;
float density = 1.0f;
float friction = 0.3f;
float restitution = 0.0f;
float bounceDamping = 0.5f;
win::Physics::BodyType bodyType = win::Physics::BodyType::Dynamic;
std::string collisionTag = "particle";
```

##### `struct win::Effects::ParticleConfig`

**Membres / champs publics (39) :**
```cpp
sf::Color startColor = sf::Color::White;
sf::Color endColor = sf::Color::White;
sf::Color minColor = sf::Color::White;
sf::Color maxColor = sf::Color::White;
bool colorRandom = false;
float startSize = 5.f, endSize = 0.f;
float minSize = 2.f, maxSize = 8.f;
bool sizeRandom = false;
float minSpeed = 50.f, maxSpeed = 150.f;
sf::Vector2f direction = {0.f, -1.f};
float spread = 45.f;
float gravity = 100.f;
float drag = 0.98f;
float turbulence = 0.f;
bool radialDirection = false;
float minLifetime = 1.f, maxLifetime = 2.f;
float emissionRate = 30.f;
int maxParticles = 200;
int burstCount = 0;
float burstDelay = 0.f;
bool rotate = false;
float minRotationSpeed = -90.f, maxRotationSpeed = 90.f;
ParticleShape shape = ParticleShape::Circle;
bool fadeOut = true;
bool glow = false;
float glowIntensity = 0.5f;
bool alignToDirection = false;
bool useTexture = false;
sf::Texture* texture = nullptr;
std::vector<sf::Texture*> animationFrames;
float animationSpeed = 15.f;
bool trail = false;
float trailLength = 0.5f;
EmitterShape emitterShape = EmitterShape::Point;
float emitterRadius = 50.f;
sf::Vector2f emitterSize = {100.f, 100.f};
float emitterRingThickness = 10.f;
float emitterConeAngle = 90.f;
ParticlePhysicsConfig physics;
```

##### `struct win::Effects::BuiltInParticle`

**Membres / champs publics (21) :**
```cpp
sf::Vector2f position, velocity;
sf::Color color;
sf::Color initialColor;
sf::Color targetColor;
float size = 5.f;
float initialSize = 5.f;
float endSize = 0.f;
float lifetime = 1.f, maxLifetime = 1.f;
float rotation = 0.f, rotationSpeed = 0.f;
bool active = true, justEmitted = false;
bool animated = false;
int currentFrame = 0;
float frameTimer = 0.f;
sf::Texture* texture = nullptr;
std::vector<sf::Vector2f> trailPositions;
std::vector<sf::Color> trailColors;
bool hasPhysicsBody = false;
std::string physicsBodyTag;
bool hasCollider = false;
std::string collisionTag;
sf::FloatRect collisionBounds;
```

##### `struct win::Effects::Emitter`

**Membres / champs publics (15) :**
```cpp
std::string name;
sf::Vector2f position;
ParticleConfig config;
std::vector<BuiltInParticle> particles;
bool active = true;
bool paused = false;
bool loop = true;
bool finished = false;
float emitTimer = 0.f, burstTimer = 0.f;
bool burstDone = false;
std::function<void(BuiltInParticle&, float)> onParticleUpdate;
std::function<void(BuiltInParticle&)> onParticleDeath;
std::function<void()> onEmitterFinish;
win::Physics::CollisionSystem* collisionSystem = nullptr;
win::Physics::WorldPhysics* worldPhysics = nullptr;
```

##### `class win::Effects::ParticleSystem`

**Membres / champs publics (1) :**
```cpp
void addEmitter(const std::string& name, const sf::Vector2f& position =;
```

**Methodes publiques / signatures (84) :**
```cpp
ParticleSystem();
~ParticleSystem();
void setQuality(ParticleQuality quality);
ParticleQuality getQuality() const;
void setResolutionScale(float scale);
float getResolutionScale() const;
void setTimeScale(float scale);
float getTimeScale() const;
void setGlowEnabled(bool enabled);
bool isGlowEnabled() const;
void setTrailsEnabled(bool enabled);
bool isTrailsEnabled() const;
void setGlobalMaxParticles(int max);
int getGlobalMaxParticles() const;
void setGlobalWind(const sf::Vector2f& wind);
sf::Vector2f getGlobalWind() const;
void addAttractor(const std::string& id, const sf::Vector2f& pos, float strength = 250.f, float radius = 320.f, bool vortex = false);
void removeAttractor(const std::string& id);
void clearAttractors();
void removeEmitter(const std::string& name);
Emitter& getEmitter(const std::string& name);
bool hasEmitter(const std::string& name) const;
void clear();
void clearAllEffects();
void setPosition(const std::string& name, float x, float y);
void setPosition(const std::string& name, const sf::Vector2f& pos);
void setActive(const std::string& name, bool active);
void setPaused(const std::string& name, bool paused);
void setLoop(const std::string& name, bool loop);
void setConfig(const std::string& name, const ParticleConfig& config);
ParticleConfig& getConfig(const std::string& name);
void setSize(const std::string& name, float startSize, float endSize);
void setSizeRandom(const std::string& name, float minSize, float maxSize);
void setColor(const std::string& name, const sf::Color& start, const sf::Color& end);
void setColorRandom(const std::string& name, const sf::Color& min, const sf::Color& max);
void setGravity(const std::string& name, float gravity);
void setDrag(const std::string& name, float drag);
void setTurbulence(const std::string& name, float turbulence);
void setSpeed(const std::string& name, float minSpeed, float maxSpeed);
void setLifetime(const std::string& name, float minLifetime, float maxLifetime);
void setDirection(const std::string& name, float angleDegrees, float spread);
void setDirection(const std::string& name, const sf::Vector2f& direction, float spread);
void setEmissionRate(const std::string& name, float rate);
void setMaxParticles(const std::string& name, int max);
void setShape(const std::string& name, ParticleShape shape);
void setGlow(const std::string& name, bool enable, float intensity = 0.5f);
void setTrail(const std::string& name, bool enable, float length = 0.5f);
void setPhysicsEnabled(const std::string& name, bool enabled);
void setPhysicsCollisionTag(const std::string& name, const std::string& tag);
void setCollisionSystem(win::Physics::CollisionSystem* system);
void setWorldPhysics(win::Physics::WorldPhysics* physics);
void setTexture(const std::string& name, sf::Texture& texture);
void setAnimationFrames(const std::string& name, const std::vector<sf::Texture*>& frames, float fps);
void setEmitterPoint(const std::string& name);
void setEmitterCircle(const std::string& name, float radius);
void setEmitterRectangle(const std::string& name, float width, float height);
void setEmitterLine(const std::string& name, float length);
void setEmitterRing(const std::string& name, float radius, float thickness);
void setEmitterCone(const std::string& name, float radius, float angle);
void addPreset(const std::string& name, PresetType presetType, const sf::Vector2f& position);
void burst(const std::string& name, int count);
void stop(const std::string& name);
void stopAll();
void clearParticles(const std::string& name);
void setOnParticleUpdate(const std::string& name, std::function<void(BuiltInParticle&, float)> callback);
void setOnParticleDeath(const std::string& name, std::function<void(BuiltInParticle&)> callback);
void setOnEmitterFinish(const std::string& name, std::function<void()> callback);
bool saveConfigJSON(const std::string& emitterName, const std::string& filePath);
bool loadConfigJSON(const std::string& emitterName, const std::string& filePath);
std::string exportConfigToJSON(const std::string& emitterName);
bool importConfigFromJSON(const std::string& emitterName, const std::string& jsonString);
bool saveConfigINI(const std::string& emitterName, const std::string& filePath);
bool loadConfigINI(const std::string& emitterName, const std::string& filePath);
void loadFromINI(const std::string& emitterName, const std::string& filePath);
void saveToINI(const std::string& emitterName, const std::string& filePath);
bool saveAllConfigsJSON(const std::string& directoryPath);
bool loadAllConfigsJSON(const std::string& directoryPath);
std::vector<std::string> getEmitterNames() const;
void update(float dt);
void render(sf::RenderWindow& window);
size_t getEmitterCount() const;
size_t getParticleCount() const;
size_t getParticleCount(const std::string& name) const;
void printStats() const;
```

### `win/Effects/ReflectionsSystem.hpp` (12889 octets)

```cpp
#include <win/Effects/ReflectionsSystem.hpp>
```
- **Namespaces** : `Effects`, `win`

#### Enums

- **`win::Effects::ReflectionType`** : `enum class ReflectionType`
  - Valeurs (6) : `None`, `Ground`, `Water`, `Mirror`, `Glow`, `Custom`
- **`win::Effects::ShadowType`** : `enum class ShadowType`
  - Valeurs (4) : `None`, `Ellipse`, `Circle`, `Custom`

#### Classes & Structures

##### `struct win::Effects::ReflectionConfig`

**Membres / champs publics (18) :**
```cpp
ReflectionType type = ReflectionType::Mirror;
float opacity = 0.5f;
float blur = 0.f;
float yOffset = 0.f;
float scale = 1.f;
float scaleY = 1.f;
float skewX = 0.f;
bool flipY = true;
bool dynamic = true;
bool clipBelowGround = true;
sf::Color tint = sf::Color::White;
float fadeStrength = 0.75f;
float fadePower = 1.35f;
float waveAmplitude = 0.f;
float waveSpeed = 2.f;
float glowIntensity = 0.f;
float rotation = 0.f;
sf::Vector2f offset = {0.f, 0.f};
```

##### `struct win::Effects::ShadowConfig`

**Membres / champs publics (10) :**
```cpp
ShadowType type = ShadowType::Ellipse;
float radius = 50.f;
float opacity = 0.6f;
float softness = 0.65f;
sf::Vector2f offset = {0.f, 6.f};
sf::Color color = sf::Color::Black;
bool dynamic = true;
float scaleX = 1.f;
float scaleY = 0.3f;
float skewX = 0.f;
```

##### `struct win::Effects::GroundShadow` `: public sf::Drawable, public sf::Transformable`

**Membres / champs publics (1) :**
```cpp
void draw(sf::RenderTarget& target, sf::RenderStates states) const override;
```

**Methodes publiques / signatures (10) :**
```cpp
GroundShadow();
void setConfig(const ShadowConfig& config);
const ShadowConfig& getConfig() const;
void setRadius(float radius);
void setOpacity(float opacity);
void setColor(const sf::Color& color);
void setShadowScale(float x, float y);
void setOffset(const sf::Vector2f& offset);
void setSoftness(float softness);
void setSkew(float skewX);
```

##### `struct win::Effects::ReflectionData`

**Membres / champs publics (14) :**
```cpp
std::string name;
sf::Sprite* targetSprite = nullptr;
const sf::Drawable* targetDrawable = nullptr;
std::function<sf::FloatRect()> boundsGetter;
ReflectionConfig config;
std::unique_ptr<sf::RenderTexture> reflectionTexture;
std::unique_ptr<sf::Sprite> reflectionSprite;
bool active = true;
bool isGroundShadow = false;
float time = 0.f;
GroundShadow shadow;
ShadowConfig shadowConfig;
std::function<void(ReflectionData&, float)> onUpdate;
std::function<void(ReflectionData&, sf::RenderWindow&)> onRender;
```

**Methodes publiques / signatures (6) :**
```cpp
ReflectionData() = default;
~ReflectionData() = default;
ReflectionData(const ReflectionData&) = delete;
ReflectionData& operator=(const ReflectionData&) = delete;
ReflectionData(ReflectionData&&) = default;
ReflectionData& operator=(ReflectionData&&) = default;
```

##### `class win::Effects::ReflectionsSystem`

**Membres / champs publics (8) :**
```cpp
bool addReflection(const std::string& name, sf::Sprite& sprite, const ReflectionConfig& config =;
bool addReflection(const std::string& name, sf::Shape& shape, const ReflectionConfig& config =;
bool addReflection(const std::string& name, sf::Text& text, const ReflectionConfig& config =;
bool addReflection(const std::string& name, const sf::Drawable& drawable, std::function<sf::FloatRect()> boundsGetter, const ReflectionConfig& config =;
bool addReflection(const std::string& name, const sf::Drawable& drawable, const sf::FloatRect& bounds, const ReflectionConfig& config =;
bool addGroundShadow(const std::string& name, sf::Sprite& sprite, const ShadowConfig& config =;
bool addGroundShadow(const std::string& name, sf::Shape& shape, const ShadowConfig& config =;
bool addGroundShadow(const std::string& name, std::function<sf::FloatRect()> boundsGetter, const ShadowConfig& config =;
```

**Methodes publiques / signatures (55) :**
```cpp
ReflectionsSystem();
~ReflectionsSystem();
bool init(unsigned int screenWidth, unsigned int screenHeight);
void setScreenSize(unsigned int width, unsigned int height);
void setResolutionScale(float scale);
float getResolutionScale() const;
void setView(const sf::View& view);
void resetView();
void setEnabled(bool enabled);
bool isEnabled() const;
void setGlobalOpacity(float opacity);
float getGlobalOpacity() const;
void setTimeScale(float scale);
float getTimeScale() const;
void removeReflection(const std::string& name);
void updateReflection(const std::string& name, const ReflectionConfig& config);
bool hasReflection(const std::string& name) const;
ReflectionData* getReflection(const std::string& name);
void clear();
void setActive(const std::string& name, bool active);
void addGroundShadow(const std::string& name, sf::Sprite& sprite, float radius = 50.f, float opacity = 0.6f);
void updateGroundShadow(const std::string& name, const ShadowConfig& config);
void removeGroundShadow(const std::string& name);
void setShadowRadius(const std::string& name, float radius);
void setShadowOpacity(const std::string& name, float opacity);
void setShadowColor(const std::string& name, const sf::Color& color);
void setShadowOffset(const std::string& name, const sf::Vector2f& offset);
void setShadowScale(const std::string& name, float x, float y);
void setShadowSoftness(const std::string& name, float softness);
void setShadowSkew(const std::string& name, float skewX);
void setGroundShadow(const std::string& name);
void setWaterReflection(const std::string& name);
void setMirrorReflection(const std::string& name);
void setGlowReflection(const std::string& name);
void setBlur(const std::string& name, float amount);
void setOpacity(const std::string& name, float opacity);
void setWaveAmplitude(const std::string& name, float amplitude);
void setGlowIntensity(const std::string& name, float intensity);
void setTint(const std::string& name, const sf::Color& tint);
void setOffset(const std::string& name, const sf::Vector2f& offset);
void setRotation(const std::string& name, float rotation);
void setFade(const std::string& name, float strength, float power = 1.35f);
void setSkew(const std::string& name, float skewX);
void setScale(const std::string& name, float scaleX, float scaleY);
void setCustomUpdate(const std::string& name, std::function<void(ReflectionData&, float)> callback);
void setCustomRender(const std::string& name, std::function<void(ReflectionData&, sf::RenderWindow&)> callback);
void update(float dt);
void render(sf::RenderWindow& window);
void renderShadows(sf::RenderWindow& window);
void renderReflections(sf::RenderWindow& window);
void setOnReflectionUpdated(std::function<void(const std::string&, sf::Sprite&)> callback);
void setOnShadowUpdated(std::function<void(const std::string&, const GroundShadow&)> callback);
size_t getReflectionCount() const;
size_t getShadowCount() const;
void printStats() const;
```

### `win/Effects/Shaders.hpp` (18481 octets)

```cpp
#include <win/Effects/Shaders.hpp>
```
- **Namespaces** : `Effects`, `Shaders`, `win`

#### Enums

- **`win::Effects::Shaders::ShaderQuality`** : `enum class ShaderQuality`
  - Valeurs (4) : `Low`, `Medium`, `High`, `Ultra`

### `win/Effects/TextEffect.hpp` (7790 octets)

```cpp
#include <win/Effects/TextEffect.hpp>
```
- **Namespaces** : `Effects`, `win`

#### Enums

- **`win::Effects::TextEffectType`** : `enum class TextEffectType`
  - Valeurs (21) : `None`, `Typewriter`, `Wave`, `Shake`, `Rainbow`, `FadeIn`, `FadeOut`, `Bounce`, `Glitch`, `Neon`, `Gradient`, `Float`, `Pulse`, `Swing`, `Matrix`, `Fire`, `Ice`, `Spin`, `Spiral`, `Chromatic`, `Custom`

#### Classes & Structures

##### `struct win::Effects::LocalStyle`

**Membres / champs publics (6) :**
```cpp
sf::Color color = sf::Color::White;
TextEffectType effect = TextEffectType::None;
float effectParam = 0.f;
bool hasColor = false;
float scale = 1.f;
float rotation = 0.f;
```

##### `struct win::Effects::TextLetter`

**Membres / champs publics (12) :**
```cpp
sf::Text text;
sf::Text shadow;
sf::Vector2f basePosition;
sf::Vector2f glyphCenterOffset = {0.f, 0.f};
float advance = 0.f;
sf::Color baseColor = sf::Color::White;
float alpha = 255.f;
bool visible = false;
float scale = 1.f;
float rotation = 0.f;
LocalStyle style;
float localTime = 0.f;
```

**Methodes publiques / signatures (5) :**
```cpp
TextLetter() : text(getDummyFont(), "", 12), shadow(getDummyFont(), "", 12);
TextLetter(const TextLetter&) = default;
TextLetter& operator=(const TextLetter&) = default;
TextLetter(TextLetter&&) = default;
TextLetter& operator=(TextLetter&&) = default;
```

##### `struct win::Effects::TextEmitter`

**Membres / champs publics (47) :**
```cpp
std::string name;
std::string rawContent;
std::string plainContent;
sf::Font* font = nullptr;
unsigned int charSize = 24;
sf::Color defaultColor = sf::Color::White;
sf::Vector2f position = {0.f, 0.f};
sf::Vector2f origin = {0.f, 0.f};
float letterSpacing = 0.f;
float lineSpacing = 0.f;
sf::Color outlineColor = sf::Color::Transparent;
float outlineThickness = 0.f;
sf::Vector2f dropShadowOffset = {0.f, 0.f};
sf::Color dropShadowColor = sf::Color::Transparent;
TextEffectType type = TextEffectType::None;
bool active = true;
bool loop = false;
float speed = 1.f;
float time = 0.f;
float typeTimer = 0.f;
int typeIndex = 0;
float typeDelay = 0.05f;
bool finished = false;
std::function<void()> onComplete;
std::vector<TextLetter> letters;
std::function<void(TextLetter&, int index, float time)> customUpdate;
bool popUp = false;
float popUpDuration = 0.2f;
float popUpScaleStart = 1.5f;
float popUpScaleEnd = 1.0f;
bool glitch = false;
float glitchIntensity = 0.1f;
float glitchTimer = 0.f;
bool neon = false;
sf::Color neonColor = sf::Color::Cyan;
float neonPulseSpeed = 2.f;
bool gradient = false;
sf::Color gradientStart = sf::Color::Red;
sf::Color gradientEnd = sf::Color::Blue;
bool gradientHorizontal = true;
bool showTypeCursor = false;
char typeCursorChar = '_';
win::AudioManager* audioManager = nullptr;
std::string typeSoundName = "";
bool playTypeSound = false;
int lineWrapWidth = 0;
bool autoNewLine = false;
```

**Methodes publiques / signatures (4) :**
```cpp
TextEmitter() = default;
TextEmitter(const TextEmitter&) = delete;
TextEmitter(TextEmitter&& other) noexcept;
TextEmitter& operator=(TextEmitter&& other) noexcept;
```

##### `class win::Effects::TextEffect`

**Membres / champs publics (1) :**
```cpp
void addText(const std::string& name, const std::string& content, sf::Font& font, unsigned int charSize = 24, const sf::Color& color = sf::Color::White, const sf::Vector2f& pos =;
```

**Methodes publiques / signatures (32) :**
```cpp
TextEffect();
~TextEffect();
void removeText(const std::string& name);
TextEmitter& getText(const std::string& name);
void clear();
void setType(const std::string& name, TextEffectType type);
void setContent(const std::string& name, const std::string& content);
void setPosition(const std::string& name, const sf::Vector2f& pos);
void setOrigin(const std::string& name, const sf::Vector2f& origin);
void centerOrigin(const std::string& name);
void setColor(const std::string& name, const sf::Color& color);
void setSpeed(const std::string& name, float speed);
void setLoop(const std::string& name, bool loop);
void setActive(const std::string& name, bool active);
void setTypeDelay(const std::string& name, float delay);
void setTypeCursor(const std::string& name, bool enable, char cursorChar = '_');
void setOnComplete(const std::string& name, std::function<void()> cb);
void restart(const std::string& name);
bool isFinished(const std::string& name) const;
void setCustomUpdate(const std::string& name, std::function<void(TextLetter&, int, float)> updateFunc);
void setLineWrap(const std::string& name, int width, bool autoNewLine = true);
void setLetterSpacing(const std::string& name, float spacing);
void setLineSpacing(const std::string& name, float spacing);
void setOutline(const std::string& name, const sf::Color& color, float thickness);
void setDropShadow(const std::string& name, const sf::Vector2f& offset, const sf::Color& color);
void setPopUp(const std::string& name, bool enable, float duration = 0.2f, float startScale = 1.5f);
void setTypeSound(const std::string& name, win::AudioManager& audioManager, const std::string& soundName);
void setGlitch(const std::string& name, bool enable, float intensity = 0.1f);
void setNeon(const std::string& name, bool enable, const sf::Color& color = sf::Color::Cyan, float pulseSpeed = 2.f);
void setGradient(const std::string& name, bool enable, const sf::Color& start, const sf::Color& end, bool horizontal = true);
void update(float dt);
void render(sf::RenderWindow& window);
```

### `win/Effects/Trail.hpp` (7703 octets)

```cpp
#include <win/Effects/Trail.hpp>
```
- **Namespaces** : `Effects`, `win`

#### Enums

- **`win::Effects::TrailRenderType`** : `enum class TrailRenderType`
  - Valeurs (17) : `Line`, `Circles`, `Ribbon`, `Ghost`, `Flame`, `Lightning`, `Sparkles`, `Laser`, `Dotted`, `Rainbow`, `Ice`, `Smoke`, `Pixel`, `Ribbon3D`, `Mesh3D`, `Energy3D`, `Custom`

#### Classes & Structures

##### `struct win::Effects::TrailPoint`

**Membres / champs publics (5) :**
```cpp
sf::Vector2f position;
float age = 0.f;
float lifetime = 0.5f;
float size = 8.f;
sf::Color color;
```

##### `struct win::Effects::TrailPoint3D`

**Membres / champs publics (8) :**
```cpp
sf::Vector3f position;
sf::Vector3f normal = {0.f, 1.f, 0.f};
sf::Vector3f tangent = {1.f, 0.f, 0.f};
float age = 0.f;
float lifetime = 0.5f;
float size = 8.f;
sf::Color color;
float texCoordU = 0.f;
```

##### `struct win::Effects::TrailEmitter`

**Membres / champs publics (16) :**
```cpp
std::string name;
TrailRenderType renderType = TrailRenderType::Ribbon;
bool active = true;
float lifetime = 0.5f;
float size = 8.f;
float endSize = 0.f;
sf::Color startColor = sf::Color::White;
sf::Color endColor = sf::Color::Transparent;
int maxPoints = 50;
float minDistance = 4.f;
sf::Texture* texture = nullptr;
bool use3D = false;
std::vector<TrailPoint> points;
std::vector<TrailPoint3D> points3D;
std::function<void(sf::RenderWindow&, const std::vector<TrailPoint>&)> customRender;
std::function<void(sf::RenderWindow&, const std::vector<TrailPoint3D>&, const sf::Vector3f&)> customRender3D;
```

##### `class win::Effects::Trail`

**Methodes publiques / signatures (33) :**
```cpp
Trail();
~Trail();
bool initShadersGL();
void setCameraPosition(const sf::Vector3f& pos);
void setCameraTarget(const sf::Vector3f& target);
void setCameraUp(const sf::Vector3f& up);
void setFOV(float fov);
void enableGlow(bool enable, float intensity = 0.7f);
void addTrail(const std::string& name, TrailRenderType type, const sf::Color& startColor = sf::Color::White, const sf::Color& endColor = sf::Color::Transparent, float lifetime = 0.5f, float size = 8.f, int maxPoints = 50);
void addTrail3D(const std::string& name, TrailRenderType type, const sf::Color& startColor = sf::Color::White, const sf::Color& endColor = sf::Color::Transparent, float lifetime = 0.5f, float size = 8.f, int maxPoints = 50);
void removeTrail(const std::string& name);
TrailEmitter& getTrail(const std::string& name);
void clear();
void setPosition(const std::string& name, float x, float y);
void setPosition(const std::string& name, const sf::Vector2f& pos);
void setPosition3D(const std::string& name, float x, float y, float z);
void setPosition3D(const std::string& name, const sf::Vector3f& pos);
void setActive(const std::string& name, bool active);
void setColors(const std::string& name, const sf::Color& start, const sf::Color& end);
void setLifetime(const std::string& name, float lifetime);
void setSize(const std::string& name, float size, float endSize = 0.f);
void setMaxPoints(const std::string& name, int max);
void setMinDistance(const std::string& name, float distance);
void setTexture(const std::string& name, sf::Texture& texture);
void setRenderType(const std::string& name, TrailRenderType type);
void setUse3D(const std::string& name, bool use3D);
void setCustomRender(const std::string& name, std::function<void(sf::RenderWindow&, const std::vector<TrailPoint>&)> renderFunc);
void setCustomRender3D(const std::string& name, std::function<void(sf::RenderWindow&, const std::vector<TrailPoint3D>&, const sf::Vector3f&)> renderFunc);
void clearPoints(const std::string& name);
void update(float dt);
void render(sf::RenderWindow& window);
size_t getCount() const;
size_t getPointCount(const std::string& name) const;
```

### `win/Effects/Transition.hpp` (11427 octets)

```cpp
#include <win/Effects/Transition.hpp>
```
- **Namespaces** : `Effects`, `win`

#### Enums

- **`win::Effects::TransitionType`** : `enum class TransitionType`
  - Valeurs (28) : `Fade`, `SlideLeft`, `SlideRight`, `SlideUp`, `SlideDown`, `ZoomIn`, `ZoomOut`, `Wipe`, `CircleWipe`, `Flash`, `FlipHorizontal`, `FlipVertical`, `Rotate`, `Blur`, `Mosaic`, `RadialWipe`, `CrossFade`, `Shatter`, `Curtains`, `Blinds`, `GlitchTear`, `DiamondWipe`, `SplitHorizontal`, `SplitVertical`, `TVShutdown`, `IrisBox`, `Dissolve`, `Custom`
- **`win::Effects::TransitionState`** : `enum class TransitionState`
  - Valeurs (3) : `Idle`, `FadeIn`, `FadeOut`
- **`win::Effects::EasingType`** : `enum class EasingType`
  - Valeurs (15) : `Linear`, `QuadIn`, `QuadOut`, `QuadInOut`, `CubicIn`, `CubicOut`, `CubicInOut`, `SineIn`, `SineOut`, `SineInOut`, `BackIn`, `BackOut`, `BackInOut`, `BounceOut`, `ElasticOut`
- **`win::Effects::ShatterPattern`** : `enum class ShatterPattern`
  - Valeurs (5) : `Radial`, `Diagonal`, `Explosion`, `ShatterDown`, `Random`

#### Classes & Structures

##### `struct win::Effects::TransitionData`

**Membres / champs publics (21) :**
```cpp
TransitionType type = TransitionType::Fade;
TransitionState state = TransitionState::Idle;
float duration = 1.f;
float timer = 0.f;
float progress = 0.f;
float easedProgress = 0.f;
sf::Color color = sf::Color::Black;
sf::Color startColor = sf::Color::Black;
sf::Color endColor = sf::Color::Black;
bool active = false;
bool freezeUpdate = false;
bool useCustomColors = false;
EasingType easing = EasingType::QuadOut;
std::function<void()> onComplete;
std::function<void(float progress)> onProgress;
bool midpointCalled = false;
float customParam1 = 0.f;
float customParam2 = 0.f;
int customIntParam = 0;
sf::Vector2f customVec2 = {0.f, 0.f};
std::string customName = "";
```

##### `class win::Effects::Transition`

**Methodes publiques / signatures (66) :**
```cpp
Transition();
~Transition();
bool init(unsigned int width, unsigned int height);
void setResolutionScale(float scale);
float getResolutionScale() const;
void setAudioManager(win::AudioManager& audioManager);
void setTransitionSound(const std::string& soundName, float volume = 1.0f);
void setTransitionSound(TransitionType type, const std::string& soundName, float volume = 1.0f);
void setSoundEnabled(bool enabled);
bool isSoundEnabled() const;
void setShatterPattern(ShatterPattern pattern);
ShatterPattern getShatterPattern() const;
void setShatterGrid(int cols, int rows);
void setShatterRandomGrid(bool randomGrid);
void setShatterCrackDelay(float ratio);
float getShatterCrackDelay() const;
void setDissolveStyle(DissolveStyle style, sf::Color edgeColor = sf::Color::Transparent);
DissolveStyle getDissolveStyle() const;
void playFadeOut(float duration = 0.5f, std::function<void()> onComplete = nullptr);
void playFadeIn(float duration = 0.5f, std::function<void()> onComplete = nullptr);
void play(TransitionType type, float duration = 0.5f, std::function<void()> onComplete = nullptr);
void playAdvanced(TransitionType type, float duration = 0.5f, EasingType easing = EasingType::QuadOut, std::function<void(float progress)> onProgress = nullptr, std::function<void()> onComplete = nullptr, const sf::Color& startColor = sf::Color::Black, const sf::Color& endColor = sf::Color::Transparent);
void playSlideFromLeft(float duration = 0.5f, std::function<void()> onComplete = nullptr);
void playSlideFromRight(float duration = 0.5f, std::function<void()> onComplete = nullptr);
void playSlideFromTop(float duration = 0.5f, std::function<void()> onComplete = nullptr);
void playSlideFromBottom(float duration = 0.5f, std::function<void()> onComplete = nullptr);
void playZoomIn(float duration = 0.5f, std::function<void()> onComplete = nullptr);
void playZoomOut(float duration = 0.5f, std::function<void()> onComplete = nullptr);
void playFlipHorizontal(float duration = 0.5f, std::function<void()> onComplete = nullptr);
void playFlipVertical(float duration = 0.5f, std::function<void()> onComplete = nullptr);
void playRotate(float duration = 0.5f, float rotations = 1.f, std::function<void()> onComplete = nullptr);
void playBlur(float duration = 0.5f, std::function<void()> onComplete = nullptr);
void playMosaic(float duration = 0.5f, int startSize = 4, int endSize = 64, std::function<void()> onComplete = nullptr);
void playRadialWipe(float duration = 0.5f, std::function<void()> onComplete = nullptr);
void playCrossFade(float duration = 0.5f, std::function<void()> onComplete = nullptr);
void playCircleReveal(float duration = 0.5f, std::function<void()> onComplete = nullptr);
void playShatter(float duration = 1.0f, int cols = 10, int rows = 6, std::function<void()> onComplete = nullptr);
void playShatter(float duration, ShatterPattern pattern, int cols = 10, int rows = 6, std::function<void()> onComplete = nullptr);
void playCurtains(float duration = 0.6f, std::function<void()> onComplete = nullptr);
void playBlinds(float duration = 0.6f, int count = 12, std::function<void()> onComplete = nullptr);
void playGlitchTear(float duration = 0.6f, std::function<void()> onComplete = nullptr);
void playDiamondWipe(float duration = 0.7f, std::function<void()> onComplete = nullptr);
void playSplitHorizontal(float duration = 0.6f, std::function<void()> onComplete = nullptr);
void playSplitVertical(float duration = 0.6f, std::function<void()> onComplete = nullptr);
void playTVShutdown(float duration = 0.55f, std::function<void()> onComplete = nullptr);
void playIrisBox(float duration = 0.6f, std::function<void()> onComplete = nullptr);
void playDissolve(float duration = 1.1f, DissolveStyle style = DissolveStyle::RunicFlux, sf::Color edgeColor = sf::Color::Transparent, std::function<void()> onComplete = nullptr);
void registerCustom(const std::string& name, std::function<void(sf::RenderWindow&, float, const TransitionData&)> renderFunc);
void playCustom(const std::string& name, float duration = 0.5f, std::function<void()> onComplete = nullptr);
bool isPlaying() const;
bool isIdle() const;
void setFreezeUpdate(bool freeze);
bool shouldFreezeUpdate() const;
float getProgress() const;
float getEasedProgress() const;
const TransitionData& getData() const;
float getCameraZoomFactor() const;
void applyCameraView(sf::RenderWindow& window, const sf::View& baseView) const;
void setColor(const sf::Color& color);
void setCustomParam(float param1, float param2 = 0.f);
void setCustomIntParam(int param);
void update(float dt);
void render(sf::RenderWindow& window);
void captureScreen(sf::RenderWindow& window);
void stop();
void reset();
```

### `win/Effects/Weather.hpp` (11178 octets)

```cpp
#include <win/Effects/Weather.hpp>
```
- **Namespaces** : `Effects`, `win`

#### Enums

- **`win::Effects::WeatherType`** : `enum class WeatherType`
  - Valeurs (22) : `None`, `Rain`, `Snow`, `Fog`, `Storm`, `Sandstorm`, `Hail`, `HeatWave`, `Aurora`, `LeafFall`, `Dust`, `Bubble`, `Stars`, `Ash`, `CherryBlossom`, `Fireflies`, `MeteorShower`, `Spore`, `BloodRain`, `Confetti`, `AcidRain`, `Custom`

#### Classes & Structures

##### `struct win::Effects::WeatherParticleConfig`

**Enums imbriques :**
- `EmissionShape` : `Point`, `Circle`, `Rectangle`, `Line`

**Membres / champs publics (27) :**
```cpp
float minSize = 2.f;
float maxSize = 6.f;
bool sizeRandom = true;
sf::Color startColor = sf::Color::White;
sf::Color endColor = sf::Color::Transparent;
bool useRandomColor = false;
sf::Color minColor = sf::Color::White;
sf::Color maxColor = sf::Color::White;
sf::Texture* texture = nullptr;
bool useTexture = false;
std::vector<sf::Texture*> animationFrames;
float gravity = 0.f;
float windAffect = 1.f;
bool rotate = false;
float minRotationSpeed = -90.f;
float maxRotationSpeed = 90.f;
bool fadeOut = true;
bool bounce = false;
float bounceDamping = 0.5f;
float emissionRate = 100.f;
int maxParticles = 500;
float particleLifetime = 2.f;
float minLifetime = 1.f;
float maxLifetime = 3.f;
EmissionShape shape = EmissionShape::Rectangle;
sf::Vector2f shapeSize = {1920, 100};
float shapeRadius = 100.f;
```

##### `struct win::Effects::LightningConfig`

**Membres / champs publics (9) :**
```cpp
bool enabled = true;
float minInterval = 3.f;
float maxInterval = 8.f;
float flashDuration = 0.15f;
float flashIntensity = 0.8f;
bool useRandomInterval = true;
bool playThunderSound = true;
float thunderDelay = 0.5f;
std::string thunderSoundFile = "";
```

##### `struct win::Effects::WeatherSoundConfig`

**Membres / champs publics (7) :**
```cpp
bool enabled = true;
float volume = 50.f;
bool loop = true;
float fadeInDuration = 1.f;
float fadeOutDuration = 1.f;
std::string soundFile = "";
std::vector<std::string> randomSounds;
```

##### `struct win::Effects::WeatherParticle`

**Membres / champs publics (12) :**
```cpp
sf::Vector2f position;
sf::Vector2f velocity;
sf::Color color;
float size = 2.f;
float lifetime = 1.f;
float maxLifetime = 1.f;
float rotation = 0.f;
float rotationSpeed = 0.f;
sf::Texture* texture = nullptr;
int currentFrame = 0;
float frameTimer = 0.f;
bool animated = false;
```

##### `struct win::Effects::CustomWeather`

**Membres / champs publics (5) :**
```cpp
std::string name;
bool active = false;
WeatherParticleConfig config;
std::function<void(float dt, sf::Vector2u screenSize, sf::Vector2f wind, float intensity, std::vector<WeatherParticle>& particles, WeatherParticleConfig& config)> updateFunc;
std::function<void(sf::RenderWindow&, const std::vector<WeatherParticle>&, const WeatherParticleConfig&)> renderFunc;
```

##### `class win::Effects::Weather`

**Methodes publiques / signatures (43) :**
```cpp
Weather();
~Weather();
void init(unsigned int width, unsigned int height);
void setWorldCenter(const sf::Vector2f& center);
void setResolutionScale(float scale);
float getResolutionScale() const;
void setWeather(WeatherType type, float intensity = 1.f);
void clearWeather();
void transitionTo(WeatherType type, float duration, float intensity = 1.f, std::function<void()> onComplete = nullptr);
void setParticleConfig(WeatherType type, const WeatherParticleConfig& config);
WeatherParticleConfig& getParticleConfig(WeatherType type);
void loadParticleTexture(const std::string& name, const std::string& filePath);
void setWeatherTexture(WeatherType type, sf::Texture& texture);
void setWeatherAnimationFrames(WeatherType type, const std::vector<sf::Texture*>& frames);
void setIntensity(float intensity);
void setWind(const sf::Vector2f& wind);
void setFogColor(const sf::Color& color);
void setFogIntensity(float intensity);
void setMaxParticles(int max);
float getIntensity() const;
sf::Vector2f getWind() const;
WeatherType getCurrent() const;
bool isTransitioning() const;
void setLightningConfig(const LightningConfig& config);
LightningConfig& getLightningConfig();
void setLightningEnabled(bool enabled);
void setLightningInterval(float minSeconds, float maxSeconds);
void setLightningFlashDuration(float duration);
void forceLightning();
void setAudioManager(win::AudioManager& audioManager);
void setWeatherSoundNames(const std::string& rainName, const std::string& windName, const std::string& thunderName);
bool loadRainSound(const std::string& filePath);
bool loadWindSound(const std::string& filePath);
bool loadThunderSound(const std::string& filePath);
void setRainVolume(float volume);
void setWindVolume(float volume);
void setThunderVolume(float volume);
void setSoundsEnabled(bool enabled);
void addCustomWeather(const std::string& name, std::function<void(float dt, sf::Vector2u screenSize, sf::Vector2f wind, float intensity, std::vector<WeatherParticle>& particles, WeatherParticleConfig& config)> updateFunc, std::function<void(sf::RenderWindow&, const std::vector<WeatherParticle>&, const WeatherParticleConfig&)> renderFunc);
void setCustomWeather(const std::string& name, float intensity = 1.f);
void removeCustomWeather(const std::string& name);
void update(float dt);
void render(sf::RenderWindow& window);
```

## AI — Intelligence Artificielle : FSM, BT, GOAP, Formations, Pathfinder, AIManager

### Guide & Test d'apprentissage complet — AI

Le module **AI** (audite et valide de bout en bout) fournit 7 briques complementaires :
- `SensorySystem` (vision, ouie, memoire des perceptions)
- `FSM` (machine a etats finis generique)
- `BehaviorTree` (Sequence, Selector, Inverter, Repeater, Blackboard)
- `FormationSystem` (formations d'escouades)
- `GOAPPlanner` (planification par objectifs + actions avec cout et duree)
- `Pathfinder` (navigation / chemin)
- `AIManager` (orchestrateur central thread-safe)

```cpp
// Extrait valide : GOAPPlanner (buts & actions)
win::AI::GOAPPlanner planner;
win::AI::GOAPAction heal("heal", "Soigner");
heal.setCost(1.0f);
heal.duration = 0.5f;
heal.setOnComplete([](const win::AI::GOAPAction&) {
    std::cout << "Soin termine !\n";
});
planner.addAction(heal);

win::AI::GOAPGoal stayAlive("survive", "Survivre");
stayAlive.setPriority(10);
stayAlive.addTarget("healthy", true);
planner.addGoal(stayAlive); // passe par valeur/const-ref
```

### `win/AI/AIManager.hpp` (12126 octets)

```cpp
#include <win/AI/AIManager.hpp>
```
- **Namespaces** : `AI`, `win`

#### Enums

- **`win::AI::AIType`** : `enum class AIType`
  - Valeurs (6) : `BehaviorTree`, `GOAP`, `Formation`, `Simple`, `Lua`, `Custom`

#### Classes & Structures

##### `struct win::AI::AIConfig`

**Membres / champs publics (10) :**
```cpp
AIType type = AIType::BehaviorTree;
std::string name;
std::string entityId;
bool enabled = true;
float updateRate = 0.1f;
int priority = 0;
std::string goapGoalId;
std::string formationId;
std::string sensoryAgentId;
std::string luaScript;
```

**Methodes publiques / signatures (4) :**
```cpp
nlohmann::json toJson() const;
void fromJson(const nlohmann::json& j);
void toIni(CSimpleIniA& ini, const std::string& section) const;
void fromIni(CSimpleIniA& ini, const std::string& section);
```

##### `struct win::AI::AIStats`

**Membres / champs publics (8) :**
```cpp
int totalAgents = 0;
int activeAgents = 0;
int btAgents = 0;
int goapAgents = 0;
int formationAgents = 0;
float avgUpdateTime = 0.f;
float maxUpdateTime = 0.f;
std::unordered_map<std::string, int> agentTypeCount;
```

**Methodes publiques / signatures (5) :**
```cpp
void reset();
nlohmann::json toJson() const;
void fromJson(const nlohmann::json& j);
void toIni(CSimpleIniA& ini, const std::string& section) const;
void fromIni(CSimpleIniA& ini, const std::string& section);
```

##### `struct win::AI::AIInstance`

**Membres / champs publics (17) :**
```cpp
std::string id;
std::string entityId;
AIType type = AIType::BehaviorTree;
AIConfig config;
bool active = true;
bool paused = false;
float updateTimer = 0.f;
float lastUpdateTime = 0.f;
BTContext btContext;
BTNode* behaviorTree = nullptr;
std::shared_ptr<GOAPPlanner> goapPlanner;
Formation* formation = nullptr;
SensoryAgent* sensoryAgent = nullptr;
Pathfinder* pathfinder = nullptr;
std::string luaScriptName;
std::function<void(const AIInstance&)> onUpdate;
std::function<void(const AIInstance&)> onStateChange;
```

**Methodes publiques / signatures (7) :**
```cpp
AIInstance() = default;
AIInstance(const AIInstance&) = delete;
AIInstance& operator=(const AIInstance&) = delete;
AIInstance(AIInstance&&) = default;
AIInstance& operator=(AIInstance&&) = default;
nlohmann::json toJson() const;
void fromJson(const nlohmann::json& j);
```

##### `class win::AI::AIManager`

**Methodes publiques / signatures (75) :**
```cpp
AIManager();
~AIManager();
void setEntityManager(EntityManager& em);
void setEventBus(EventBus& bus);
void setTimerManager(TimerManager& tm);
void setLuaManager(LuaManager& lm);
void setPathfinder(Pathfinder& pf);
void setGlobalUpdateRate(float rate);
void setAutoUpdate(bool enable);
void setParallelUpdate(bool enable);
void setMaxAgents(int max);
GOAPPlanner& getGOAPPlanner();
FormationManager& getFormationManager();
SensorySystem& getSensorySystem();
Pathfinder& getPathfinder();
std::string addBehaviorTree(const std::string& entityId, BTNodePtr tree, const std::string& name = "");
std::string addGOAP(const std::string& entityId, const std::string& goalId = "", const std::string& name = "");
std::string addFormation(const std::string& entityId, Formation* formation, const std::string& name = "");
std::string addSimpleAI(const std::string& entityId, const std::string& name = "");
std::string addLuaAI(const std::string& entityId, const std::string& luaScript, const std::string& name = "");
std::string addCustomAI(const AIConfig& config);
void removeAI(const std::string& id);
void removeAIByEntity(const std::string& entityId);
void removeAll();
void clear();
AIInstance* getAI(const std::string& id);
AIInstance* getAIByEntity(const std::string& entityId);
std::vector<AIInstance*> getAllAI();
std::vector<AIInstance*> getAIByType(AIType type);
std::vector<AIInstance*> getActiveAI();
bool hasAI(const std::string& id) const;
bool hasAIForEntity(const std::string& entityId) const;
size_t getCount() const;
void enableAI(const std::string& id, bool enable);
void pauseAI(const std::string& id, bool pause);
void setUpdateRate(const std::string& id, float rate);
void setPriority(const std::string& id, int priority);
void syncEntityPositions();
void syncEntityPosition(const std::string& entityId);
void onEntityDestroyed(const std::string& entityId);
std::string createPatrolAI(const std::string& entityId, const std::vector<sf::Vector2f>& waypoints);
std::string createChaseAI(const std::string& entityId, const std::string& targetEntityId);
std::string createFleeAI(const std::string& entityId, const std::string& threatEntityId);
std::string createGuardAI(const std::string& entityId, const sf::Vector2f& guardPoint, float radius);
std::string createFormationAI(const std::string& entityId, const std::string& formationId);
void update(float dt);
void updateNow();
void updateSingle(const std::string& id, float dt);
bool isUpdating() const;
const AIStats& getStats() const;
void resetStats();
void onAgentAdded(std::function<void(const AIInstance&)> cb);
void onAgentRemoved(std::function<void(const AIInstance&)> cb);
void onAgentStateChanged(std::function<void(const AIInstance&)> cb);
void onError(std::function<void(const std::string&, const std::string&)> cb);
nlohmann::json toJson() const;
bool fromJson(const nlohmann::json& j);
bool saveToFile(const std::string& path);
bool loadFromFile(const std::string& path);
bool saveStatsToFile(const std::string& path);
bool loadStatsFromFile(const std::string& path);
void toIni(CSimpleIniA& ini) const;
bool fromIni(CSimpleIniA& ini);
bool saveToIniFile(const std::string& path);
bool loadFromIniFile(const std::string& path);
std::string exportToLua() const;
bool importFromLua(const std::string& luaCode);
bool saveToLuaFile(const std::string& path);
bool loadFromLuaFile(const std::string& path);
void printStats() const;
void printAgents() const;
void renderDebug(sf::RenderWindow& window);
void setDebugEnabled(bool enabled);
void reset();
void waitForPending();
```

### `win/AI/BehaviorTree.hpp` (13363 octets)

```cpp
#include <win/AI/BehaviorTree.hpp>
```
- **Namespaces** : `win`

#### Enums

- **`win::BTStatus`** : `enum class BTStatus`
  - Valeurs (3) : `Success`, `Failure`, `Running`
- **`win::ParallelPolicy`** : `enum class ParallelPolicy`
  - Valeurs (4) : `RequireAll`, `RequireOne`, `RequireNone`, `Dynamic`

#### Alias de types

- `using BTNodePtr = std::unique_ptr<BTNode>;`

#### Classes & Structures

##### `class win::Blackboard`

**Membres / champs publics (1) :**
```cpp
template<typename T> T get(const std::string& key, const T& defaultValue = T;
```

**Methodes publiques / signatures (6) :**
```cpp
template<typename T> void set(const std::string& key, const T& value);
bool has(const std::string& key) const;
void remove(const std::string& key);
void clear();
float getAge(const std::string& key) const;
bool isExpired(const std::string& key, float maxAge) const;
```

##### `struct win::BTContext`

**Membres / champs publics (4) :**
```cpp
Blackboard blackboard;
float deltaTime = 0.f;
int tickCount = 0;
std::string debugName;
```

**Methodes publiques / signatures (1) :**
```cpp
void reset();
```

##### `class win::BTNode`

**Methodes publiques / signatures (8) :**
```cpp
virtual ~BTNode() = default;
virtual BTStatus tick(BTContext& ctx) = 0;
virtual void reset();
virtual std::string getDescription() const;
const std::string& getName() const;
void setName(const std::string& n);
int getTickCount() const;
float getLastExecutionTime() const;
```

##### `class win::BTSequence` `: public BTNode`

**Methodes publiques / signatures (4) :**
```cpp
BTSequence(const std::string& name = "Sequence");
BTSequence& add(BTNodePtr child);
BTStatus tick(BTContext& ctx) override;
void reset() override;
```

##### `class win::BTSelector` `: public BTNode`

**Methodes publiques / signatures (4) :**
```cpp
BTSelector(const std::string& name = "Selector");
BTSelector& add(BTNodePtr child);
BTStatus tick(BTContext& ctx) override;
void reset() override;
```

##### `class win::BTParallel` `: public BTNode`

**Methodes publiques / signatures (4) :**
```cpp
BTParallel(ParallelPolicy policy = ParallelPolicy::RequireAll, int requiredSuccess = -1, const std::string& name = "Parallel");
BTParallel& add(BTNodePtr child);
BTStatus tick(BTContext& ctx) override;
void reset() override;
```

##### `class win::BTInverter` `: public BTNode`

**Methodes publiques / signatures (3) :**
```cpp
BTInverter(BTNodePtr child, const std::string& name = "Inverter");
BTStatus tick(BTContext& ctx) override;
void reset() override;
```

##### `class win::BTRepeater` `: public BTNode`

**Methodes publiques / signatures (3) :**
```cpp
BTRepeater(BTNodePtr child, int times = -1, const std::string& name = "Repeater");
BTStatus tick(BTContext& ctx) override;
void reset() override;
```

##### `class win::BTSucceeder` `: public BTNode`

**Methodes publiques / signatures (3) :**
```cpp
BTSucceeder(BTNodePtr child, const std::string& name = "Succeeder");
BTStatus tick(BTContext& ctx) override;
void reset() override;
```

##### `class win::BTFailer` `: public BTNode`

**Methodes publiques / signatures (3) :**
```cpp
BTFailer(BTNodePtr child, const std::string& name = "Failer");
BTStatus tick(BTContext& ctx) override;
void reset() override;
```

##### `class win::BTCooldown` `: public BTNode`

**Methodes publiques / signatures (3) :**
```cpp
BTCooldown(BTNodePtr child, float cooldown, const std::string& name = "Cooldown");
BTStatus tick(BTContext& ctx) override;
void reset() override;
```

##### `class win::BTDelay` `: public BTNode`

**Methodes publiques / signatures (3) :**
```cpp
BTDelay(BTNodePtr child, float delay, const std::string& name = "Delay");
BTStatus tick(BTContext& ctx) override;
void reset() override;
```

##### `class win::BTUntilFail` `: public BTNode`

**Methodes publiques / signatures (3) :**
```cpp
BTUntilFail(BTNodePtr child, const std::string& name = "UntilFail");
BTStatus tick(BTContext& ctx) override;
void reset() override;
```

##### `class win::BTUntilSuccess` `: public BTNode`

**Methodes publiques / signatures (3) :**
```cpp
BTUntilSuccess(BTNodePtr child, const std::string& name = "UntilSuccess");
BTStatus tick(BTContext& ctx) override;
void reset() override;
```

##### `class win::BTLimit` `: public BTNode`

**Methodes publiques / signatures (3) :**
```cpp
BTLimit(BTNodePtr child, int maxExecutions, const std::string& name = "Limit");
BTStatus tick(BTContext& ctx) override;
void reset() override;
```

##### `class win::BTService` `: public BTNode`

**Methodes publiques / signatures (4) :**
```cpp
BTService(BTNodePtr child, float interval, const std::string& name = "Service");
BTStatus tick(BTContext& ctx) override;
void reset() override;
virtual void onService(BTContext& ctx) = 0;
```

##### `class win::BTAction` `: public BTNode`

**Methodes publiques / signatures (3) :**
```cpp
using ActionFunc = std::function<BTStatus(BTContext&)>;
BTAction(const std::string& name, ActionFunc func);
BTStatus tick(BTContext& ctx) override;
```

##### `class win::BTCondition` `: public BTNode`

**Methodes publiques / signatures (3) :**
```cpp
using CondFunc = std::function<bool(BTContext&)>;
BTCondition(const std::string& name, CondFunc func);
BTStatus tick(BTContext& ctx) override;
```

##### `class win::BTWait` `: public BTNode`

**Methodes publiques / signatures (3) :**
```cpp
BTWait(float duration, const std::string& name = "Wait");
BTStatus tick(BTContext& ctx) override;
void reset() override;
```

##### `class win::BTWaitRandom` `: public BTNode`

**Methodes publiques / signatures (3) :**
```cpp
BTWaitRandom(float minDuration, float maxDuration, const std::string& name = "WaitRandom");
BTStatus tick(BTContext& ctx) override;
void reset() override;
```

##### `class win::BTLog` `: public BTNode`

**Methodes publiques / signatures (2) :**
```cpp
BTLog(const std::string& message, const std::string& name = "Log");
BTStatus tick(BTContext& ctx) override;
```

##### `class win::BTSetBlackboard` `: public BTNode`

**Methodes publiques / signatures (2) :**
```cpp
BTSetBlackboard(const std::string& key, const std::string& value, const std::string& name = "SetBlackboard");
BTStatus tick(BTContext& ctx) override;
```

##### `class win::BTCheckBlackboard` `: public BTNode`

**Methodes publiques / signatures (2) :**
```cpp
BTCheckBlackboard(const std::string& key, const std::string& expectedValue, const std::string& name = "CheckBlackboard");
BTStatus tick(BTContext& ctx) override;
```

##### `class win::BehaviorTree`

**Methodes publiques / signatures (7) :**
```cpp
void setRoot(BTNodePtr root);
BTStatus tick(float dt);
BTStatus tick(BTContext& ctx);
void reset();
bool isReady() const;
Blackboard& getBlackboard();
BTContext& getContext();
```

##### `class win::BTBuilder`

**Methodes publiques / signatures (21) :**
```cpp
BTBuilder& sequence(const std::string& name = "Sequence");
BTBuilder& selector(const std::string& name = "Selector");
BTBuilder& parallel(ParallelPolicy policy = ParallelPolicy::RequireAll, int requiredSuccess = -1, const std::string& name = "Parallel");
BTBuilder& inverter(const std::string& name = "Inverter");
BTBuilder& repeater(int times = -1, const std::string& name = "Repeater");
BTBuilder& succeeder(const std::string& name = "Succeeder");
BTBuilder& failer(const std::string& name = "Failer");
BTBuilder& cooldown(float seconds, const std::string& name = "Cooldown");
BTBuilder& delay(float seconds, const std::string& name = "Delay");
BTBuilder& untilFail(const std::string& name = "UntilFail");
BTBuilder& untilSuccess(const std::string& name = "UntilSuccess");
BTBuilder& limit(int maxExecutions, const std::string& name = "Limit");
BTBuilder& end();
BTBuilder& action(const std::string& name, BTAction::ActionFunc func);
BTBuilder& condition(const std::string& name, BTCondition::CondFunc func);
BTBuilder& wait(float duration);
BTBuilder& waitRandom(float minDuration, float maxDuration);
BTBuilder& log(const std::string& message);
BTBuilder& setBlackboard(const std::string& key, const std::string& value);
BTBuilder& checkBlackboard(const std::string& key, const std::string& expectedValue);
BTNodePtr build();
```

### `win/AI/FSM.hpp` (18183 octets)

```cpp
#include <win/AI/FSM.hpp>
```
- **Namespaces** : `win`

#### Enums

- **`win::TransitionType`** : `enum class TransitionType`
  - Valeurs (5) : `Immediate`, `Delayed`, `Conditional`, `TimedOut`, `OnEvent`

#### Classes & Structures

##### `struct win::Transition`

**Membres / champs publics (7) :**
```cpp
std::string targetState;
TransitionType type = TransitionType::Immediate;
float delay = 0.f;
std::function<bool()> condition;
float timeout = 0.f;
std::string eventName;
std::function<void()> action;
```

##### `struct win::State`

**Membres / champs publics (12) :**
```cpp
std::function<void()> onEnter;
std::function<void(float)> onUpdate;
std::function<void()> onExit;
std::function<void(const std::string&)> onEvent;
std::vector<Transition> transitions;
std::unique_ptr<class FSM> subFSM;
float timeout = 0.f;
std::string timeoutTarget;
std::unordered_map<std::string, std::any> data;
int enterCount = 0;
int exitCount = 0;
float timeInState = 0.f;
```

**Methodes publiques / signatures (3) :**
```cpp
State() = default;
State(State&&) = default;
State& operator=(State&&) = default;
```

##### `class win::FSM`

**Membres / champs publics (1) :**
```cpp
template<typename T> T getData(const std::string& stateName, const std::string& key, const T& defaultValue = T;
```

**Methodes publiques / signatures (45) :**
```cpp
FSM() = default;
FSM(const FSM&) = delete;
FSM& operator=(const FSM&) = delete;
FSM(FSM&&) = default;
FSM& operator=(FSM&&) = default;
void addState(const std::string& name, std::function<void()> onEnter = nullptr, std::function<void(float)> onUpdate = nullptr, std::function<void()> onExit = nullptr);
void addTimedState(const std::string& name, float timeout, const std::string& nextState, std::function<void()> onEnter = nullptr, std::function<void(float)> onUpdate = nullptr, std::function<void()> onExit = nullptr);
void addHierarchicalState(const std::string& name, std::unique_ptr<FSM> subFSM, std::function<void()> onEnter = nullptr, std::function<void(float)> onUpdate = nullptr, std::function<void()> onExit = nullptr);
void addTransition(const std::string& fromState, const std::string& toState, std::function<void()> action = nullptr);
void addConditionalTransition(const std::string& fromState, const std::string& toState, std::function<bool()> condition, std::function<void()> action = nullptr);
void addDelayedTransition(const std::string& fromState, const std::string& toState, float delay, std::function<void()> action = nullptr);
void addEventTransition(const std::string& fromState, const std::string& toState, const std::string& eventName, std::function<void()> action = nullptr);
void addTimeoutTransition(const std::string& fromState, const std::string& toState, float timeout, std::function<void()> action = nullptr);
void addGlobalTransition(const std::string& toState, std::function<bool()> condition, std::function<void()> action = nullptr);
void setState(const std::string& name, bool saveHistory = true);
void setStateDelayed(const std::string& name, float delay);
FSM* getSubFSM(const std::string& stateName);
std::string getFullStatePath() const;
void sendEvent(const std::string& eventName);
void sendEventNow(const std::string& eventName);
void update(float dt);
template<typename T> void setData(const std::string& stateName, const std::string& key, const T& value);
void addToHistory(const std::string& state);
bool goBack();
void setDeepHistory(const std::string& state, const std::string& subState);
std::string getDeepHistory(const std::string& state) const;
void clearHistory();
void onStateChange(std::function<void(const std::string&, const std::string&)> callback);
void onStateUpdate(std::function<void(const std::string&, float)> callback);
void onTransition(std::function<void(const std::string&, const std::string&)> callback);
void onGuard(std::function<bool(const std::string&, const std::string&)> callback);
void reset();
void setLogTransitions(bool enable);
void setMaxHistorySize(int size);
void setAutoResetTimer(bool autoReset);
float getTimeInState() const;
float getTimeInState(const std::string& stateName) const;
int getEnterCount(const std::string& stateName) const;
const std::string& getCurrent() const;
const std::string& getPrevious() const;
bool is(const std::string& name) const;
bool hasState(const std::string& name) const;
std::vector<std::string> getStates() const;
std::vector<std::string> getHistory() const;
void printStateInfo() const;
```

### `win/AI/FormationSystem.hpp` (11502 octets)

```cpp
#include <win/AI/FormationSystem.hpp>
```
- **Namespaces** : `AI`, `win`

#### Enums

- **`win::AI::FormationType`** : `enum class FormationType`
  - Valeurs (10) : `Line`, `Column`, `Square`, `Circle`, `Wedge`, `Arrow`, `ShieldWall`, `Scatter`, `Flanking`, `Custom`
- **`win::AI::FormationRole`** : `enum class FormationRole`
  - Valeurs (8) : `Leader`, `Tank`, `Damage`, `Healer`, `Flanker`, `Ranger`, `Support`, `Custom`

#### Classes & Structures

##### `struct win::AI::FormationSlot`

**Membres / champs publics (5) :**
```cpp
sf::Vector2f offset;
FormationRole role = FormationRole::Damage;
std::string entityId;
bool occupied = false;
int priority = 0;
```

**Methodes publiques / signatures (2) :**
```cpp
FormationSlot() = default;
FormationSlot(const sf::Vector2f& off, FormationRole r = FormationRole::Damage, int prio = 0) : offset(off), role(r), occupied(false), priority(prio);
```

##### `struct win::AI::FormationConfig`

**Membres / champs publics (13) :**
```cpp
FormationType type = FormationType::Line;
float spacing = 50.f;
float leaderOffset = 0.f;
bool rotateWithLeader = true;
bool autoAssignRoles = true;
float maxDistance = 200.f;
float circleRadius = 100.f;
float wedgeAngle = 45.f;
int columns = 2;
float moveSpeed = 150.f;
float rotationSpeed = 180.f;
float formationUpdateRate = 0.2f;
std::function<sf::Vector2f(int index, int total, const FormationConfig&)> customPosition;
```

##### `struct win::AI::FormationMember`

**Membres / champs publics (6) :**
```cpp
Entity* entity = nullptr;
sf::Vector2f targetPosition;
sf::Vector2f currentPosition;
bool moving = false;
float arrivalTime = 0.f;
int slotIndex = -1;
```

##### `class win::AI::Formation`

**Membres / champs publics (1) :**
```cpp
Formation(const std::string& id, Entity* leader, const FormationConfig& config =;
```

**Methodes publiques / signatures (25) :**
```cpp
~Formation();
bool addMember(Entity* entity, FormationRole role = FormationRole::Damage);
bool removeMember(Entity* entity);
bool hasMember(Entity* entity) const;
void clearMembers();
size_t getMemberCount() const;
const std::unordered_map<Entity*, FormationMember>& getMembersMap() const;
const std::vector<Entity*>& getMembers() const;
void setConfig(const FormationConfig& config);
const FormationConfig& getConfig() const;
void setType(FormationType type);
void setSpacing(float spacing);
void setRotation(float rotation);
void setActive(bool active);
const std::string& getId() const;
Entity* getLeader() const;
sf::Vector2f getCenter() const;
float getRotation() const;
bool isActive() const;
void setOnFormationChanged(std::function<void(Formation&)> cb);
void setOnMemberMoved(std::function<void(Entity*, const sf::Vector2f&)> cb);
void update(float dt);
void updateFormation();
void moveTo(const sf::Vector2f& target, float speed = -1.f);
void rotateTo(float angle, float speed = -1.f);
```

##### `class win::AI::FormationManager`

**Membres / champs publics (1) :**
```cpp
Formation* createFormation(const std::string& id, Entity* leader, const FormationConfig& config =;
```

**Methodes publiques / signatures (41) :**
```cpp
FormationManager();
~FormationManager();
void setEntityManager(EntityManager& manager);
void setPathfinder(Pathfinder& pathfinder);
void setTimerManager(TimerManager& timer);
void setEventBus(EventBus& bus);
void destroyFormation(const std::string& id);
void destroyFormation(Formation* formation);
Formation* getFormation(const std::string& id);
Formation* getFormationByEntity(Entity* entity);
bool hasFormation(const std::string& id) const;
void clear();
bool addToFormation(const std::string& formationId, Entity* entity, FormationRole role = FormationRole::Damage);
bool addToFormation(Formation* formation, Entity* entity, FormationRole role = FormationRole::Damage);
bool removeFromFormation(Entity* entity);
bool isInFormation(Entity* entity) const;
Formation* getFormationOf(Entity* entity);
Formation* createLine(const std::string& id, Entity* leader, float spacing = 50.f);
Formation* createColumn(const std::string& id, Entity* leader, float spacing = 50.f);
Formation* createSquare(const std::string& id, Entity* leader, float spacing = 50.f);
Formation* createCircle(const std::string& id, Entity* leader, float radius = 100.f);
Formation* createWedge(const std::string& id, Entity* leader, float spacing = 50.f, float angle = 45.f);
Formation* createShieldWall(const std::string& id, Entity* leader, float spacing = 40.f);
void moveFormation(const std::string& id, const sf::Vector2f& target, float speed = -1.f);
void moveFormation(Formation* formation, const sf::Vector2f& target, float speed = -1.f);
void rotateFormation(const std::string& id, float angle, float speed = -1.f);
void stopFormation(const std::string& id);
void stopAll();
void setAutoFormation(bool enable, float radius = 300.f);
void setGlobalUpdateRate(float rate);
FormationConfig getPreset(FormationType type) const;
void setPreset(FormationType type, const FormationConfig& config);
void update(float dt);
void renderDebug(sf::RenderWindow& window);
void setOnFormationCreated(std::function<void(Formation&)> cb);
void setOnFormationDestroyed(std::function<void(Formation&)> cb);
void setOnMemberJoined(std::function<void(Entity*, Formation&)> cb);
void setOnMemberLeft(std::function<void(Entity*, Formation&)> cb);
size_t getFormationCount() const;
size_t getTotalMembers() const;
void printStats() const;
```

### `win/AI/GOAPPlanner.hpp` (26277 octets)

```cpp
#include <win/AI/GOAPPlanner.hpp>
```
- **Namespaces** : `AI`, `win`

#### Enums

- **`win::AI::GOAPActionType`** : `enum class GOAPActionType`
  - Valeurs (5) : `Atomic`, `Composite`, `Conditional`, `Parallel`, `Loop`
- **`win::AI::GOAPActionStatus`** : `enum class GOAPActionStatus`
  - Valeurs (5) : `Pending`, `Running`, `Success`, `Failure`, `Aborted`

#### Alias de types

- `using GOAPActionPtr = std::shared_ptr<GOAPAction>;`
- `using GOAPGoalPtr = std::shared_ptr<GOAPGoal>;`

#### Classes & Structures

##### `struct win::AI::WorldState`

**Membres / champs publics (5) :**
```cpp
std::unordered_map<std::string, bool> bools;
std::unordered_map<std::string, float> floats;
std::unordered_map<std::string, int> ints;
uint32_t version = 0;
struct Diff { ... };
```

**Methodes publiques / signatures (17) :**
```cpp
void set(const std::string& key, bool value);
void set(const std::string& key, float value);
void set(const std::string& key, int value);
bool getBool(const std::string& key, bool def = false) const;
float getFloat(const std::string& key, float def = 0.f) const;
int getInt(const std::string& key, int def = 0) const;
bool has(const std::string& key) const;
void remove(const std::string& key);
void clear();
void fromBlackboard(Blackboard& bb);
void toBlackboard(Blackboard& bb) const;
Diff diff(const WorldState& other) const;
void applyDiff(const Diff& diff);
nlohmann::json toJson() const;
void fromJson(const nlohmann::json& j);
bool operator==(const WorldState& other) const;
size_t hash() const;
```

##### `struct win::AI::GOAPAction`

**Membres / champs publics (42) :**
```cpp
std::string id;
std::string name;
std::string category;
GOAPActionType actionType = GOAPActionType::Atomic;
float baseCost = 1.f;
float currentCost = 1.f;
std::function<float(const WorldState&)> dynamicCostFunc;
std::function<float(const WorldState&)> costModifierFunc;
float duration = 0.f;
int priorityValue = 0;
bool isInterruptible = true;
bool isConcurrent = false;
WorldState preconditions;
WorldState effects;
WorldState negativePreconditions;
struct ProbabilisticEffect { ... };
std::vector<ProbabilisticEffect> probabilisticEffects;
struct ConditionalEffect { ... };
std::vector<ConditionalEffect> conditionalEffects;
std::function<bool(const WorldState&)> validatorFunc;
std::function<void()> startCallback;
std::function<void(float)> updateCallback;
std::function<void(GOAPActionStatus)> completeCallback;
std::function<void()> abortCallback;
std::function<void(const WorldState&, WorldState&)> customEffectFunc;
std::function<bool()> interruptCondition;
std::vector<GOAPActionPtr> subActions;
std::function<void(std::vector<GOAPActionPtr>&)> subActionGenerator;
size_t currentSubActionIdx = 0;
std::unique_ptr<BTNode> behaviorTree;
int executionCount = 0;
int successCount = 0;
float avgExecutionTime = 0.f;
float lastExecutionDuration = 0.f;
std::chrono::steady_clock::time_point lastExecTime;
std::chrono::steady_clock::time_point startExecTime;
GOAPActionStatus currentStatus = GOAPActionStatus::Pending;
float elapsedTime = 0.f;
float pauseTime = 0.f;
bool isPaused = false;
struct ValidationRule { ... };
std::vector<ValidationRule> validationRules;
```

**Methodes publiques / signatures (46) :**
```cpp
GOAPAction() = default;
GOAPAction(const std::string& i, const std::string& n) : id(i), name(n);
GOAPAction(const GOAPAction&) = delete;
GOAPAction& operator=(const GOAPAction&) = delete;
GOAPAction(GOAPAction&&) = default;
GOAPAction& operator=(GOAPAction&&) = default;
bool checkPreconditions(const WorldState& state) const;
void applyEffects(WorldState& state) const;
void applyConditionalEffects(WorldState& state) const;
void applyProbabilisticEffects(WorldState& state, float randomValue) const;
float getCost(const WorldState& state);
float getSuccessRate() const;
bool validate(const WorldState& state, std::string& error) const;
void reset();
void recordExecution(bool success, float duration);
void pause();
void resume();
GOAPAction& setCategory(const std::string& cat);
GOAPAction& setType(GOAPActionType t);
GOAPAction& setCost(float c);
GOAPAction& setDynamicCost(std::function<float(const WorldState&)> cb);
GOAPAction& setCostModifier(std::function<float(const WorldState&)> cb);
GOAPAction& setDuration(float d);
GOAPAction& setPriority(int p);
GOAPAction& setInterruptible(bool i);
GOAPAction& setConcurrent(bool c);
GOAPAction& addPrecondition(const std::string& key, bool value);
GOAPAction& addPrecondition(const std::string& key, float value);
GOAPAction& addPrecondition(const std::string& key, int value);
GOAPAction& addNegativePrecondition(const std::string& key, bool value);
GOAPAction& addEffect(const std::string& key, bool value);
GOAPAction& addEffect(const std::string& key, float value);
GOAPAction& addEffect(const std::string& key, int value);
GOAPAction& addProbabilisticEffect(const WorldState& effect, float probability);
GOAPAction& addConditionalEffect(std::function<bool(const WorldState&)> condition, const WorldState& effect);
GOAPAction& addSubAction(GOAPActionPtr action);
GOAPAction& setSubActionGenerator(std::function<void(std::vector<GOAPActionPtr>&)> gen);
GOAPAction& addValidationRule(const std::string& desc, std::function<bool(const WorldState&)> check, const std::string& error = "");
GOAPAction& setValidator(std::function<bool(const WorldState&)> cb);
GOAPAction& setOnStart(std::function<void()> cb);
GOAPAction& setOnUpdate(std::function<void(float)> cb);
GOAPAction& setOnComplete(std::function<void(GOAPActionStatus)> cb);
GOAPAction& setOnAbort(std::function<void()> cb);
GOAPAction& setCustomEffect(std::function<void(const WorldState&, WorldState&)> cb);
GOAPAction& setInterruptCondition(std::function<bool()> cb);
GOAPAction& setBehavior(BTNodePtr bt);
```

##### `struct win::AI::GOAPGoal`

**Enums imbriques :**
- `Composition` : `And`, `Or`, `Sequential`, `Weighted`, `AllOf`, `AnyOf`

**Membres / champs publics (29) :**
```cpp
std::string id;
std::string name;
std::string category;
int priorityValue = 0;
float desirabilityValue = 1.f;
float urgencyValue = 0.f;
float urgencyDecayValue = 0.1f;
float lastActivationTime = 0.f;
mutable float lastScore = 0.f;
WorldState targetState;
WorldState activationConditions;
WorldState deactivationConditions;
Composition compositionType = Composition::And;
std::vector<GOAPGoalPtr> subGoals;
std::vector<float> subGoalWeights;
std::function<float(const WorldState&)> compositionScoreFunc;
std::function<bool(const WorldState&)> activationFunc;
std::function<float(const WorldState&)> desirabilityFunc;
std::function<float(const WorldState&)> urgencyFunc;
std::function<void()> activateCallback;
std::function<void()> deactivateCallback;
std::function<void()> completeCallback;
std::function<void(float)> progressCallback;
std::function<void(float, float)> scoreCallback;
int activationCount = 0;
int completionCount = 0;
float totalSatisfactionTime = 0.f;
float totalActiveTime = 0.f;
std::chrono::steady_clock::time_point activatedAt;
```

**Methodes publiques / signatures (30) :**
```cpp
GOAPGoal() = default;
GOAPGoal(const std::string& i, const std::string& n) : id(i), name(n);
bool isActive(const WorldState& state) const;
bool isSatisfied(const WorldState& state) const;
bool shouldDeactivate(const WorldState& state) const;
float getScore(const WorldState& state, float globalTime) const;
float getProgress(const WorldState& state) const;
float getSatisfaction() const;
void recordActivation();
void recordDeactivation();
GOAPGoal& setCategory(const std::string& cat);
GOAPGoal& setPriority(int p);
GOAPGoal& setDesirability(float d);
GOAPGoal& setUrgency(float u, float decay = 0.1f);
GOAPGoal& addTarget(const std::string& key, bool value);
GOAPGoal& addTarget(const std::string& key, float value);
GOAPGoal& addTarget(const std::string& key, int value);
GOAPGoal& addActivation(const std::string& key, bool value);
GOAPGoal& addDeactivation(const std::string& key, bool value);
GOAPGoal& setComposition(Composition comp);
GOAPGoal& setCompositionScoreFunc(std::function<float(const WorldState&)> cb);
GOAPGoal& setActivation(std::function<bool(const WorldState&)> cb);
GOAPGoal& setDesirabilityFunc(std::function<float(const WorldState&)> cb);
GOAPGoal& setUrgencyFunc(std::function<float(const WorldState&)> cb);
GOAPGoal& setOnActivate(std::function<void()> cb);
GOAPGoal& setOnDeactivate(std::function<void()> cb);
GOAPGoal& setOnComplete(std::function<void()> cb);
GOAPGoal& setOnProgress(std::function<void(float)> cb);
GOAPGoal& setOnScore(std::function<void(float, float)> cb);
GOAPGoal& addSubGoal(GOAPGoalPtr goal, float weight = 1.f);
```

##### `struct win::AI::GOAPStats`

**Membres / champs publics (16) :**
```cpp
int plansGenerated = 0;
int plansExecuted = 0;
int plansFailed = 0;
int plansCached = 0;
int actionsExecuted = 0;
float avgPlanningTime = 0.f;
float avgActionTime = 0.f;
float maxPlanningTime = 0.f;
float minPlanningTime = 0.f;
size_t maxPlanDepth = 0;
float avgPlanDepth = 0;
std::unordered_map<std::string, int> actionUsage;
std::unordered_map<std::string, int> actionSuccess;
std::unordered_map<std::string, int> actionFailure;
std::unordered_map<std::string, int> goalActivation;
std::unordered_map<std::string, int> goalCompletion;
```

**Methodes publiques / signatures (6) :**
```cpp
void recordAction(const std::string& actionId, bool success);
void recordGoal(const std::string& goalId, bool activated, bool completed);
void recordPlan(size_t depth, float planningTime);
void reset();
nlohmann::json toJson() const;
void fromJson(const nlohmann::json& j);
```

##### `struct win::AI::CachedPlan`

**Membres / champs publics (6) :**
```cpp
std::vector<GOAPActionPtr> plan;
WorldState state;
std::string goalId;
float timestamp = 0.f;
int useCount = 0;
float avgSuccessRate = 1.f;
```

##### `struct win::AI::GOAPPlannerOptions`

**Membres / champs publics (10) :**
```cpp
int maxPlanDepth = 50;
float maxPlanningTime = 1.f;
float replanInterval = 0.5f;
float cacheDuration = 5.f;
bool useLearning = true;
bool useCache = true;
bool useParallelPlanning = false;
float heuristicWeight = 0.5f;
int maxCachedPlans = 100;
bool debugMode = false;
```

##### `class win::AI::GOAPPlanner`

**Methodes publiques / signatures (96) :**
```cpp
GOAPPlanner();
~GOAPPlanner();
void setEventBus(EventBus& bus);
void setTimerManager(TimerManager& timer);
void setBlackboard(Blackboard& bb);
void setEntity(Entity& entity);
void setOptions(const GOAPPlannerOptions& options);
GOAPPlannerOptions& getOptions();
void enableLearning(bool enable);
void enableCache(bool enable);
void setCacheDuration(float seconds);
void setMaxPlanDepth(int depth);
void setReplanInterval(float interval);
void addAction(GOAPActionPtr action);
void addAction(const GOAPAction& action);
void removeAction(const std::string& id);
GOAPActionPtr getAction(const std::string& id);
bool hasAction(const std::string& id) const;
void clearActions();
size_t getActionCount() const;
GOAPActionPtr createAction(const std::string& id, const std::string& name);
GOAPActionPtr createCustomAction(const std::string& id, const std::string& name, std::function<void()> customBehavior);
GOAPActionPtr createCompositeAction(const std::string& id, const std::string& name, const std::vector<GOAPActionPtr>& subActions);
GOAPActionPtr createLoopAction(const std::string& id, const std::string& name, GOAPActionPtr action, int maxLoops = -1);
GOAPActionPtr createParallelAction(const std::string& id, const std::string& name, const std::vector<GOAPActionPtr>& subActions);
void addGoal(const GOAPGoal& goal);
void addGoal(const std::string& id, const std::string& name, int priority = 0);
void removeGoal(const std::string& id);
GOAPGoal* getGoal(const std::string& id);
bool hasGoal(const std::string& id) const;
void clearGoals();
size_t getGoalCount() const;
GOAPGoal createGoal(const std::string& id, const std::string& name, int priority = 0);
GOAPGoal createCompositeGoal(const std::string& id, const std::string& name, GOAPGoal::Composition comp, const std::vector<GOAPGoalPtr>& subGoals);
void setBool(const std::string& key, bool value);
void setFloat(const std::string& key, float value);
void setInt(const std::string& key, int value);
bool getBool(const std::string& key, bool def = false) const;
float getFloat(const std::string& key, float def = 0.f) const;
int getInt(const std::string& key, int def = 0) const;
void setState(const WorldState& state);
const WorldState& getState() const;
void syncWithBlackboard();
void syncToBlackboard();
bool plan();
bool planForGoal(const std::string& goalId);
std::future<std::optional<std::vector<GOAPActionPtr>>> planAsync();
std::future<std::optional<std::vector<GOAPActionPtr>>> planForGoalAsync(const std::string& goalId);
void replan();
void stop();
void cancelPlanning();
void update(float dt);
void executePlan();
void skipCurrentAction();
void pause();
void resume();
void abort();
bool isExecuting() const;
bool isPlanning() const;
bool isPaused() const;
bool hasPlan() const;
bool hasActiveGoal() const;
GOAPGoal* getCurrentGoal();
const std::vector<GOAPActionPtr>& getCurrentPlan() const;
size_t getCurrentActionIndex() const;
float getPlanProgress() const;
std::string getCurrentActionName() const;
GOAPActionPtr getCurrentAction();
const GOAPStats& getStats() const;
void resetStats();
void onGoalChanged(std::function<void(const std::string&)> cb);
void onPlanFound(std::function<void(const std::vector<GOAPActionPtr>&)> cb);
void onPlanFailed(std::function<void()> cb);
void onActionStart(std::function<void(const GOAPActionPtr&)> cb);
void onActionComplete(std::function<void(const GOAPActionPtr&, GOAPActionStatus)> cb);
void onPlanProgress(std::function<void(float)> cb);
void onStateChanged(std::function<void(const WorldState&, const WorldState&)> cb);
nlohmann::json toJson() const;
bool fromJson(const nlohmann::json& j);
bool saveToFile(const std::string& path);
bool loadFromFile(const std::string& path);
bool saveStatsToFile(const std::string& path);
bool loadStatsFromFile(const std::string& path);
std::string exportPlanToString() const;
void printState() const;
void printPlan() const;
void printStats() const;
void printActions() const;
void printGoals() const;
void dumpCache() const;
void visualizePlan(std::ostream& os) const;
void exportPlanToDot(const std::string& filename) const;
void reset();
void clearCache();
void warmupCache(int iterations = 10);
void profile();
```

##### `class win::AI::GOAPActionBuilder`

**Methodes publiques / signatures (26) :**
```cpp
GOAPActionBuilder(const std::string& id, const std::string& name);
GOAPActionBuilder& cost(float c);
GOAPActionBuilder& duration(float d);
GOAPActionBuilder& priority(int p);
GOAPActionBuilder& category(const std::string& cat);
GOAPActionBuilder& type(GOAPActionType t);
GOAPActionBuilder& interruptible(bool i);
GOAPActionBuilder& concurrent(bool c);
GOAPActionBuilder& addPrecondition(const std::string& key, bool value);
GOAPActionBuilder& addPrecondition(const std::string& key, float value);
GOAPActionBuilder& addPrecondition(const std::string& key, int value);
GOAPActionBuilder& addNegativePrecondition(const std::string& key, bool value);
GOAPActionBuilder& addEffect(const std::string& key, bool value);
GOAPActionBuilder& addEffect(const std::string& key, float value);
GOAPActionBuilder& addEffect(const std::string& key, int value);
GOAPActionBuilder& addProbabilisticEffect(const WorldState& effect, float probability);
GOAPActionBuilder& addConditionalEffect(std::function<bool(const WorldState&)> cond, const WorldState& effect);
GOAPActionBuilder& addSubAction(GOAPActionPtr action);
GOAPActionBuilder& setSubActionGenerator(std::function<void(std::vector<GOAPActionPtr>&)> gen);
GOAPActionBuilder& onStart(std::function<void()> cb);
GOAPActionBuilder& onUpdate(std::function<void(float)> cb);
GOAPActionBuilder& onComplete(std::function<void(GOAPActionStatus)> cb);
GOAPActionBuilder& onAbort(std::function<void()> cb);
GOAPActionBuilder& setBehavior(BTNodePtr bt);
GOAPActionBuilder& setValidator(std::function<bool(const WorldState&)> cb);
GOAPActionPtr build();
```

##### `class win::AI::GOAPGoalBuilder`

**Methodes publiques / signatures (17) :**
```cpp
GOAPGoalBuilder(const std::string& id, const std::string& name);
GOAPGoalBuilder& priority(int p);
GOAPGoalBuilder& desirability(float d);
GOAPGoalBuilder& urgency(float u, float decay = 0.1f);
GOAPGoalBuilder& category(const std::string& cat);
GOAPGoalBuilder& addTarget(const std::string& key, bool value);
GOAPGoalBuilder& addTarget(const std::string& key, float value);
GOAPGoalBuilder& addTarget(const std::string& key, int value);
GOAPGoalBuilder& addActivation(const std::string& key, bool value);
GOAPGoalBuilder& addDeactivation(const std::string& key, bool value);
GOAPGoalBuilder& setComposition(GOAPGoal::Composition comp);
GOAPGoalBuilder& addSubGoal(GOAPGoalPtr goal, float weight = 1.f);
GOAPGoalBuilder& onActivate(std::function<void()> cb);
GOAPGoalBuilder& onDeactivate(std::function<void()> cb);
GOAPGoalBuilder& onComplete(std::function<void()> cb);
GOAPGoalBuilder& onProgress(std::function<void(float)> cb);
GOAPGoal build();
```

### `win/AI/Pathfinder.hpp` (4825 octets)

```cpp
#include <win/AI/Pathfinder.hpp>
```
- **Namespaces** : `win`

#### Enums

- **`win::FilterType`** : `enum class FilterType`
  - Valeurs (4) : `Default`, `Walkable`, `AvoidEnemies`, `PreferGround`

#### Classes & Structures

##### `struct win::NavMeshConfig`

**Membres / champs publics (16) :**
```cpp
float cellSize = 0.3f;
float cellHeight = 0.2f;
float agentHeight = 2.0f;
float agentRadius = 0.6f;
float agentMaxClimb = 0.9f;
float agentMaxSlope = 45.0f;
float walkableHeight = 2.0f;
float walkableRadius = 0.6f;
float walkableClimb = 0.9f;
float maxEdgeLen = 12.0f;
float maxSimplificationError = 1.3f;
int minRegionArea = 8;
int mergeRegionArea = 20;
int maxVertsPerPoly = 6;
float detailSampleDist = 6.0f;
float detailSampleMaxError = 1.0f;
```

##### `struct win::PathResult`

**Membres / champs publics (6) :**
```cpp
std::vector<sf::Vector2f> points;
std::vector<sf::Vector3f> points3D;
float totalDistance = 0.f;
float totalCost = 0.f;
bool success = false;
std::string error;
```

##### `class win::Pathfinder`

**Membres / champs publics (2) :**
```cpp
struct RaycastHit { ... };
struct DynamicObstacle { ... };
```

**Methodes publiques / signatures (26) :**
```cpp
Pathfinder();
~Pathfinder();
bool init(const NavMeshConfig& config = NavMeshConfig());
void setOffset(const sf::Vector2f& offset);
void setFilter(FilterType type);
bool buildFromGeometry(const std::vector<sf::Vector3f>& vertices, const std::vector<int>& triangles);
bool buildFromMap(const class MapLoader& map);
bool buildFromMaps(const std::vector<const class MapLoader*>& maps);
PathResult findPath(const sf::Vector2f& start, const sf::Vector2f& end);
PathResult findPath3D(const sf::Vector3f& start, const sf::Vector3f& end);
RaycastHit raycast(const sf::Vector2f& start, const sf::Vector2f& end);
RaycastHit raycast3D(const sf::Vector3f& start, const sf::Vector3f& end);
sf::Vector2f findNearestPoint(const sf::Vector2f& point);
sf::Vector3f findNearestPoint3D(const sf::Vector3f& point);
bool isWalkable(const sf::Vector2f& point);
float getHeightAt(const sf::Vector2f& point);
void addObstacle(const DynamicObstacle& obstacle);
void removeObstacle(const std::string& name);
void clearObstacles();
void updateObstacles(float dt);
void renderDebug(sf::RenderWindow& window);
void setDebugEnabled(bool enabled);
void setDebugColor(const sf::Color& color);
bool isValid() const;
float getAgentRadius() const;
float getAgentHeight() const;
```

### `win/AI/SensorySystem.hpp` (19039 octets)

```cpp
#include <win/AI/SensorySystem.hpp>
```
- **Namespaces** : `AI`, `Physics`, `win`

#### Enums

- **`win::AI::SenseShape`** : `enum class SenseShape`
  - Valeurs (4) : `Cone`, `Circle`, `Box`, `Ellipse`
- **`win::AI::TurnMode`** : `enum class TurnMode`
  - Valeurs (3) : `Direct`, `ViaBottom`, `ViaTop`
- **`win::AI::SenseType`** : `enum class SenseType`
  - Valeurs (10) : `Vision`, `Hearing`, `Smell`, `Touch`, `Pain`, `Hunger`, `Thirst`, `Fatigue`, `Danger`, `Custom`
- **`win::AI::PerceptionLevel`** : `enum class PerceptionLevel`
  - Valeurs (6) : `None`, `Faint`, `Low`, `Medium`, `High`, `Full`

#### Classes & Structures

##### `struct win::AI::LastKnownPoint`

**Membres / champs publics (3) :**
```cpp
sf::Vector2f position{0.f, 0.f};
SenseType type = SenseType::Vision;
float life = 4.5f;
```

##### `struct win::AI::Stimulus`

**Membres / champs publics (12) :**
```cpp
std::string id;
std::string sourceId;
SenseType type = SenseType::Custom;
sf::Vector2f position;
float intensity = 1.f;
float radius = 100.f;
float lifetime = 1.f;
float age = 0.f;
bool active = true;
std::vector<std::string> tags;
std::unordered_map<std::string, float> properties;
std::function<void(Stimulus&)> onExpire;
```

**Methodes publiques / signatures (6) :**
```cpp
Stimulus() = default;
Stimulus(const std::string& i, SenseType t, const sf::Vector2f& pos) : id(i), type(t), position(pos);
bool isExpired() const;
float getIntensityAt(float distance) const;
nlohmann::json toJson() const;
static Stimulus fromJson(const nlohmann::json& j);
```

##### `struct win::AI::Perception`

**Membres / champs publics (13) :**
```cpp
std::string stimulusId;
std::string sourceId;
SenseType type;
sf::Vector2f position;
float intensity = 0.f;
float confidence = 1.f;
PerceptionLevel level = PerceptionLevel::None;
float timestamp = 0.f;
float memoryDuration = 5.f;
float memoryAge = 0.f;
bool isImportant = false;
std::vector<std::string> tags;
std::unordered_map<std::string, float> properties;
```

**Methodes publiques / signatures (4) :**
```cpp
bool isForgotten() const;
std::string toString() const;
nlohmann::json toJson() const;
void fromJson(const nlohmann::json& j);
```

##### `struct win::AI::SenseConfig`

**Membres / champs publics (15) :**
```cpp
bool enabled = true;
bool dualDirection = false;
SenseShape shape = SenseShape::Cone;
float range = 100.f;
float shapeWidth = 140.f;
float angle = 360.f;
float intensityThreshold = 0.1f;
float updateRate = 0.1f;
float memoryDuration = 5.f;
bool useLineOfSight = true;
float occlusionPenalty = 0.5f;
float distanceFalloff = 1.f;
std::vector<std::string> acceptedTags;
std::vector<std::string> ignoredTags;
std::function<float(const sf::Vector2f&, const sf::Vector2f&)> intensityModifier;
```

**Methodes publiques / signatures (2) :**
```cpp
nlohmann::json toJson() const;
void fromJson(const nlohmann::json& j);
```

##### `class win::AI::SensoryAgent`

**Methodes publiques / signatures (42) :**
```cpp
SensoryAgent(const std::string& id);
SensoryAgent(const std::string& id, const std::string& entityId);
const std::string& getId() const;
const std::string& getEntityId() const;
void setPosition(const sf::Vector2f& pos);
void setRotation(float rot);
sf::Vector2f getPosition() const;
float getRotation() const;
void rotateToward(float targetAngleDeg, float maxDeltaDeg, TurnMode mode = TurnMode::ViaBottom);
void setActive(bool active);
bool isActive() const;
void setSenseConfig(SenseType type, const SenseConfig& config);
SenseConfig& getSenseConfig(SenseType type);
bool isSenseEnabled(SenseType type) const;
void setAllSensesEnabled(bool enabled);
void setObstacleRecognition(SenseType type, bool enabled, float occlusionPenalty = 0.f);
bool isObstacleRecognitionEnabled(SenseType type) const;
void setInternalState(const std::string& name, float value);
float getInternalState(const std::string& name, float defaultValue = 0.f) const;
void modifyInternalState(const std::string& name, float delta);
void updateInternalStates(float dt);
void addPerception(const Perception& p);
void forget(const std::string& stimulusId);
void clearPerceptions();
void setMaxLastKnownPoints(size_t maxPoints);
size_t getMaxLastKnownPoints() const;
void recordLastKnown(const sf::Vector2f& pos, SenseType type, float duration = 4.5f);
std::vector<LastKnownPoint> getLastKnownHistory() const;
std::optional<LastKnownPoint> getLatestLastKnown(SenseType type) const;
void clearLastKnown();
void updateMemory(float dt);
const std::vector<Perception>& getPerceptions() const;
const Perception* getPerception(const std::string& stimulusId) const;
std::vector<Perception> getPerceptionsByType(SenseType type) const;
std::vector<Perception> getPerceptionsByTag(const std::string& tag) const;
std::vector<Perception> getRecentPerceptions(float seconds) const;
Perception* getStrongestPerception(SenseType type);
const Perception* getStrongestPerception(SenseType type) const;
void onPerception(std::function<void(const Perception&)> cb);
void onStateChange(std::function<void(const std::string&, float)> cb);
nlohmann::json toJson() const;
bool fromJson(const nlohmann::json& j);
```

##### `struct win::AI::SensorySystemConfig`

**Membres / champs publics (7) :**
```cpp
float globalUpdateRate = 0.1f;
float globalTimeScale = 1.f;
bool autoUpdate = true;
bool useParallelProcessing = false;
int maxStimuli = 1000;
bool enableMemoryCompression = true;
bool debugMode = false;
```

**Methodes publiques / signatures (2) :**
```cpp
nlohmann::json toJson() const;
void fromJson(const nlohmann::json& j);
```

##### `class win::AI::SensorySystem`

**Methodes publiques / signatures (59) :**
```cpp
SensorySystem();
~SensorySystem();
void setEntityManager(EntityManager& em);
void setEventBus(EventBus& bus);
void setTimerManager(TimerManager& tm);
void setConfig(const SensorySystemConfig& config);
SensorySystemConfig& getConfig();
SensoryAgent* addAgent(const std::string& id);
SensoryAgent* addAgent(const std::string& id, Entity& entity);
SensoryAgent* getAgent(const std::string& id);
SensoryAgent* getAgentByEntity(const std::string& entityId);
SensoryAgent* getAgentByEntity(Entity& entity);
void removeAgent(const std::string& id);
void removeAgentByEntity(const std::string& entityId);
void clearAgents();
size_t getAgentCount() const;
std::vector<std::string> getAgentIds() const;
void addStimulus(const Stimulus& stimulus);
void addStimulus(const std::string& id, SenseType type, const sf::Vector2f& pos, float intensity = 1.f, float radius = 100.f, float lifetime = 1.f);
void addStimulusFromEntity(Entity& entity, SenseType type, float intensity = 1.f, float radius = 100.f);
void removeStimulus(const std::string& id);
void clearStimuli();
Stimulus* getStimulus(const std::string& id);
const Stimulus* getStimulus(const std::string& id) const;
size_t getStimulusCount() const;
void setObstacleRecognitionForAll(SenseType type, bool enabled, float occlusionPenalty = 0.f);
void addObstacle(const sf::FloatRect& rect);
void addObstacle(float x, float y, float w, float h);
void addBoxObstacle(const sf::Vector2f& center, const sf::Vector2f& size);
void addObstacleFromEntity(Entity& entity);
void addObstaclesFromMap(const MapLoader& map);
void bindCollisionSystem(const Physics::CollisionSystem& collisionSystem);
void clearObstacles();
void setLineOfSightCallback(std::function<bool(const sf::Vector2f&, const sf::Vector2f&)> cb);
void clearLosCache();
void update(float dt);
void updateNow();
void setAutoUpdate(bool enable, float rate = 0.1f);
void onPerception(std::function<void(SensoryAgent&, const Perception&)> cb);
void onStimulusAdded(std::function<void(const std::string&, const sf::Vector2f&)> cb);
void onStimulusRemoved(std::function<void(const std::string&)> cb);
std::vector<SensoryAgent*> getAgentsInRadius(const sf::Vector2f& center, float radius);
std::vector<SensoryAgent*> getAgentsByTag(const std::string& tag);
std::vector<Stimulus> getStimuliInRadius(const sf::Vector2f& center, float radius) const;
std::vector<Stimulus> getStimuliByType(SenseType type) const;
std::vector<Stimulus> getStimuliByTag(const std::string& tag) const;
nlohmann::json toJson() const;
bool fromJson(const nlohmann::json& j);
bool saveToFile(const std::string& path);
bool loadFromFile(const std::string& path);
bool saveAgentsToFile(const std::string& path);
bool loadAgentsFromFile(const std::string& path);
void printStats() const;
void printAgents() const;
void printStimuli() const;
void renderDebug(sf::RenderWindow& window);
void setDebugEnabled(bool enabled);
void reset();
void clearCache();
```

## Gameplay — Gameplay : Inventaire, RPGCore, Dungeon, GameFlow, Succes, SkillTree, Quetes, QuestBoard, Combat (`Fighting/`), Dialogue, LightNovel

### Guide & Test d'apprentissage complet — Gameplay

Tous les systemes de gameplay sont documentes integralement ci-dessous (`InventorySystem`, `RPGCore`, `Dungeon`, `GameFlow`, `GameExtras`, `AchievementSystem`, `SkillTree`, `QuestSystem`, `FightingSystem`, `DialogueSystem`, `LightNovelSystem`).

```cpp
// test_inventory_craft.cpp — Exemple reel Inventory + CraftSystem + JSON
#include <win/Gameplay/InventorySystem.hpp>
#include <iostream>

int main() {
    win::Inventory::Inventory inv(20);

    win::Inventory::Item ore;
    ore.id = "iron_ore";
    ore.name = "Minerai de fer";
    ore.type = win::Inventory::ItemType::Material;
    ore.rarity = win::Inventory::ItemRarity::Common;
    ore.quantity = 10;
    ore.maxStack = 99;
    ore.value = 15;
    inv.addItem(ore);

    win::Inventory::CraftSystem craft;
    win::Inventory::Recipe sword;
    sword.id = "rec_sword";
    sword.name = "Epee en fer";
    sword.resultId = "iron_sword";
    sword.resultCount = 1;
    sword.requirements["iron_ore"] = 3;
    craft.addRecipe(sword);

    if (craft.canCraft("rec_sword", inv)) {
        craft.craft("rec_sword", inv);
        std::cout << "Fabrication reussie ! Reste minerai : "
                  << inv.getItemCount("iron_ore") << "\n";
    }

    inv.saveToFile("inventaire_test.json");
    craft.saveToFile("recettes_test.json");
    return 0;
}
```

### `win/Gameplay/AchievementSystem.hpp` (25034 octets)

```cpp
#include <win/Gameplay/AchievementSystem.hpp>
```
- **Namespaces** : `Achievement`, `Inventory`, `Quest`, `win`

#### Enums

- **`win::Achievement::AchievementType`** : `enum class AchievementType`
  - Valeurs (24) : `Incremental`, `Threshold`, `Discovery`, `Completion`, `KillCount`, `DamageDealt`, `DamageTaken`, `Combo`, `PerfectBattle`, `CriticalHit`, `OneShot`, `Distance`, `Locations`, `Collectibles`, `Level`, `Quest`, `Crafting`, `Multiplayer`, `Trading`, `Seasonal`, `TimeBased`, `Random`, `Score`, `Custom`
- **`win::Achievement::AchievementRarity`** : `enum class AchievementRarity`
  - Valeurs (6) : `Common`, `Uncommon`, `Rare`, `Epic`, `Legendary`, `Mythic`
- **`win::Achievement::AchievementState`** : `enum class AchievementState`
  - Valeurs (4) : `Locked`, `Unlocked`, `Claimed`, `Hidden`
- **`win::Achievement::AchievementTrigger`** : `enum class AchievementTrigger`
  - Valeurs (4) : `OnUpdate`, `OnEvent`, `OnDemand`, `OnInterval`

#### Classes & Structures

##### `struct win::Achievement::AchievementReward`

**Enums imbriques :**
- `RewardType` : `None`, `Experience`, `Gold`, `Item`, `Title`, `StatBoost`, `Skill`, `Quest`, `Cosmetic`, `Currency`, `LootBox`, `Custom`

**Membres / champs publics (10) :**
```cpp
RewardType type = RewardType::None;
std::string target;
int amount = 1;
int minAmount = 1;
int maxAmount = 1;
bool random = false;
float chance = 1.0f;
bool isChoice = false;
std::vector<AchievementReward> choices;
std::function<void()> customReward;
```

**Methodes publiques / signatures (3) :**
```cpp
void give() const;
nlohmann::json toJson() const;
static AchievementReward fromJson(const nlohmann::json& j);
```

##### `struct win::Achievement::AchievementCondition`

**Enums imbriques :**
- `Logic` : `And`, `Or`, `Xor`, `Not`

**Membres / champs publics (9) :**
```cpp
AchievementType type = AchievementType::Incremental;
std::string target;
int required = 1;
int current = 0;
std::string comparison = ">=";
bool inverted = false;
Logic logic = Logic::And;
std::vector<AchievementCondition> subConditions;
std::function<bool()> customCheck;
```

**Methodes publiques / signatures (6) :**
```cpp
bool check(bool rollRandom = false) const;
float getProgress() const;
nlohmann::json toJson() const;
static AchievementCondition fromJson(const nlohmann::json& j);
void toIni(CSimpleIniA& ini, const std::string& prefix) const;
static AchievementCondition fromIni(CSimpleIniA& ini, const std::string& prefix);
```

##### `struct win::Achievement::PlayerStatistics`

**Membres / champs publics (33) :**
```cpp
int totalKills = 0;
int totalDeaths = 0;
int totalDamageDealt = 0;
int totalDamageTaken = 0;
int maxDamageHit = 0;
int criticalHits = 0;
int perfectBattles = 0;
int combosMax = 0;
int oneShotKills = 0;
int score = 0;
std::unordered_map<std::string, int> killsByEnemy;
std::unordered_map<std::string, int> damageByEnemy;
float totalDistance = 0.f;
int locationsDiscovered = 0;
int secretsFound = 0;
int chestsOpened = 0;
int currentLevel = 1;
int totalXP = 0;
int questsCompleted = 0;
int questsFailed = 0;
int itemsCrafted = 0;
int itemsUsed = 0;
int uniqueItemsCollected = 0;
int totalItemsCollected = 0;
int goldEarned = 0;
int goldSpent = 0;
int friendsAdded = 0;
int tradesCompleted = 0;
int multiplayerMatches = 0;
float playTimeHours = 0.f;
std::chrono::system_clock::time_point firstPlayed;
std::chrono::system_clock::time_point lastPlayed;
std::unordered_map<std::string, int> customStats;
```

**Methodes publiques / signatures (5) :**
```cpp
void reset();
void save(nlohmann::json& j) const;
void load(const nlohmann::json& j);
void toIni(CSimpleIniA& ini, const std::string& section) const;
void fromIni(CSimpleIniA& ini, const std::string& section);
```

##### `class win::Achievement::Achievement`

**Methodes publiques / signatures (80) :**
```cpp
Achievement() = default;
Achievement(const std::string& id, const std::string& name);
const std::string& getId() const;
const std::string& getName() const;
const std::string& getDescription() const;
const std::string& getFlavorText() const;
AchievementType getType() const;
AchievementRarity getRarity() const;
AchievementState getState() const;
float getProgress() const;
const std::string& getIconId() const;
sf::Color getIconColor() const;
bool isUnlocked() const;
bool isClaimed() const;
bool isHidden() const;
bool isAvailable() const;
const std::string& getSoundUnlock() const;
const std::string& getSoundClaim() const;
Achievement& setId(const std::string& id);
Achievement& setName(const std::string& name);
Achievement& setDescription(const std::string& desc);
Achievement& setFlavorText(const std::string& text);
Achievement& setType(AchievementType type);
Achievement& setRarity(AchievementRarity rarity);
Achievement& setTrigger(AchievementTrigger trigger);
Achievement& setIcon(const std::string& iconId, const sf::Color& color = sf::Color::White);
Achievement& setTimeLimit(float seconds);
Achievement& setAvailableAfter(const std::chrono::system_clock::time_point& time);
Achievement& setExpiresAt(const std::chrono::system_clock::time_point& time);
Achievement& setSeasonal(int seasonId);
Achievement& setSoundUnlock(const std::string& soundId);
Achievement& setSoundClaim(const std::string& soundId);
Achievement& setProgressSound(const std::string& soundId);
Achievement& addCondition(const AchievementCondition& condition);
Achievement& addConditions(const std::vector<AchievementCondition>& conditions);
Achievement& addReward(const AchievementReward& reward);
Achievement& addBonusReward(const AchievementReward& reward);
Achievement& addKillCondition(const std::string& enemyType, int count);
Achievement& addLevelCondition(int level);
Achievement& addQuestCondition(int count);
Achievement& addCraftCondition(int count);
Achievement& addDistanceCondition(float meters);
Achievement& addCollectCondition(const std::string& itemId, int count);
Achievement& addComboCondition(int combo);
Achievement& addScoreCondition(int score);
Achievement& addCustomCondition(std::function<bool()> check);
Achievement& addXPReward(int amount);
Achievement& addGoldReward(int amount);
Achievement& addItemReward(const std::string& itemId, int count = 1);
Achievement& addSkillReward(const std::string& skillId);
Achievement& addTitleReward(const std::string& title);
Achievement& addCustomReward(std::function<void()> callback);
void giveRewards();
void giveBonusRewards();
void updateProgress(int amount = 1, const std::string& target = "");
void updateProgressByType(AchievementType type, const std::string& target, int amount = 1);
void setProgress(float progress);
void checkCompletion(bool rollRandom = false);
bool applyEvent(AchievementType type, const std::string& target, int amount, bool absolute = false);
bool hasConditionOfType(AchievementType type) const;
std::vector<AchievementCondition>& getConditions();
const std::vector<AchievementReward>& getPendingChoices() const;
void restoreState(const nlohmann::json& j);
void restoreStateFromIni(CSimpleIniA& ini, const std::string& section);
void unlock();
void claim();
void reset();
void hide();
void reveal();
Achievement& onProgress(std::function<void(Achievement&)> callback);
Achievement& onUnlock(std::function<void(Achievement&)> callback);
Achievement& onClaim(std::function<void(Achievement&)> callback);
nlohmann::json toJson() const;
bool loadFromJson(const nlohmann::json& j);
bool saveToFile(const std::string& filePath) const;
bool loadFromFile(const std::string& filePath);
void toIni(CSimpleIniA& ini, const std::string& section) const;
bool loadFromIni(CSimpleIniA& ini, const std::string& section);
static Achievement fromJson(const nlohmann::json& j);
static Achievement fromIni(CSimpleIniA& ini, const std::string& section);
```

##### `class win::Achievement::AchievementPresets`

**Methodes publiques / signatures (13) :**
```cpp
static Achievement createKillAchievement(const std::string& enemyType, int count);
static Achievement createLevelAchievement(int level);
static Achievement createQuestAchievement(int count);
static Achievement createCraftAchievement(int count);
static Achievement createExploreAchievement(float distance);
static Achievement createCollectAchievement(const std::string& itemId, int count);
static Achievement createPerfectBattleAchievement();
static Achievement createComboAchievement(int combo);
static Achievement createSpeedrunAchievement(float seconds, const std::string& level);
static Achievement createSecretAchievement(const std::string& name, const std::string& description);
static Achievement createSeasonalAchievement(const std::string& eventName, int seasonId);
static Achievement createRngAchievement(float chance, const std::string& name);
static Achievement createScoreAchievement(int score);
```

##### `class win::Achievement::AchievementManager`

**Methodes publiques / signatures (102) :**
```cpp
AchievementManager();
~AchievementManager();
void setRewardHandler(std::function<bool(const Achievement&, const AchievementReward&, int)> h);
const std::vector<std::string>& getTitles() const;
unsigned generation() const;
bool chooseReward(const std::string& achievementId, int index);
void rollRandomAchievements();
void syncAllFromStats();
bool resetAchievement(const std::string& id);
void setAudioManager(win::AudioManager& audio);
void setEventBus(win::EventBus& bus);
void setQuestManager(win::Quest::QuestManager& qm);
void setInventory(win::Inventory::Inventory& inv);
void setSavePath(const std::string& path);
void setAutoSave(bool enabled, float interval = 60.f);
void setAutoCheck(bool enabled);
void setShowNotifications(bool show);
void setNotificationDuration(float duration);
void registerAchievement(std::unique_ptr<Achievement> achievement);
void registerAchievement(const Achievement& achievement);
void unregisterAchievement(const std::string& id);
Achievement* getAchievement(const std::string& id);
const Achievement* getAchievementConst(const std::string& id) const;
bool hasAchievement(const std::string& id) const;
void clearAchievements();
const std::vector<Achievement*>& getUnlockedAchievements() const;
std::vector<Achievement*> getAchievementsByRarity(AchievementRarity rarity) const;
std::vector<Achievement*> getAchievementsByType(AchievementType type) const;
std::vector<Achievement*> getAchievementsByState(AchievementState state) const;
std::vector<Achievement*> getRecentUnlocks(int count = 5) const;
void onKill(const std::string& enemyType, int amount = 1);
void onDeath();
void onDamageDealt(int amount, const std::string& targetType = "");
void onDamageTaken(int amount, const std::string& sourceType = "");
void onCriticalHit(int damage);
void onPerfectBattle();
void onCombo(int comboCount);
void onOneShotKill(const std::string& enemyType);
void onScore(int points);
void onDistanceTraveled(float meters);
void onLocationDiscovered(const std::string& locationId);
void onSecretFound();
void onChestOpened();
void onLevelUp(int newLevel);
void onXPGained(int amount);
void onQuestCompleted(const std::string& questId);
void onQuestFailed(const std::string& questId);
void onItemCrafted(const std::string& recipeId);
void onItemUsed(const std::string& itemId, int count = 1);
void onItemCollected(const std::string& itemId, int count = 1);
void onGoldEarned(int amount);
void onGoldSpent(int amount);
void onFriendAdded();
void onTradeCompleted();
void onMultiplayerMatch();
void updatePlayTime(float dt);
void onCustomEvent(const std::string& eventName, int amount = 1);
void incrementCustomStat(const std::string& statName, int amount = 1);
bool unlockAchievement(const std::string& id);
bool claimAchievement(const std::string& id);
void checkAllAchievements();
void updateProgressForAll(const std::string& target, int amount = 1);
PlayerStatistics& getStats();
const PlayerStatistics& getStats() const;
void resetStats();
int getStat(const std::string& statName) const;
void setStat(const std::string& statName, int value);
Achievement* generateKillAchievement(const std::string& enemyType, int count);
Achievement* generateDiscoveryAchievement(const std::string& locationId);
Achievement* generateGrindAchievement(const std::string& action, int count);
Achievement* generateRandomAchievement(AchievementRarity rarity);
void clearNotifications();
void updateNotifications(float dt);
bool hasNotifications() const;
const Notification& getNextNotification() const;
bool save();
bool load();
bool saveToFile(const std::string& filePath);
bool loadFromFile(const std::string& filePath);
bool saveStats(const std::string& filePath);
bool loadStats(const std::string& filePath);
nlohmann::json toJson() const;
void fromJson(const nlohmann::json& j);
bool saveToIniFile(const std::string& filePath);
bool loadFromIniFile(const std::string& filePath);
void toIni(CSimpleIniA& ini) const;
void fromIni(CSimpleIniA& ini);
std::string exportToJsonString() const;
bool importFromJsonString(const std::string& jsonString);
void update(float dt);
void updateAutoScan(float dt);
void setOnAchievementUnlocked(std::function<void(Achievement&)> cb);
void setOnAchievementClaimed(std::function<void(Achievement&)> cb);
void setOnProgress(std::function<void(float, const std::string&)> cb);
void setOnStatsUpdated(std::function<void(const PlayerStatistics&)> cb);
size_t getTotalCount() const;
size_t getUnlockedCount() const;
size_t getClaimedCount() const;
size_t getHiddenCount() const;
float getCompletionPercentage() const;
void printStats() const;
void resetAll();
```

##### `class win::Achievement::AchievementViewer`

**Methodes publiques / signatures (24) :**
```cpp
AchievementViewer();
~AchievementViewer() = default;
void setManager(AchievementManager& manager);
void setFont(const sf::Font& font);
void setPosition(const sf::Vector2f& pos);
void setSize(const sf::Vector2f& size);
void show();
void hide();
void toggle();
bool isVisible() const;
void setShowLocked(bool show);
void setShowClaimed(bool show);
void setRarityFilter(AchievementRarity rarity);
void clearRarityFilter();
void setSearchFilter(const std::string& filter);
void clearSearch();
void refreshList();
void selectNext();
void selectPrevious();
void selectAchievement(int index);
Achievement* getSelectedAchievement() const;
void handleEvent(const sf::Event& event, const sf::Vector2f& mousePos);
void update(float dt);
void render(sf::RenderWindow& window);
```

##### `class win::Achievement::AchievementNotificationWidget`

**Methodes publiques / signatures (10) :**
```cpp
AchievementNotificationWidget();
void setFont(const sf::Font& font);
void setPosition(const sf::Vector2f& pos);
void setSize(const sf::Vector2f& size);
void setDuration(float duration);
void show(Achievement* achievement);
void hide();
void update(float dt);
void render(sf::RenderWindow& window);
bool isVisible() const;
```

### `win/Gameplay/DialogueSystem.hpp` (32908 octets)

```cpp
#include <win/Gameplay/DialogueSystem.hpp>
```
- **Namespaces** : `Dialogue`, `Effects`, `Inventory`, `Quest`, `win`

#### Enums

- **`win::Dialogue::NodeType`** : `enum class NodeType`
  - Valeurs (8) : `Root`, `Say`, `Choice`, `Condition`, `Action`, `Goto`, `Random`, `End`
- **`win::Dialogue::ConditionType`** : `enum class ConditionType`
  - Valeurs (15) : `None`, `Variable`, `Random`, `And`, `Or`, `Not`, `Timer`, `Flag`, `Custom`, `HasItem`, `HasQuest`, `QuestCompleted`, `Level`, `Gold`, `Reputation`
- **`win::Dialogue::ActionType`** : `enum class ActionType`
  - Valeurs (27) : `None`, `SetVariable`, `PlaySound`, `PlayMusic`, `StopMusic`, `FadeMusic`, `Wait`, `SetFlag`, `ClearFlag`, `ShowImage`, `HideImage`, `ShowPortrait`, `HidePortrait`, `SetEmotion`, `PlayAnimation`, `StopAnimation`, `Custom`, `GiveItem`, `RemoveItem`, `GiveGold`, `RemoveGold`, `StartQuest`, `CompleteQuest`, `Teleport`, `SpawnEntity`, `AddVariable`, `SetString`
- **`win::Dialogue::Emotion`** : `enum class Emotion`
  - Valeurs (11) : `Neutral`, `Happy`, `Sad`, `Angry`, `Surprised`, `Scared`, `Thinking`, `Laughing`, `Crying`, `Blush`, `Sleepy`
- **`win::Dialogue::PortraitType`** : `enum class PortraitType`
  - Valeurs (5) : `Static`, `Animated`, `SpriteSheet`, `AnimationSystem`, `None`
- **`win::Dialogue::CompareOp`** : `enum class CompareOp`
  - Valeurs (6) : `GreaterEqual`, `Greater`, `Equal`, `NotEqual`, `Less`, `LessEqual`

#### Classes & Structures

##### `struct win::Dialogue::ImageData`

**Membres / champs publics (11) :**
```cpp
std::string textureId;
sf::Texture* texture = nullptr;
sf::IntRect textureRect;
sf::Vector2f position = {0, 0};
sf::Vector2f size = {0, 0};
sf::Color color = sf::Color::White;
float duration = 0.f;
bool visible = true;
int zOrder = 0;
std::string animationId;
ImageData() : textureRect(;
```

**Methodes publiques / signatures (4) :**
```cpp
ImageData& withPosition(float x, float y);
ImageData& withSize(float w, float h);
ImageData& withColor(const sf::Color& c);
ImageData& withDuration(float sec);
```

##### `struct win::Dialogue::BackgroundData`

**Membres / champs publics (6) :**
```cpp
std::string textureId;
sf::Texture* texture = nullptr;
sf::Color color = sf::Color::White;
bool tile = false;
sf::Vector2f parallaxSpeed = {0, 0};
float brightness = 1.f;
```

##### `struct win::Dialogue::PortraitAnimationData`

**Membres / champs publics (11) :**
```cpp
std::string id;
std::string type;
std::string spriteSheetId;
int frameWidth = 0;
int frameHeight = 0;
int frameCount = 0;
float fps = 10.f;
int row = 0;
bool loop = true;
std::vector<std::string> frameTextureIds;
std::function<void(sf::Sprite&, float)> customUpdate;
```

##### `struct win::Dialogue::PortraitData`

**Membres / champs publics (22) :**
```cpp
std::string id;
PortraitType type = PortraitType::Static;
std::string textureId;
sf::Texture* texture = nullptr;
sf::IntRect textureRect;
std::vector<std::string> frameTextureIds;
std::vector<sf::Texture*> frames;
float animationSpeed = 0.1f;
bool loop = true;
sf::Vector2f position = {100, 400};
sf::Vector2f size = {150, 150};
sf::Color color = sf::Color::White;
bool flipX = false;
bool flipY = false;
std::unordered_map<Emotion, std::string> emotionTextureIds;
std::unordered_map<Emotion, sf::Texture*> emotionTextures;
Emotion defaultEmotion = Emotion::Neutral;
std::string defaultAnimationId;
std::unordered_map<std::string, PortraitAnimationData> animations;
bool visible = true;
int zOrder = 0;
PortraitData() : textureRect(;
```

**Methodes publiques / signatures (5) :**
```cpp
PortraitData& withPosition(float x, float y);
PortraitData& withSize(float w, float h);
PortraitData& withColor(const sf::Color& c);
PortraitData& withFlip(bool x, bool y);
PortraitData& withEmotionTexture(Emotion e, const std::string& texId);
```

##### `struct win::Dialogue::Condition`

**Membres / champs publics (8) :**
```cpp
ConditionType type = ConditionType::None;
std::string target;
int intValue = 0;
float floatValue = 0.f;
std::vector<Condition> children;
CompareOp op = CompareOp::GreaterEqual;
std::string strValue;
std::function<bool()> customCheck;
```

**Methodes publiques / signatures (1) :**
```cpp
bool evaluate() const;
```

##### `struct win::Dialogue::Action`

**Membres / champs publics (8) :**
```cpp
ActionType type = ActionType::None;
std::string target;
int intValue = 1;
float floatValue = 0.f;
float delay = 0.f;
sf::Vector2f position;
std::string strValue;
std::function<void()> customAction;
```

**Methodes publiques / signatures (1) :**
```cpp
void execute() const;
```

##### `struct win::Dialogue::DialogueChoice`

**Membres / champs publics (8) :**
```cpp
std::string text;
std::string nextNodeId;
Condition condition;
Action onSelect;
ImageData icon;
sf::Color textColor = sf::Color::White;
bool enabled = true;
bool visible = true;
```

##### `struct win::Dialogue::DialogueNode`

**Membres / champs publics (20) :**
```cpp
std::string id;
NodeType type = NodeType::Say;
std::string speaker;
std::string text;
Emotion emotion = Emotion::Neutral;
std::vector<DialogueChoice> choices;
std::vector<std::string> nextNodes;
Condition condition;
Action onEnter;
Action onExit;
float textDelay = 0.05f;
float autoAdvance = 0.f;
std::string typeSound;
std::string backgroundMusic;
std::string backgroundImage;
std::vector<ImageData> images;
std::string portraitId;
std::string portraitAnimationId;
int textEffectType = 0;
float textEffectSpeed = 1.f;
```

**Methodes publiques / signatures (18) :**
```cpp
nlohmann::json toJson() const;
static DialogueNode fromJson(const nlohmann::json& j);
void toIni(CSimpleIniA& ini, const std::string& section) const;
static DialogueNode fromIni(CSimpleIniA& ini, const std::string& section);
DialogueNode& withSpeaker(const std::string& s);
DialogueNode& withText(const std::string& t);
DialogueNode& withEmotion(Emotion e);
DialogueNode& withNext(const std::string& nextId);
DialogueNode& withTextDelay(float delay);
DialogueNode& withAutoAdvance(float sec);
DialogueNode& withTypeSound(const std::string& sound);
DialogueNode& withBackgroundMusic(const std::string& music);
DialogueNode& withPortrait(const std::string& pid);
DialogueNode& withPortraitAnimation(const std::string& animId);
DialogueNode& withTextEffect(int type, float speed = 1.f);
DialogueNode& addImage(const ImageData& img);
DialogueNode& addChoice(const DialogueChoice& choice);
DialogueNode& addChoice(const std::string& choiceText, const std::string& nextNodeId);
```

##### `struct win::Dialogue::DialogueStyle`

**Membres / champs publics (30) :**
```cpp
sf::Color borderColor = sf::Color::White;
sf::Color speakerColor = sf::Color::Cyan;
sf::Color textColor = sf::Color::White;
sf::Color choiceHoverColor = sf::Color::Yellow;
sf::Color choiceSelectedColor = sf::Color::Green;
float borderThickness = 2.f;
float cornerRadius = 10.f;
sf::Vector2f size = {800, 200};
sf::Vector2f boxPosition = {-1.f, -1.f};
sf::Vector2f padding = {20, 15};
int speakerFontSize = 24;
int textFontSize = 18;
int choiceFontSize = 16;
sf::Font* font = nullptr;
std::string fontId;
bool usePortrait = true;
sf::Vector2f portraitPosition = {100, 400};
sf::Vector2f portraitSize = {150, 150};
sf::Vector2f textOffset = {200, 420};
float typingSpeed = 0.05f;
bool showNameTag = true;
bool showContinueIndicator = true;
sf::Vector2f imageDefaultPosition = {0, 0};
sf::Vector2f imageDefaultSize = {200, 200};
std::string defaultTypeSound = "dialogue_type";
std::string defaultChoiceSound = "dialogue_choice";
std::string defaultConfirmSound = "dialogue_confirm";
int defaultTextEffectType = 1;
float defaultTextEffectSpeed = 1.f;
bool enableTextEffect = true;
```

**Methodes publiques / signatures (3) :**
```cpp
sf::Color backgroundColor = sf::Color(0, 0, 0, 220);
sf::Color choiceColor = sf::Color(220, 220, 220);
sf::Color continueIndicatorColor = sf::Color(200, 200, 200);
```

##### `class win::Dialogue::DialogueVariables` `: public win::VariableStore`

**Methodes publiques / signatures (4) :**
```cpp
void startTimer(const std::string& key);
float getTimerElapsed(const std::string& key) const;
bool isTimerExpired(const std::string& key, float duration) const;
void clear(bool notifyListeners = false) override;
```

##### `class win::Dialogue::DialogueManager`

**Membres / champs publics (1) :**
```cpp
void addNode(const std::string& id, const std::string& speaker, const std::string& text, const std::vector<std::string>& nextNodes =;
```

**Methodes publiques / signatures (166) :**
```cpp
DialogueManager();
~DialogueManager();
void init(ResourceManager& resourceManager);
void setStyle(const DialogueStyle& style);
DialogueStyle& getStyle();
void setFont(sf::Font& font);
void setFont(const std::string& fontId);
void setTypingSpeed(float speed);
void setTextEffect(win::Effects::TextEffect& te);
void setAnimationSystem(win::AnimationSystem& anim);
void setAudioManager(win::AudioManager& audio);
void setTimerManager(win::TimerManager& tm);
void setResourceManager(win::ResourceManager& rm);
void setHUD(win::HUD& hud);
void setEntityManager(win::EntityManager& em);
void setInventory(win::Inventory::Inventory& inv);
void setQuestManager(win::Quest::QuestManager& qm);
void setOnSetVariable(std::function<void(const std::string&, int)> cb);
void setOnCheckVariable(std::function<bool(const std::string&, int)> cb);
void setOnPlaySound(std::function<void(const std::string&)> cb);
void setOnPlayMusic(std::function<void(const std::string&)> cb);
void setOnStopMusic(std::function<void()> cb);
void setOnShowImage(std::function<void(const std::string&, float)> cb);
void setOnHideImage(std::function<void(const std::string&)> cb);
void setOnSetPortrait(std::function<void(const std::string&)> cb);
void setOnSetEmotion(std::function<void(Emotion)> cb);
void setOnPlayAnimation(std::function<void(const std::string&)> cb);
void setOnStopAnimation(std::function<void()> cb);
void registerSound(const std::string& id, const std::string& soundPath);
void setSoundMap(const std::unordered_map<std::string, std::string>& map);
void addNode(const DialogueNode& node);
void setRoot(const std::string& nodeId);
void clear();
bool loadFromJSON(const std::string& filePath);
bool saveToJSON(const std::string& filePath);
bool loadFromJSONString(const std::string& jsonString);
std::string exportToJSONString() const;
bool loadFromINI(const std::string& filePath);
bool saveToINI(const std::string& filePath);
bool loadFromINIString(const std::string& iniString);
std::string exportToINIString() const;
void setTextEffectType(int type, float speed = 1.f);
void setTextEffectSpeed(float speed);
int getCurrentTextEffectType() const;
void addPortrait(const PortraitData& portrait);
void removePortrait(const std::string& id);
PortraitData* getPortrait(const std::string& id);
void setPortrait(const std::string& portraitId);
void setPortraitTexture(const std::string& textureId, Emotion emotion = Emotion::Neutral);
void setPortraitAnimationFrames(const std::vector<std::string>& frameTextureIds, float speed = 0.1f, bool loop = true);
void setPortraitVisible(bool visible);
void setPortraitPosition(const sf::Vector2f& position);
void setPortraitSize(const sf::Vector2f& size);
void setPortraitColor(const sf::Color& color);
void setPortraitFlip(bool flipX, bool flipY);
void setEmotion(Emotion emotion);
void showPortrait();
void hidePortrait();
void addPortraitAnimation(const std::string& portraitId, const PortraitAnimationData& animation);
void loadPortraitSpritesheetAnim(const std::string& portraitId, const std::string& animationId, const std::string& spriteSheetId, int frameWidth, int frameHeight, int frameCount, float fps, int row = 0, bool loop = true);
void loadPortraitFramesAnim(const std::string& portraitId, const std::string& animationId, const std::vector<std::string>& frameTextureIds, float fps, bool loop = true);
void playPortraitAnim(const std::string& animationId, bool loop = true);
void stopPortraitAnim();
void setPortraitAnimSpeed(const std::string& animationId, float speed);
void pausePortraitAnim();
void resumePortraitAnim();
bool isPortraitAnimPlaying() const;
std::string getCurrentPortraitAnim() const;
void addImage(const std::string& id, const ImageData& image);
void showImage(const std::string& id);
void showImage(const ImageData& image);
void hideImage(const std::string& id);
void hideAllImages();
void setImagePosition(const std::string& id, const sf::Vector2f& position);
void setImageSize(const std::string& id, const sf::Vector2f& size);
void setImageColor(const std::string& id, const sf::Color& color);
void setBackground(const std::string& textureId);
void setBackgroundColor(const sf::Color& color);
void clearBackground();
DialogueVariables& getVariables();
void setVariable(const std::string& key, bool value);
void setVariable(const std::string& key, int value);
void setVariable(const std::string& key, float value);
void setVariable(const std::string& key, const std::string& value);
void startDialogue(const std::string& startNodeId = "");
void next();
bool isActive() const;
void chooseOption(int index);
void selectNextChoice();
void selectPreviousChoice();
void confirmChoice();
const std::vector<std::string>& getHistory() const;
void setTextTransform(std::function<std::string(const std::string&)> fn);
void stopDialogue();
void skipTyping();
void pauseDialogue();
void resumeDialogue();
bool isTyping() const;
bool isWaiting() const;
bool isChoosing() const;
bool isPaused() const;
bool isFinished() const;
const DialogueNode* getCurrentNode() const;
const std::string& getCurrentText() const;
const std::string& getDisplayText() const;
int getCurrentCharIndex() const;
float getTextProgress() const;
int getSelectedChoice() const;
const std::vector<DialogueChoice>& getCurrentChoices() const;
const PortraitData* getCurrentPortrait() const;
Emotion getCurrentEmotion() const;
const std::vector<ImageData>& getActiveImages() const;
const BackgroundData& getCurrentBackground() const;
void render(sf::RenderWindow& window);
void renderWithHUD(sf::RenderWindow& window);
void update(float dt);
void onTextDisplay(std::function<void(const std::string&, const std::string&)> cb);
void onEmotionChange(std::function<void(Emotion)> cb);
void onChoices(std::function<void(const std::vector<DialogueChoice>&)> cb);
void onDialogueStart(std::function<void()> cb);
void onDialogueEnd(std::function<void()> cb);
void onChoiceSelected(std::function<void(int, const std::string&)> cb);
void onPortraitUpdate(std::function<void(const PortraitData&)> cb);
void onImageShow(std::function<void(const ImageData&)> cb);
void onImageHide(std::function<void(const std::string&)> cb);
void createDialogue(const std::string& id);
void deleteDialogue(const std::string& id);
void setDialogueSpeaker(const std::string& nodeId, const std::string& speaker);
void setDialogueText(const std::string& nodeId, const std::string& text);
void setDialogueEmotion(const std::string& nodeId, Emotion emotion);
void setDialogueTextDelay(const std::string& nodeId, float delay);
void setDialogueAutoAdvance(const std::string& nodeId, float seconds);
void setDialogueTypeSound(const std::string& nodeId, const std::string& soundId);
void setDialogueBackgroundMusic(const std::string& nodeId, const std::string& musicId);
void setDialoguePortrait(const std::string& nodeId, const std::string& portraitId);
void setDialoguePortraitAnimation(const std::string& nodeId, const std::string& animationId);
void setDialogueTextEffect(const std::string& nodeId, int effectType, float speed = 1.f);
void addDialogueChoice(const std::string& nodeId, const std::string& choiceText, const std::string& nextNodeId);
void addDialogueChoiceWithIcon(const std::string& nodeId, const std::string& choiceText, const std::string& nextNodeId, const std::string& iconId);
void addDialogueChoiceWithCondition(const std::string& nodeId, const std::string& choiceText, const std::string& nextNodeId, const Condition& condition);
void addNextNode(const std::string& nodeId, const std::string& nextNodeId);
void addDialogueImage(const std::string& nodeId, const ImageData& image);
void setDialogueCondition(const std::string& nodeId, const Condition& condition);
void setDialogueOnEnter(const std::string& nodeId, const Action& action);
void setDialogueOnExit(const std::string& nodeId, const Action& action);
void createPortrait(const std::string& id);
void setPortraitTextureDirect(const std::string& portraitId, const std::string& textureId);
void setPortraitEmotionTextureDirect(const std::string& portraitId, Emotion emotion, const std::string& textureId);
void setPortraitPositionDirect(const std::string& portraitId, float x, float y);
void setPortraitSizeDirect(const std::string& portraitId, float w, float h);
void setPortraitColorDirect(const std::string& portraitId, const sf::Color& color);
void setPortraitDefaultEmotion(const std::string& portraitId, Emotion emotion);
void createImage(const std::string& id);
void setImageTexture(const std::string& imageId, const std::string& textureId);
void setImagePositionDirect(const std::string& imageId, float x, float y);
void setImageSizeDirect(const std::string& imageId, float w, float h);
void setImageColorDirect(const std::string& imageId, const sf::Color& color);
void setImageDuration(const std::string& imageId, float seconds);
void showImageNow(const std::string& imageId);
void hideImageNow(const std::string& imageId);
void setBackgroundNow(const std::string& textureId);
void playMusicNow(const std::string& musicId);
void stopMusicNow();
bool hasDialogue(const std::string& id) const;
bool hasPortrait(const std::string& id) const;
bool hasImage(const std::string& id) const;
```

##### `class win::Dialogue::DialogueBuilder`

**Methodes publiques / signatures (32) :**
```cpp
DialogueBuilder(DialogueManager& manager);
DialogueBuilder& id(const std::string& id);
DialogueBuilder& speaker(const std::string& speaker);
DialogueBuilder& text(const std::string& text);
DialogueBuilder& emotion(Emotion emotion);
DialogueBuilder& next(const std::string& nodeId);
DialogueBuilder& choice(const std::string& choiceText, const std::string& nextNode);
DialogueBuilder& choiceWithIcon(const std::string& choiceText, const std::string& nextNode, const std::string& iconId);
DialogueBuilder& condition(ConditionType type, const std::string& target, int value = 0);
DialogueBuilder& onEnter(ActionType type, const std::string& target, int value = 1);
DialogueBuilder& onExit(ActionType type, const std::string& target, int value = 1);
DialogueBuilder& textDelay(float delay);
DialogueBuilder& autoAdvance(float seconds);
DialogueBuilder& typeSound(const std::string& soundId);
DialogueBuilder& backgroundMusic(const std::string& musicId);
DialogueBuilder& backgroundImage(const std::string& imageId);
DialogueBuilder& addImage(const ImageData& image);
DialogueBuilder& portraitAnimationId(const std::string& animationId);
DialogueBuilder& textEffect(int type, float speed = 1.f);
DialogueBuilder& portraitId(const std::string& id);
DialogueBuilder& portraitTexture(const std::string& textureId);
DialogueBuilder& portraitAnimationFramesBasic(const std::vector<std::string>& frameIds, float speed = 0.1f);
DialogueBuilder& portraitPosition(float x, float y);
DialogueBuilder& portraitSize(float w, float h);
DialogueBuilder& portraitEmotionTexture(Emotion emotion, const std::string& textureId);
DialogueBuilder& portraitAnimSpritesheet(const std::string& animId, const std::string& spriteSheetId, int fw, int fh, int fc, float fps, int row = 0, bool loop = true);
DialogueBuilder& portraitAnimFrames(const std::string& animId, const std::vector<std::string>& frameIds, float fps, bool loop = true);
DialogueBuilder& portraitDefaultAnim(const std::string& animId);
void build();
void buildPortrait();
void buildPortraitAnimation();
void buildImage();
```

### `win/Gameplay/Dungeon.hpp` (10317 octets)

```cpp
#include <win/Gameplay/Dungeon.hpp>
```
- **Namespaces** : `Physics`, `sf`, `win`, `win::Dungeon`

#### Enums

- **`Tile`** : `enum class Tile : std::uint8_t`
  - Valeurs (5) : `Wall = 0`, `Floor = 1`, `Corridor = 2`, `Door = 3`, `LockedDoor = 4`
- **`RoomType`** : `enum class RoomType`
  - Valeurs (8) : `Normal`, `Start`, `Exit`, `Boss`, `Treasure`, `Shop`, `Rest`, `Key`
- **`Dir`** : `enum class Dir`
  - Valeurs (4) : `N`, `E`, `S`, `W`

#### Classes & Structures

##### `struct IntRect`

**Membres / champs publics (1) :**
```cpp
int x = 0, y = 0, w = 0, h = 0;
```

##### `struct Room`

**Membres / champs publics (5) :**
```cpp
int id = 0;
IntRect rect;
RoomType type = RoomType::Normal;
std::vector<int> neighbors;
int distance = 0;
```

**Methodes publiques / signatures (1) :**
```cpp
sf::Vector2i center() const;
```

##### `struct Params`

**Membres / champs publics (10) :**
```cpp
unsigned seed = 1;
int width = 60, height = 40;
int minRooms = 6, maxRooms = 10;
int minRoomSize = 4, maxRoomSize = 9;
float loopChance = 0.15f;
bool bossAtExit = false;
bool lockedExit = false;
int treasureRooms = 1;
bool shopRoom = false;
bool restRoom = false;
```

##### `struct Placement`

**Membres / champs publics (4) :**
```cpp
std::string kind;
sf::Vector2i tile;
int roomId = -1;
int level = 1;
```

##### `struct PopulateParams`

**Membres / champs publics (4) :**
```cpp
unsigned seed = 1;
float enemiesPerRoomArea = 0.04f;
int maxEnemiesPerRoom = 6;
int chestsPerTreasureRoom = 2;
```

##### `class Level`

**Methodes publiques / signatures (19) :**
```cpp
int width() const;
int height() const;
bool inBounds(int x, int y) const;
Tile at(int x, int y) const;
void set(int x, int y, Tile t);
bool isWalkable(int x, int y, bool doorsOpen = false) const;
const std::vector<Room>& rooms() const;
const Room* startRoom() const;
const Room* exitRoom() const;
const Room* keyRoom() const;
sf::Vector2i startTile() const;
sf::Vector2i exitTile() const;
bool hasLock() const;
void unlockAll();
bool unlock(int x, int y);
std::vector<sf::Vector2i> reachable(sf::Vector2i from, bool doorsOpen = false) const;
int countTiles(Tile t) const;
sf::Vector2f tileToWorld(int x, int y, float tileSize) const;
std::string toAscii() const;
```

##### `class Generator`

**Methodes publiques / signatures (4) :**
```cpp
static Level generate(const Params& p);
static Level generateCave(int width, int height, unsigned seed, float fillChance = 0.45f, int iterations = 4);
static std::vector<Placement> populate(const Level& level, const PopulateParams& pp);
static Params floorParams(const Params& base, int floorIndex);
```

##### `struct Connector`

**Membres / champs publics (8) :**
```cpp
Dir dir = Dir::N;
sf::FloatRect rect;
sf::Vector2f anchor;
std::string name;
std::string type;
std::vector<std::string> tags;
std::vector<std::string> accepts;
std::unordered_map<std::string, std::string> properties;
```

**Methodes publiques / signatures (1) :**
```cpp
float width() const;
```

##### `struct RoomTemplate`

**Membres / champs publics (12) :**
```cpp
std::string id;
std::string mapPath;
sf::Vector2f size;
int weight = 1;
int maxCount = 0;
std::vector<std::string> tags;
std::vector<Connector> connectors;
std::vector<int> rotations = {0};
float scale = 1.f;
std::vector<std::string> allow;
std::vector<std::string> forbid;
std::unordered_map<std::string, std::string> properties;
```

##### `struct PlacedRoom`

**Membres / champs publics (7) :**
```cpp
int templateIndex = -1;
sf::Vector2f position;
sf::Vector2f size;
int rotation = 0;
float scale = 1.f;
int parent = -1;
std::vector<int> links;
```

##### `struct LayoutParams`

**Membres / champs publics (8) :**
```cpp
unsigned seed = 1;
int roomCount = 8;
std::string startId;
int attempts = 20;
float scale = 1.f;
bool checkDoorWidths = true;
float doorWidthTolerance = 1.f;
std::function<bool(const RoomTemplate&, const Connector&, const RoomTemplate&, const Connector&)> canConnect;
```

##### `struct Layout`

**Membres / champs publics (3) :**
```cpp
std::vector<PlacedRoom> rooms;
bool complete = false;
std::string error;
```

##### `struct DoorInfo`

**Membres / champs publics (4) :**
```cpp
size_t room = 0;
size_t connector = 0;
int neighbor = -1;
Connector door;
```

##### `struct RoomObject`

**Membres / champs publics (3) :**
```cpp
win::MapObject object;
size_t room = 0;
std::string templateId;
```

##### `class RoomMaps`

**Methodes publiques / signatures (15) :**
```cpp
RoomMaps();
~RoomMaps();
void setCollisionSystem(win::Physics::CollisionSystem* system);
void setWorldPhysics(win::Physics::WorldPhysics* physics);
bool build(const Layout& layout, const std::vector<RoomTemplate>& templates, bool closeOpenDoors = true);
void clear();
void onObjectType(const std::string& type, std::function<void(const RoomObject&)> handler);
const std::vector<DoorInfo>& doors() const;
bool buildNavMesh(win::Pathfinder& pathfinder, float agentRadius) const;
void render(sf::RenderWindow& window);
void renderCollisions(sf::RenderWindow& window);
size_t size() const;
win::MapLoader& map(size_t room);
const win::MapLoader& map(size_t room) const;
std::vector<win::MapObject> worldObjectsByType(const std::string& type) const;
```

### `win/Gameplay/Fighting/FighterComponent.hpp` (7959 octets)

```cpp
#include <win/Gameplay/Fighting/FighterComponent.hpp>
```
- **Namespaces** : `Fighting`, `win`

#### Classes & Structures

##### `class win::Fighting::FighterComponent`

**Methodes publiques / signatures (86) :**
```cpp
FighterComponent();
~FighterComponent() = default;
bool loadCharacter(const std::string& filePath);
bool loadCharacterFromData(const CharacterData& data);
const CharacterData& getCharacterData() const;
void setEntity(Entity& entity);
Entity* getEntity() const;
void setAnimationSystem(AnimationSystem& animSystem);
void setParticleSystem(win::Effects::ParticleSystem& ps);
void setAudioManager(win::AudioManager& audio);
void setTimerManager(win::TimerManager& timer);
void setEventBus(win::EventBus& bus);
void addMove(const MoveData& move);
bool hasMove(const std::string& id) const;
MoveData* getMove(const std::string& id);
void executeMove(const std::string& moveId);
void cancelMove(const std::string& moveId);
bool canCancelTo(const std::string& moveId) const;
HitResult checkHit(FighterComponent& target);
void applyHit(FighterComponent& target, HitResult& result);
HitResult attack(FighterComponent& target);
void applyPushback(const sf::Vector2f& pushback);
void takeDamage(int damage, int stun, const sf::Vector2f& hitVelocity, MoveProperty properties = MoveProperty::None);
void blockDamage(int damage, int blockStun);
void addMeter(int amount);
void spendMeter(int amount);
void addSecondaryMeter(int amount);
void spendSecondaryMeter(int amount);
void resetCombo();
void addComboHit(const ComboHitEntry& hit);
int getScaledDamage(int baseDamage) const;
void setState(FighterState state);
FighterState getState() const;
void setFacing(const std::string& facing);
void setGroundY(float y);
float getGroundY() const;
const std::string& getFacing() const;
void setInvincible(int frames);
void setArmor(int frames);
void setSuperFreeze(int frames);
void stopMoving();
void moveLeft();
void moveRight();
void dashForward();
void dashBackward();
void jump();
void superJump();
void crouch();
void stand();
void block(bool enable);
std::vector<FighterCollider> getActiveHitboxes();
std::vector<FighterCollider> getActiveHurtboxes();
sf::FloatRect getPushbox() const;
int getHealth() const;
int getMaxHealth() const;
float getHealthPercent() const;
int getMeter() const;
float getMeterPercent() const;
int getSecondaryMeter() const;
int getComboCount() const;
bool isInHitstun() const;
bool isInBlockstun() const;
bool isInvincible() const;
bool hasArmor() const;
bool isAttacking() const;
bool isInSuperFreeze() const;
bool isDead() const;
bool isAirborne() const;
int getWins() const;
void addWin();
void resetWins();
void resetForRound(const sf::Vector2f* spawn = nullptr);
void setUnitScale(float scale);
void setIntegratePosition(bool enable);
void setFacingLocked(bool locked);
bool isFacingLocked() const;
int getCustomStat(const std::string& key) const;
void setCustomStat(const std::string& key, int value);
float getCustomFloat(const std::string& key) const;
void setCustomFloat(const std::string& key, float value);
void setOnHitDealt(std::function<void(FighterComponent&, const HitResult&)> cb);
void setOnHitReceived(std::function<void(FighterComponent&, const HitResult&)> cb);
void setOnDeath(std::function<void(FighterComponent&)> cb);
void setOnMeterChanged(std::function<void(FighterComponent&, int)> cb);
void setOnStateChanged(std::function<void(FighterComponent&, FighterState, FighterState)> cb);
void update(float dt, bool paused = false);
```

### `win/Gameplay/Fighting/Fighting.hpp` (281 octets)

```cpp
#include <win/Gameplay/Fighting/Fighting.hpp>
```

_Ce header sert de point d'entree / declaration minimale ou redirection._

### `win/Gameplay/Fighting/FightingGameManager.hpp` (3545 octets)

```cpp
#include <win/Gameplay/Fighting/FightingGameManager.hpp>
```
- **Namespaces** : `Fighting`, `win`

#### Classes & Structures

##### `class win::Fighting::FightingGameManager`

**Methodes publiques / signatures (29) :**
```cpp
FightingGameManager();
void setEventBus(win::EventBus& bus);
void setAudioManager(win::AudioManager& audio);
void setRoundEndDelay(float seconds);
void setStageBounds(float left, float right);
void setSpawnPoints(const sf::Vector2f& p1, const sf::Vector2f& p2);
FighterComponent* getGameWinner() const;
const std::vector<FighterComponent*>& getFighters() const;
bool registerCharacter(const std::string& id, const std::string& filePath);
bool registerCharacter(const CharacterData& data);
CharacterData* getCharacter(const std::string& id);
FighterComponent* createFighter(const std::string& characterId, Entity& entity);
void addFighter(FighterComponent* fighter);
void removeFighter(FighterComponent* fighter);
void startGame(int maxRounds = 3, float roundTime = 99.f);
void endGame();
void startRound();
void endRound(FighterComponent& winner);
void endRoundDraw();
void resetRound();
void update(float dt);
int getCurrentRound() const;
float getRoundTime() const;
bool isGameActive() const;
bool isRoundActive() const;
void setOnRoundStart(std::function<void(int, int)> cb);
void setOnRoundEnd(std::function<void(FighterComponent&, FighterComponent&)> cb);
void setOnGameEnd(std::function<void(FighterComponent&)> cb);
void setOnTimerUpdate(std::function<void(float)> cb);
```

### `win/Gameplay/Fighting/FightingHUD.hpp` (1617 octets)

```cpp
#include <win/Gameplay/Fighting/FightingHUD.hpp>
```
- **Namespaces** : `Fighting`, `win`

#### Classes & Structures

##### `class win::Fighting::FightingHUD`

**Methodes publiques / signatures (12) :**
```cpp
FightingHUD();
void setFont(const sf::Font& font);
void setPosition(const sf::Vector2f& pos);
void setSize(const sf::Vector2f& size);
void updateHealth(FighterComponent& p1, FighterComponent& p2);
void updateMeter(FighterComponent& p1, FighterComponent& p2);
void updateTimer(float time);
void updateRound(int round, int maxRounds);
void showCombo(int count);
void showHitEffect(const std::string& effect, const sf::Color& color = sf::Color::Yellow);
void update(float dt);
void render(sf::RenderWindow& window);
```

### `win/Gameplay/Fighting/InputMotionDetector.hpp` (2495 octets)

```cpp
#include <win/Gameplay/Fighting/InputMotionDetector.hpp>
```
- **Namespaces** : `Fighting`, `win`

#### Classes & Structures

##### `class win::Fighting::InputMotionDetector`

**Methodes publiques / signatures (11) :**
```cpp
InputMotionDetector();
void setInputManager(InputManager& input);
void addMotion(const MotionInput& motion);
void removeMotion(const std::string& moveId);
void clearMotions();
void setBufferTime(float seconds);
void setFacingRight(bool right);
void setDirectionActions(const std::string& left, const std::string& right, const std::string& up, const std::string& down);
void setButtonActions(const std::vector<std::string>& actions);
std::string detectMotion(float dt);
void reset();
```

### `win/Gameplay/Fighting/Types.hpp` (9006 octets)

```cpp
#include <win/Gameplay/Fighting/Types.hpp>
```
- **Namespaces** : `Fighting`, `win`

#### Enums

- **`win::Fighting::HitboxType`** : `enum class HitboxType`
  - Valeurs (8) : `Hurtbox`, `Hitbox`, `Pushbox`, `Grabbox`, `Clashbox`, `Guardbox`, `Throwbox`, `Custom`
- **`win::Fighting::MovePriority`** : `enum class MovePriority`
  - Valeurs (6) : `VeryLow`, `Low`, `Medium`, `High`, `VeryHigh`, `Custom`
- **`win::Fighting::MoveProperty`** : `enum class MoveProperty`
  - Valeurs (17) : `None = 0`, `Low = 1 << 0`, `High = 1 << 1`, `Overhead = 1 << 2`, `Projectile = 1 << 3`, `Armor = 1 << 4`, `Invincible = 1 << 5`, `GuardCrush = 1 << 6`, `WallBounce = 1 << 7`, `GroundBounce = 1 << 8`, `Launcher = 1 << 9`, `Sweep = 1 << 10`, `Cancelable = 1 << 11`, `Custom1 = 1 << 12`, `Custom2 = 1 << 13`, `Custom3 = 1 << 14`, `Custom4 = 1 << 15`
- **`win::Fighting::FighterState`** : `enum class FighterState`
  - Valeurs (18) : `Idle`, `Moving`, `Crouching`, `Jumping`, `Airborne`, `Attacking`, `Hitstun`, `Blockstun`, `KnockedDown`, `Grabbed`, `SuperFreeze`, `Victory`, `Defeat`, `Custom1`, `Custom2`, `Custom3`, `Custom4`, `Custom5`
- **`win::Fighting::InputMotionType`** : `enum class InputMotionType`
  - Valeurs (8) : `None`, `DirectionSequence`, `ButtonSequence`, `Charge`, `Hold`, `Tap`, `DoubleTap`, `Custom`

#### Classes & Structures

##### `struct win::Fighting::FighterCollider`

**Membres / champs publics (19) :**
```cpp
std::string id;
HitboxType type = HitboxType::Hurtbox;
sf::FloatRect bounds;
sf::Vector2f offset;
int damage = 0;
int guardDamage = 0;
int stun = 10;
int blockStun = 5;
float pushback = 10.f;
sf::Vector2f hitVelocity;
std::string hitSound;
std::string hitEffect;
std::string hitSpark;
bool active = true;
int startFrame = 0;
int endFrame = 999;
int priority = 0;
MoveProperty properties = MoveProperty::None;
std::unordered_map<std::string, std::string> customData;
```

**Methodes publiques / signatures (2) :**
```cpp
nlohmann::json toJson() const;
static FighterCollider fromJson(const nlohmann::json& j);
```

##### `struct win::Fighting::HitResult`

**Membres / champs publics (18) :**
```cpp
bool hit = false;
bool blocked = false;
bool counter = false;
bool guardCrush = false;
bool kill = false;
int damage = 0;
int stun = 0;
int blockStun = 0;
int meterGain = 0;
int meterLoss = 0;
sf::Vector2f pushback;
sf::Vector2f hitVelocity;
std::string hitEffect;
std::string hitSound;
std::string hitSpark;
MoveProperty properties = MoveProperty::None;
std::string moveId;
std::unordered_map<std::string, std::string> customData;
```

##### `struct win::Fighting::MoveData`

**Membres / champs publics (52) :**
```cpp
std::string id;
std::string name;
std::string displayName;
std::string category;
int totalFrames = 0;
int startupFrames = 0;
int activeFrames = 0;
int recoveryFrames = 0;
int stun = 0;
int blockStun = 0;
int damage = 0;
int guardDamage = 0;
int chipDamage = 0;
int meterGain = 10;
int meterCost = 0;
int healthCost = 0;
MovePriority priority = MovePriority::Medium;
MoveProperty properties = MoveProperty::None;
std::string nextMoveId;
std::string cancelMoveId;
std::string superCancelMoveId;
bool canCancel = true;
bool canSuperCancel = false;
bool isAirOnly = false;
bool isGroundOnly = true;
int minRange = 0;
int maxRange = 100;
float moveSpeed = 0.f;
sf::Vector2f moveOffset;
std::string animationId;
float animationSpeed = 1.f;
std::string startSound;
std::string hitSound;
std::string blockSound;
std::string whiffSound;
std::string endSound;
std::string startEffect;
std::string hitEffect;
std::string blockEffect;
std::string endEffect;
std::vector<FighterCollider> hitboxes;
std::vector<FighterCollider> hurtboxes;
std::vector<FighterCollider> pushboxes;
std::function<void(Entity&)> onStart;
std::function<void(Entity&, Entity&, const HitResult&)> onHit;
std::function<void(Entity&, Entity&)> onBlock;
std::function<void(Entity&)> onWhiff;
std::function<void(Entity&)> onEnd;
std::function<void(Entity&, float)> onUpdate;
std::unordered_map<std::string, std::string> customData;
std::unordered_map<std::string, float> customFloats;
std::unordered_map<std::string, int> customInts;
```

**Methodes publiques / signatures (8) :**
```cpp
nlohmann::json toJson() const;
static MoveData fromJson(const nlohmann::json& j);
void setOnStart(std::function<void(Entity&)> cb);
void setOnHit(std::function<void(Entity&, Entity&, const HitResult&)> cb);
void setOnBlock(std::function<void(Entity&, Entity&)> cb);
void setOnWhiff(std::function<void(Entity&)> cb);
void setOnEnd(std::function<void(Entity&)> cb);
void setOnUpdate(std::function<void(Entity&, float)> cb);
```

##### `struct win::Fighting::FighterStats`

**Membres / champs publics (33) :**
```cpp
int health = 1000;
int maxHealth = 1000;
int meter = 0;
int maxMeter = 300;
int secondaryMeter = 0;
int maxSecondaryMeter = 100;
int meterGainRate = 10;
int meterLossOnHit = 0;
int damageMultiplier = 100;
int defenseMultiplier = 100;
int stunResistance = 100;
int currentStun = 0;
int comboCount = 0;
int wins = 0;
float walkSpeed = 3.f;
float backWalkSpeed = 2.5f;
float dashSpeed = 8.f;
float backDashSpeed = 6.f;
float jumpSpeed = 12.f;
float superJumpSpeed = 18.f;
float gravity = 0.8f;
float pushbackResistance = 1.f;
int maxAirJumps = 1;
int airJumpsLeft = 1;
int maxAirDashes = 1;
int airDashesLeft = 1;
bool canAirBlock = false;
bool canTechRoll = true;
bool isAirborne = false;
bool isCrouching = false;
bool isBlocking = false;
std::unordered_map<std::string, int> customStats;
std::unordered_map<std::string, float> customFloats;
```

**Methodes publiques / signatures (2) :**
```cpp
nlohmann::json toJson() const;
static FighterStats fromJson(const nlohmann::json& j);
```

##### `struct win::Fighting::MotionInput`

**Membres / champs publics (11) :**
```cpp
InputMotionType type = InputMotionType::None;
std::vector<int> directions;
std::vector<int> buttons;
float maxTime = 0.3f;
bool requiresCharge = false;
float chargeTime = 0.5f;
bool requiresHold = false;
float holdTime = 0.5f;
std::string resultMoveId;
int priority = 0;
std::string customCondition;
```

**Methodes publiques / signatures (2) :**
```cpp
nlohmann::json toJson() const;
static MotionInput fromJson(const nlohmann::json& j);
```

##### `struct win::Fighting::CharacterData`

**Membres / champs publics (22) :**
```cpp
std::string id;
std::string name;
std::string displayName;
std::string version = "1.0";
std::string author;
std::string description;
std::string spriteSheet;
std::string portrait;
std::string icon;
std::string palette;
sf::Vector2i spriteSize = {64, 64};
sf::Vector2f scale = {1.f, 1.f};
sf::Vector2f origin = {32.f, 64.f};
std::unordered_map<std::string, std::string> stateAnimations;
FighterStats stats;
std::unordered_map<std::string, MoveData> moves;
std::vector<MotionInput> motions;
std::unordered_map<std::string, std::string> sounds;
std::unordered_map<std::string, std::string> effects;
struct AIConfig { ... };
ai;
std::unordered_map<std::string, std::string> customData;
```

**Methodes publiques / signatures (4) :**
```cpp
nlohmann::json toJson() const;
static CharacterData fromJson(const nlohmann::json& j);
bool saveToFile(const std::string& path) const;
bool loadFromFile(const std::string& path);
```

### `win/Gameplay/FightingSystem.hpp` (126 octets)

```cpp
#include <win/Gameplay/FightingSystem.hpp>
```

_Ce header sert de point d'entree / declaration minimale ou redirection._

### `win/Gameplay/GameFlow.hpp` (23518 octets)

```cpp
#include <win/Gameplay/GameFlow.hpp>
```
- **Namespaces** : `win`, `win::Flow`

#### Enums

- **`ShopResult`** : `enum class ShopResult`
  - Valeurs (9) : `Ok`, `UnknownItem`, `OutOfStock`, `NotEnoughGold`, `InventoryFull`, `ReputationTooLow`, `InvalidQuantity`, `NotSellable`, `NotEnoughItems`
- **`DayPhase`** : `enum class DayPhase`
  - Valeurs (4) : `Night`, `Dawn`, `Day`, `Dusk`

#### Alias de types

- `using Inventory = win::Inventory::Inventory;`
- `using Item = win::Inventory::Item;`
- `using CraftSystem = win::Inventory::CraftSystem;`
- `using Recipe = win::Inventory::Recipe;`
- `using WorldState = win::VariableStore;`

#### Classes & Structures

##### `struct ShopEntry`

**Membres / champs publics (8) :**
```cpp
std::string itemId;
int price = -1;
int stock = -1;
int maxStock = -1;
float restockEvery = 0.f;
int restockAmount = 1;
int requiredReputation = 0;
std::string currency = "gold";
```

**Methodes publiques / signatures (2) :**
```cpp
nlohmann::json toJson() const;
static ShopEntry fromJson(const nlohmann::json& j);
```

##### `class Shop`

**Methodes publiques / signatures (17) :**
```cpp
explicit Shop(std::string name = "shop") : m_name(std::move(name));
void addEntry(const ShopEntry& e);
void addEntry(const std::string& itemId, int price = -1, int stock = -1);
void removeEntry(const std::string& itemId);
const std::vector<ShopEntry>& entries() const;
const std::string& name() const;
void setBuyMultiplier(float m);
void setSellMultiplier(float m);
void setBuysFromPlayer(bool b);
int buyPrice(const std::string& itemId) const;
int sellPrice(const Item& item) const;
int stockOf(const std::string& itemId) const;
ShopResult buy(Inventory& inv, const std::string& itemId, int quantity, int reputation = 0);
ShopResult sell(Inventory& inv, const std::string& itemId, int quantity);
void update(float dt);
nlohmann::json toJson() const;
void fromJson(const nlohmann::json& j);
```

##### `class CraftQueue`

**Membres / champs publics (1) :**
```cpp
struct Job { ... };
```

**Methodes publiques / signatures (12) :**
```cpp
CraftQueue(CraftSystem& craft, Inventory& inventory) : m_craft(&craft), m_inventory(&inventory);
void setSlots(int n);
void setMaxQueued(int n);
void setOnFinished(std::function<void(const Job&)> cb);
void setOnCancelled(std::function<void(const Job&)> cb);
int enqueue(const std::string& recipeId, int playerLevel = 1000000);
bool cancel(int jobId);
void update(float dt);
const std::deque<Job>& jobs() const;
float progress(int jobId) const;
nlohmann::json toJson() const;
void fromJson(const nlohmann::json& j);
```

##### `struct SpawnGroup`

**Membres / champs publics (4) :**
```cpp
std::string enemyId;
int count = 1;
float interval = 0.5f;
float delay = 0.f;
```

##### `struct WaveDef`

**Membres / champs publics (4) :**
```cpp
std::string name;
std::vector<SpawnGroup> groups;
float delayBefore = 3.f;
bool waitForClear = true;
```

##### `class WaveSpawner`

**Enums imbriques :**
- `PointMode` : `RoundRobin`, `Random`

**Methodes publiques / signatures (22) :**
```cpp
using SpawnFn = std::function<void(const std::string& enemyId, sf::Vector2f pos, int waveIndex)>;
void setSpawnFunction(SpawnFn fn);
void addSpawnPoint(sf::Vector2f p);
void clearSpawnPoints();
void setPointMode(PointMode m);
void addWave(const WaveDef& w);
void clearWaves();
void setEndless(bool e, float growth = 0.25f);
void setDifficulty(float d);
void setSeed(unsigned s);
void setOnWaveStart(std::function<void(int, const std::string&)> cb);
void setOnWaveCleared(std::function<void(int)> cb);
void setOnAllWavesDone(std::function<void()> cb);
void start();
void stop();
void update(float dt);
void notifyEnemyDied(int count = 1);
int currentWave() const;
int aliveCount() const;
bool isRunning() const;
bool isFinished() const;
void loadFromJson(const nlohmann::json& j);
```

##### `class TurnManager`

**Membres / champs publics (1) :**
```cpp
struct Actor { ... };
```

**Methodes publiques / signatures (17) :**
```cpp
void addActor(const Actor& a);
void removeActor(const std::string& id);
void setAlive(const std::string& id, bool alive);
void setOnTurnStart(std::function<void(const Actor&, int)> cb);
void setOnTurnEnd(std::function<void(const Actor&)> cb);
void setOnRoundStart(std::function<void(int)> cb);
void setOnCombatEnd(std::function<void(int)> cb);
void start();
void endTurn();
void end();
bool spendAP(int n);
int actionPoints() const;
bool isActive() const;
int round() const;
const Actor* current() const;
bool isCurrent(const std::string& id) const;
std::vector<std::string> order() const;
```

##### `class GameClock`

**Methodes publiques / signatures (24) :**
```cpp
void setTime(float hour, int day = -1);
void setTimeScale(float s);
void setPaused(bool p);
void setCalendar(int daysPerMonth, int monthsPerYear, int monthsPerSeason = 3);
void setPhaseHours(float dawn, float day, float dusk, float night);
void setOnHourChanged(std::function<void(int)> cb);
void setOnDayChanged(std::function<void(int)> cb);
void setOnPhaseChanged(std::function<void(DayPhase)> cb);
void addDailyEvent(float hour, std::function<void()> fn);
void update(float dt);
float hour() const;
double totalHours() const;
int day() const;
int dayOfMonth() const;
int month() const;
int year() const;
int season() const;
DayPhase phase() const;
bool isNight() const;
float normalizedTime() const;
float daylight() const;
std::string timeString() const;
nlohmann::json toJson() const;
void fromJson(const nlohmann::json& j);
```

##### `struct Occupant`

**Membres / champs publics (2) :**
```cpp
std::string id;
sf::Vector2f position;
```

##### `struct TriggerZone`

**Membres / champs publics (8) :**
```cpp
std::string id;
sf::FloatRect rect;
float radius = 0.f;
sf::Vector2f center;
bool enabled = true;
bool once = false;
float cooldown = 0.f;
std::string filterPrefix;
```

##### `class TriggerSystem`

**Methodes publiques / signatures (9) :**
```cpp
void setOnEnter(std::function<void(const TriggerZone&, const std::string&)> cb);
void setOnExit(std::function<void(const TriggerZone&, const std::string&)> cb);
void setOnStay(std::function<void(const TriggerZone&, const std::string&)> cb);
void addZone(const TriggerZone& z);
void removeZone(const std::string& id);
void setEnabled(const std::string& id, bool e);
bool isInside(const std::string& zoneId, const std::string& occupantId) const;
size_t zoneCount() const;
void update(float dt, const std::vector<Occupant>& occupants);
```

##### `class CheckpointManager`

**Membres / champs publics (1) :**
```cpp
struct Checkpoint { ... };
```

**Methodes publiques / signatures (7) :**
```cpp
void setOnActivated(std::function<void(const Checkpoint&)> cb);
void add(const Checkpoint& c);
bool activate(const std::string& id);
const Checkpoint* active() const;
sf::Vector2f respawnPosition(sf::Vector2f fallback) const;
nlohmann::json toJson() const;
void fromJson(const nlohmann::json& j);
```

##### `struct VarCondition`

**Enums imbriques :**
- `Op` : `Equal`, `NotEqual`, `Less`, `LessEqual`, `Greater`, `GreaterEqual`

**Membres / champs publics (3) :**
```cpp
std::string key;
Op op = Op::GreaterEqual;
double value = 1.0;
```

**Methodes publiques / signatures (1) :**
```cpp
bool check(const win::VariableStore& vars) const;
```

##### `struct ScheduleEntry`

**Membres / champs publics (8) :**
```cpp
std::string id;
std::string owner;
std::string activity;
std::string location;
float startHour = 0.f;
float endHour = 24.f;
std::vector<int> weekDays;
int priority = 0;
```

**Methodes publiques / signatures (3) :**
```cpp
bool covers(int day, float hour) const;
nlohmann::json toJson() const;
static ScheduleEntry fromJson(const nlohmann::json& j);
```

##### `class Schedule`

**Methodes publiques / signatures (8) :**
```cpp
void add(const ScheduleEntry& e);
void remove(const std::string& owner, const std::string& id);
const ScheduleEntry* current(const std::string& owner, int day, float hour) const;
void setOnStart(std::function<void(const ScheduleEntry&)> cb);
void setOnEnd(std::function<void(const ScheduleEntry&)> cb);
void update(const GameClock& clock);
nlohmann::json toJson() const;
void fromJson(const nlohmann::json& j);
```

##### `struct DirectedEvent`

**Membres / champs publics (11) :**
```cpp
std::string id;
float chance = 1.f;
float weight = 1.f;
std::string group;
float cooldownHours = 0.f;
int maxTimes = 0;
int minDay = 1;
float fromHour = 0.f, toHour = 24.f;
std::vector<VarCondition> conditions;
std::function<bool()> condition;
std::function<void()> action;
```

##### `struct FlowEventTriggered`

**Membres / champs publics (1) :**
```cpp
std::string id;
```

##### `class EventDirector`

**Methodes publiques / signatures (11) :**
```cpp
void add(const DirectedEvent& e);
void remove(const std::string& id);
void setInterval(double gameHours);
void setSeed(unsigned seed);
void setEventBus(win::EventBus& bus);
void setOnTriggered(std::function<void(const std::string&)> cb);
void update(double now, const win::VariableStore& vars);
bool trigger(const std::string& id, double now);
int timesTriggered(const std::string& id) const;
nlohmann::json toJson() const;
void fromJson(const nlohmann::json& j);
```

##### `class RelationshipGraph`

**Methodes publiques / signatures (12) :**
```cpp
using ChangedFn = std::function<void(const std::string& from, const std::string& to, const std::string& kind, float oldValue, float newValue)>;
void setLimits(float minValue, float maxValue);
void setOnChanged(ChangedFn cb);
float get(const std::string& from, const std::string& to, const std::string& kind, float fallback = 0.f) const;
void set(const std::string& from, const std::string& to, const std::string& kind, float value);
float modify(const std::string& from, const std::string& to, const std::string& kind, float delta);
void modifyMutual(const std::string& a, const std::string& b, const std::string& kind, float delta);
std::vector<std::string> related(const std::string& from, const std::string& kind, float minValue) const;
void removeEntity(const std::string& id);
void clear();
nlohmann::json toJson() const;
void fromJson(const nlohmann::json& j);
```

### `win/Gameplay/InventorySystem.hpp` (10962 octets)

```cpp
#include <win/Gameplay/InventorySystem.hpp>
```
- **Namespaces** : `Inventory`, `win`

#### Enums

- **`win::Inventory::ItemType`** : `enum class ItemType`
  - Valeurs (6) : `Consumable`, `Equipment`, `Quest`, `Material`, `Currency`, `Misc`
- **`win::Inventory::ItemRarity`** : `enum class ItemRarity`
  - Valeurs (6) : `Common`, `Uncommon`, `Rare`, `Epic`, `Legendary`, `Mythic`
- **`win::Inventory::EquipmentSlot`** : `enum class EquipmentSlot`
  - Valeurs (10) : `None`, `Head`, `Chest`, `Legs`, `Feet`, `Weapon`, `Shield`, `Accessory`, `Ring`, `Necklace`
- **`win::Inventory::SortType`** : `enum class SortType`
  - Valeurs (6) : `None`, `Name`, `Value`, `Quantity`, `Rarity`, `Type`

#### Classes & Structures

##### `struct win::Inventory::Item`

**Membres / champs publics (17) :**
```cpp
std::string id;
std::string name;
std::string description;
ItemType type = ItemType::Misc;
ItemRarity rarity = ItemRarity::Common;
int quantity = 1;
int maxStack = 99;
int value = 0;
bool tradable = true;
bool droppable = true;
bool usable = false;
bool equippable = false;
EquipmentSlot slot = EquipmentSlot::None;
std::string textureId;
std::unordered_map<std::string, float> attributes;
std::string category;
std::string customSlot;
```

**Methodes publiques / signatures (4) :**
```cpp
nlohmann::json properties = nlohmann::json::object();
bool stacksWith(const Item& other) const;
nlohmann::json toJson() const;
static Item fromJson(const nlohmann::json& j);
```

##### `class win::Inventory::Inventory`

**Methodes publiques / signatures (28) :**
```cpp
Inventory(int capacity = 20);
bool addItem(const Item& item);
bool addItem(const std::string& itemId, int quantity);
using ItemFactory = std::function<bool(const std::string& id, int quantity, Item& out)>;
static void setItemFactory(ItemFactory factory);
static Item makeItem(const std::string& id, int quantity);
bool removeItem(const std::string& itemId, int quantity);
bool removeItem(int index, int quantity);
bool hasItem(const std::string& itemId, int quantity = 1) const;
int getItemCount(const std::string& itemId) const;
Item* getItemAt(int index);
const Item* getItemAt(int index) const;
void clear();
void sort(SortType type);
bool useItem(int index);
int getGold() const;
void addGold(int amount);
void removeGold(int amount);
long long getCurrency(const std::string& currency) const;
void addCurrency(const std::string& currency, long long amount);
bool spendCurrency(const std::string& currency, long long amount);
bool transferCurrency(Inventory& to, const std::string& currency, long long amount);
bool transferTo(Inventory& to, const std::string& itemId, int quantity);
bool transferSlot(Inventory& to, int index, int quantity);
std::vector<const Item*> getItemsByCategory(const std::string& category) const;
size_t size() const;
bool saveToFile(const std::string& filePath) const;
bool loadFromFile(const std::string& filePath);
```

##### `class win::Inventory::EquipmentSystem`

**Methodes publiques / signatures (17) :**
```cpp
EquipmentSystem();
bool equip(const Item& item, Item* replaced = nullptr);
bool equipFromInventory(Inventory& inventory, int index);
bool unequipToInventory(Inventory& inventory, EquipmentSlot slot);
bool unequip(EquipmentSlot slot);
Item* getEquippedItem(EquipmentSlot slot);
bool isEquipped(EquipmentSlot slot) const;
void defineSlot(const std::string& name);
bool hasSlot(const std::string& name) const;
Item* getEquippedItem(const std::string& slot);
bool unequip(const std::string& slot);
bool unequipToInventory(Inventory& inventory, const std::string& slot);
void forEachEquipped(const std::function<void(const std::string&, const Item&)>& fn) const;
nlohmann::json toJson() const;
void fromJson(const nlohmann::json& j);
bool saveToFile(const std::string& filePath) const;
bool loadFromFile(const std::string& filePath);
```

##### `struct win::Inventory::Recipe`

**Membres / champs publics (9) :**
```cpp
std::string id;
std::string name;
std::string resultId;
int resultCount = 1;
std::unordered_map<std::string, int> requirements;
float craftTime = 0.f;
int requiredLevel = 0;
std::string category;
std::string craftSound;
```

**Methodes publiques / signatures (2) :**
```cpp
nlohmann::json toJson() const;
static Recipe fromJson(const nlohmann::json& j);
```

##### `class win::Inventory::CraftSystem`

**Methodes publiques / signatures (15) :**
```cpp
void addRecipe(const Recipe& recipe);
const Recipe* getRecipe(const std::string& recipeId) const;
bool canCraft(const std::string& recipeId, const Inventory& inventory, int playerLevel = 1000000) const;
bool craft(const std::string& recipeId, Inventory& inventory, int playerLevel = 1000000);
void createRecipe(const std::string& id, const std::string& name, const std::string& resultId, int resultCount);
void addRecipeRequirement(const std::string& recipeId, const std::string& itemId, int quantity);
void setRecipeCraftTime(const std::string& recipeId, float seconds);
void setRecipeRequiredLevel(const std::string& recipeId, int level);
void setRecipeCategory(const std::string& recipeId, const std::string& category);
void setRecipeCraftSound(const std::string& recipeId, const std::string& soundId);
size_t getRecipeCount() const;
nlohmann::json toJson() const;
void fromJson(const nlohmann::json& j);
bool saveToFile(const std::string& filePath) const;
bool loadFromFile(const std::string& filePath);
```

##### `class win::Inventory::InventoryView`

**Methodes publiques / signatures (35) :**
```cpp
InventoryView();
void initTguiSubWidgets(tgui::Container::Ptr targetContainer);
void setInventory(Inventory& inv);
void setEquipment(EquipmentSystem& eq);
void setResourceManager(win::ResourceManager& rm);
void setAudioManager(win::AudioManager& audio);
void setPosition(const sf::Vector2f& pos);
void setSize(const sf::Vector2f& size);
void setSlotSize(int size);
void setShowDetails(bool show);
void show();
void hide();
void toggle();
bool isVisible() const;
void refresh();
void selectNext();
void selectPrevious();
void selectIndex(int index);
void scrollUp();
void scrollDown();
void useSelected();
void equipSelected();
void dropSelected(int quantity = 1);
Inventory* getInventory();
const Inventory* getInventory() const;
int getSelectedIndex() const;
int getSlotSize() const;
int getSlotsPerRow() const;
int getSlotSpacing() const;
void setOnItemSelected(std::function<void(const Item&)> cb);
void setOnItemUsed(std::function<void(const Item&)> cb);
void setOnItemEquipped(std::function<void(const Item&)> cb);
void handleEvent(const sf::Event&, const sf::Vector2f&);
void update(float dt);
void render(sf::RenderWindow& window);
```

### `win/Gameplay/LightNovelSystem.hpp` (17535 octets)

```cpp
#include <win/Gameplay/LightNovelSystem.hpp>
```
- **Namespaces** : `Gameplay`, `win`

#### Enums

- **`win::Gameplay::LNDisplayMode`** : `enum class LNDisplayMode`
  - Valeurs (2) : `ADV`, `NVL`
- **`win::Gameplay::LNCharPos`** : `enum class LNCharPos`
  - Valeurs (6) : `Left`, `CenterLeft`, `Center`, `CenterRight`, `Right`, `Custom`
- **`win::Gameplay::LNState`** : `enum class LNState`
  - Valeurs (6) : `Idle`, `Typing`, `WaitInput`, `WaitAuto`, `Choice`, `Finished`

#### Classes & Structures

##### `struct win::Gameplay::LNCharDef`

**Membres / champs publics (7) :**
```cpp
std::string id;
std::string name;
sf::Color nameColor = sf::Color::White;
float scale = 1.f;
float fadeDuration = 0.3f;
std::string typingSoundId;
std::unordered_map<std::string, std::string> expressions;
```

**Methodes publiques / signatures (2) :**
```cpp
static LNCharDef fromJson(const nlohmann::json& j);
nlohmann::json toJson() const;
```

##### `struct win::Gameplay::LNBacklogEntry`

**Membres / champs publics (3) :**
```cpp
std::string speaker;
std::string text;
bool isChoice = false;
```

##### `struct win::Gameplay::LNChoice`

**Membres / champs publics (5) :**
```cpp
std::string text;
std::string gotoLabel;
std::string gotoScene;
std::string condition;
std::vector<std::string> actions;
```

**Methodes publiques / signatures (2) :**
```cpp
nlohmann::json toJson() const;
static LNChoice fromJson(const nlohmann::json& j);
```

##### `struct win::Gameplay::LNLine`

**Membres / champs publics (24) :**
```cpp
struct CharCmd { ... };
std::string speaker;
std::string text;
float textSpeed = -1.f;
std::string bgTextureId;
float bgFadeDur = 0.5f;
std::string playSoundId;
std::string playMusicId;
std::string label;
std::string gotoLabel;
std::string gotoScene;
bool isChoice = false;
std::vector<LNChoice> choices;
std::vector<CharCmd> charCmds;
std::string actionType;
std::string actionParam;
std::string condition;
std::vector<std::string> actions;
std::string typingSoundId;
float lineWrapWidthOverride = -1.f;
float textOffsetX = 0.f;
float textOffsetY = 0.f;
float nameOffsetX = 0.f;
float nameOffsetY = 0.f;
```

**Methodes publiques / signatures (2) :**
```cpp
nlohmann::json toJson() const;
static LNLine fromJson(const nlohmann::json& j);
```

##### `struct win::Gameplay::LNScene`

**Membres / champs publics (2) :**
```cpp
std::string id;
std::vector<LNLine> lines;
```

**Methodes publiques / signatures (2) :**
```cpp
nlohmann::json toJson() const;
static LNScene fromJson(const nlohmann::json& j);
```

##### `struct win::Gameplay::LNConfig`

**Membres / champs publics (25) :**
```cpp
sf::Vector2f virtualSize = {1920.f, 1080.f};
unsigned int fontSize = 24;
unsigned int nameFontSize = 28;
unsigned int choiceFontSize = 24;
sf::Vector2f textBoxPos = {200.f, 800.f};
sf::Vector2f textBoxSize = {1520.f, 220.f};
sf::Vector2f nameBoxPos = {200.f, 740.f};
sf::Vector2f nameBoxSize = {300.f, 50.f};
float paddingX = 30.f;
float paddingY = 20.f;
float textSpeed = 0.03f;
float fastTextSpeed = 0.005f;
bool skipMode = false;
float choiceW = 600.f;
float choiceH = 60.f;
float choiceGap = 15.f;
sf::Color choiceTextColor = sf::Color::White;
std::string fontId;
float defaultLineWrapWidth = -1.f;
float nameTextOffsetX = 0.f;
float nameTextOffsetY = 0.f;
bool autoFocusSpeaker = true;
bool autoGrayOutOthers = true;
float focusScaleMultiplier = 1.05f;
float focusTransitionDuration = 0.3f;
```

**Methodes publiques / signatures (5) :**
```cpp
sf::Color textBoxColor = sf::Color(0, 0, 0, 200);
sf::Color nameBoxColor = sf::Color(0, 0, 0, 230);
sf::Color choiceBgColor = sf::Color(20, 20, 20, 220);
sf::Color choiceHoverColor = sf::Color(80, 80, 150, 240);
sf::Color unfocusedColor = sf::Color(120, 120, 120, 255);
```

##### `struct win::Gameplay::LNActiveChar`

**Membres / champs publics (14) :**
```cpp
std::string id;
std::string currentExpression;
sf::Vector2f position{};
float currentAlpha = 0.f;
float targetAlpha = 255.f;
LNCharPos slot = LNCharPos::Center;
bool flip = false;
float fadeDuration = 0.3f;
float fadeElapsed = 0.f;
float fadeFromAlpha = 0.f;
bool isFading = false;
std::function<void()> fadeCallback;
bool isFocused = true;
sf::Color currentColor = sf::Color::White;
```

**Methodes publiques / signatures (2) :**
```cpp
sf::Sprite sprite = sf::Sprite(getDummyTexture());
LNActiveChar() : sprite(getDummyTexture());
```

##### `class win::Gameplay::LightNovelSystem`

**Methodes publiques / signatures (84) :**
```cpp
LightNovelSystem();
~LightNovelSystem();
void initialize(const LNConfig& cfg, ResourceManager& res, AudioManager& audio, TimerManager& timer, InputManager& input);
void setSaveManager(SaveManager& save);
void setTextBoxTexture(const sf::Texture& texture);
void setNameBoxTexture(const sf::Texture& texture);
void setChoiceTextures(const sf::Texture& normal, const sf::Texture& hover);
void setChoiceNormalTexture(const sf::Texture& texture);
void setChoiceHoverTexture(const sf::Texture& texture);
void setTypingSound(const std::string& soundId);
void setDefaultLineWrapWidth(float width);
void setNamePosition(float offsetX, float offsetY);
void setChoiceFontSize(unsigned int size);
sf::Sprite& getBackgroundSprite();
sf::Sprite& getTextBoxSprite();
sf::Sprite& getNameBoxSprite();
sf::Sprite& getChoiceSpriteNormal();
sf::Sprite& getChoiceSpriteHover();
win::Effects::TextEffect& getTextSystem();
void addScene(const LNScene& scene);
void addScene(const std::string& id, const std::vector<LNLine>& lines);
LNLine& createLine(const std::string& speaker = "", const std::string& text = "");
LNLine::CharCmd& createCharCmd(LNLine& line, const std::string& id, LNCharPos pos, bool show = true, const std::string& expression = "");
void addChoice(LNLine& line, const std::string& text, const std::string& gotoLabel = "", const std::string& gotoScene = "");
void removeScene(const std::string& id);
void clearScenes();
void addCharacter(const LNCharDef& def);
void loadScenesFromJson(const nlohmann::json& j);
bool loadFromFile(const std::string& path);
bool saveToFile(const std::string& path) const;
void startScene(const std::string& sceneId, int startLine = 0);
void nextLine();
void setAutoMode(bool enable);
void setSkipMode(bool enable);
bool isFinished() const;
LNState getState() const;
void setCharacterFadeDuration(const std::string& id, float duration);
void setCharacterExpression(const std::string& id, const std::string& expression, float fadeDuration = -1.f);
void setCharacterAlpha(const std::string& id, uint8_t alpha);
bool isCharacterFading(const std::string& id) const;
void setCharacterFadeCallback(const std::string& id, std::function<void()> callback);
sf::Sprite getCharacterSprite(const std::string& id) const;
sf::Sprite& getCharacterSpriteRef(const std::string& id);
void rollback();
bool canRollback() const;
void clearRollback();
bool saveSlot(int slot);
bool loadSlot(int slot);
bool hasSlot(int slot) const;
LNScene& createScene(const std::string& id);
LNLine& addLine(const std::string& sceneId, const std::string& speaker, const std::string& text);
void loadCharactersFromJson(const nlohmann::json& j);
void loadContentFromJson(const nlohmann::json& j);
void setAutoDelay(float seconds);
bool isAutoMode() const;
void setSkipUnread(bool enable);
bool isLineRead(int idx) const;
nlohmann::json saveReadState() const;
void loadReadState(const nlohmann::json& j);
const std::vector<LNBacklogEntry>& getBacklog() const;
void clearBacklog();
void selectNextChoice();
void selectPreviousChoice();
void confirmChoice();
std::vector<std::string> getVisibleChoiceTexts() const;
void setUiHidden(bool hidden);
bool isUiHidden() const;
void setString(const std::string& name, const std::string& v);
std::string getString(const std::string& name) const;
void setOnEvent(std::function<void(const std::string&)> cb);
void setFlag(const std::string& name, bool value);
bool getFlag(const std::string& name) const;
void setVar(const std::string& name, int value);
int getVar(const std::string& name) const;
void flash(const sf::Color& color, float duration);
void update(float dt);
void render(sf::RenderWindow& window);
void handleEvent(const sf::Event& event, const sf::RenderWindow& window);
void setOnSceneEnd(std::function<void(const std::string&)> cb);
void setOnSceneStart(std::function<void(const std::string&)> cb);
void setOnChoice(std::function<void(int, const LNChoice&)> cb);
void setOnFinished(std::function<void()> cb);
nlohmann::json saveState() const;
void loadState(const nlohmann::json& j);
```

### `win/Gameplay/QuestBoard.hpp` (5549 octets)

```cpp
#include <win/Gameplay/QuestBoard.hpp>
```
- **Namespaces** : `Quest`, `win`

#### Enums

- **`win::Quest::TurnIn`** : `enum class TurnIn`
  - Valeurs (3) : `Automatic`, `Giver`, `Recipient`
- **`win::Quest::Role`** : `enum class Role`
  - Valeurs (3) : `Giver`, `Recipient`, `Target`

#### Classes & Structures

##### `struct win::Quest::IntRange`

**Membres / champs publics (2) :**
```cpp
int min = 1;
int max = 1;
```

##### `struct win::Quest::ObjectiveTemplate`

**Membres / champs publics (5) :**
```cpp
ObjectiveType type = ObjectiveType::Collect;
std::vector<std::string> targets;
IntRange count;
float weight = 1.f;
std::string description;
```

##### `struct win::Quest::RewardTemplate`

**Membres / champs publics (5) :**
```cpp
RewardType type = RewardType::Gold;
std::vector<std::string> targets;
IntRange amount;
int perUnit = 0;
float weight = 1.f;
```

##### `struct win::Quest::CompatibilityRule`

**Membres / champs publics (4) :**
```cpp
Role when = Role::Giver;
std::string value;
Role then = Role::Target;
std::vector<std::string> allowed;
```

##### `struct win::Quest::QuestCombo`

**Membres / champs publics (3) :**
```cpp
std::string giver;
std::string recipient;
std::vector<std::string> targets;
```

##### `struct win::Quest::QuestRecord`

**Membres / champs publics (3) :**
```cpp
std::string id, templateId, name;
QuestState state = QuestState::Rewarded;
double gameHours = 0.0;
```

##### `struct win::Quest::QuestTemplate`

**Membres / champs publics (21) :**
```cpp
std::string id;
std::string name;
std::string description;
QuestType type = QuestType::Dynamic;
int priority = 0;
float weight = 1.f;
std::vector<std::string> givers;
std::vector<std::string> recipients;
TurnIn turnIn = TurnIn::Automatic;
std::vector<ObjectiveTemplate> objectives;
IntRange objectiveCount;
std::vector<RewardTemplate> rewards;
IntRange rewardCount;
std::vector<QuestReward> fixedRewards;
std::vector<QuestCondition> prerequisites;
std::vector<CompatibilityRule> rules;
std::function<bool(const QuestCombo&)> canCombine;
int minDay = 1;
float fromHour = 0.f, toHour = 24.f;
float offerHours = 0.f;
float deadlineHours = 0.f;
```

**Methodes publiques / signatures (1) :**
```cpp
static QuestTemplate fromJson(const nlohmann::json& j);
```

##### `class win::Quest::QuestBoard`

**Methodes publiques / signatures (16) :**
```cpp
QuestBoard(QuestManager& manager, std::string name) : m_manager(&manager), m_name(std::move(name));
void addTemplate(const QuestTemplate& t);
void loadTemplates(const nlohmann::json& array);
void setSlots(int n);
void setRenewal(double everyHours, double atHour = 0.0);
void setSeed(unsigned seed);
void setOnGenerated(std::function<void(Quest&)> cb);
void setOnRefreshed(std::function<void()> cb);
void update(int day, float hour);
void refresh();
Quest* generate(const std::string& templateId, bool force = false);
void setHistoryLimit(size_t limit);
const std::vector<QuestRecord>& history() const;
std::vector<Quest*> getOffers() const;
nlohmann::json toJson() const;
void fromJson(const nlohmann::json& j);
```

### `win/Gameplay/QuestSystem.hpp` (32294 octets)

```cpp
#include <win/Gameplay/QuestSystem.hpp>
```
- **Namespaces** : `Quest`, `win`

#### Enums

- **`win::Quest::QuestState`** : `enum class QuestState`
  - Valeurs (7) : `Locked`, `Available`, `Active`, `Completed`, `Failed`, `Abandoned`, `Rewarded`
- **`win::Quest::QuestType`** : `enum class QuestType`
  - Valeurs (8) : `Main`, `Side`, `Daily`, `Weekly`, `Event`, `Repeatable`, `Dynamic`, `Custom`
- **`win::Quest::ObjectiveType`** : `enum class ObjectiveType`
  - Valeurs (42) : `Collect`, `Reach`, `Timer`, `Talk`, `UseItem`, `Currency`, `Level`, `Score`, `Distance`, `Interact`, `Any`, `Kill`, `Damage`, `Heal`, `Combo`, `Headshot`, `Critical`, `Perfect`, `NoDamage`, `Craft`, `Cook`, `Upgrade`, `Merge`, `Win`, `Lose`, `Rank`, `HighScore`, `Lap`, `Position`, `Overtake`, `Drift`, `Boost`, `Puzzle`, `Hint`, `Mistake`, `TimePuzzle`, `Trade`, `Party`, `Assist`, `Compete`, `Deliver`, `Custom`
- **`win::Quest::RewardType`** : `enum class RewardType`
  - Valeurs (13) : `Experience`, `Gold`, `Item`, `Skill`, `Reputation`, `Quest`, `Title`, `Achievement`, `StatBoost`, `Currency`, `Recipe`, `Key`, `Custom`
- **`win::Quest::ConditionType`** : `enum class ConditionType`
  - Valeurs (20) : `Level`, `QuestComplete`, `QuestActive`, `Reputation`, `HasItem`, `HasSkill`, `KillCount`, `TimeOfDay`, `Random`, `Faction`, `Class`, `Race`, `Gender`, `Stat`, `Gold`, `Party`, `Solo`, `Location`, `Custom`, `GameDay`

#### Classes & Structures

##### `struct win::Quest::QuestObjective`

**Membres / champs publics (16) :**
```cpp
std::string id;
ObjectiveType type = ObjectiveType::Collect;
std::string target;
int required = 1;
int current = 0;
std::string description;
sf::Vector2f position;
float radius = 100.f;
bool optional = false;
bool hidden = false;
float timeLimit = 0.f;
float timeRemaining = 0.f;
std::function<void(int, int)> onProgress;
std::function<void()> onComplete;
std::function<bool()> customCheck;
std::vector<QuestObjective> subObjectives;
```

**Methodes publiques / signatures (6) :**
```cpp
float getProgress() const;
bool isComplete() const;
nlohmann::json toJson() const;
static QuestObjective fromJson(const nlohmann::json& j);
void toIni(CSimpleIniA& ini, const std::string& prefix) const;
static QuestObjective fromIni(CSimpleIniA& ini, const std::string& prefix);
```

##### `struct win::Quest::QuestCondition`

**Membres / champs publics (7) :**
```cpp
ConditionType type = ConditionType::Level;
std::string target;
int value = 0;
int value2 = 0;
std::string strValue;
std::function<bool()> customCheck;
bool inverted = false;
```

**Methodes publiques / signatures (6) :**
```cpp
bool check() const;
bool check(const QuestManager* manager) const;
nlohmann::json toJson() const;
static QuestCondition fromJson(const nlohmann::json& j);
void toIni(CSimpleIniA& ini, const std::string& prefix) const;
static QuestCondition fromIni(CSimpleIniA& ini, const std::string& prefix);
```

##### `struct win::Quest::QuestReward`

**Membres / champs publics (10) :**
```cpp
RewardType type = RewardType::Experience;
std::string target;
int amount = 1;
int minAmount = 1;
int maxAmount = 1;
bool random = false;
float chance = 1.f;
bool isChoice = false;
std::vector<QuestReward> choices;
std::function<void()> customReward;
```

**Methodes publiques / signatures (5) :**
```cpp
void give() const;
nlohmann::json toJson() const;
static QuestReward fromJson(const nlohmann::json& j);
void toIni(CSimpleIniA& ini, const std::string& prefix) const;
static QuestReward fromIni(CSimpleIniA& ini, const std::string& prefix);
```

##### `class win::Quest::QuestPresets`

**Methodes publiques / signatures (21) :**
```cpp
static QuestObjective collect(std::string item, int count);
static QuestObjective reach(sf::Vector2f pos, float radius = 50.f);
static QuestObjective wait(float seconds);
static QuestObjective talkTo(std::string npcId);
static QuestObjective useItem(std::string itemId, int count = 1);
static QuestObjective earnGold(int amount);
static QuestObjective reachLevel(int level);
static QuestObjective reachScore(int score);
static QuestObjective travelDistance(float meters);
static QuestObjective interact(std::string objectId, int count = 1);
static QuestObjective any(std::string name, int count);
static QuestObjective deliver(std::string itemId, std::string toNPC, int count = 1);
static QuestReward giveXP(int amount);
static QuestReward giveGold(int amount);
static QuestReward giveItem(std::string itemId, int count = 1);
static QuestReward unlockAchievement(std::string name);
static QuestReward giveRandomItem(std::string itemId, int min, int max);
static QuestCondition hasItem(std::string itemId, int count = 1);
static QuestCondition hasLevel(int level);
static QuestCondition hasGold(int amount);
static QuestCondition randomChance(int percent);
```

##### `class win::Quest::Quest`

**Membres / champs publics (1) :**
```cpp
template<typename T> T getData(const std::string& key, const T& defaultValue = T;
```

**Methodes publiques / signatures (99) :**
```cpp
Quest() = default;
void setManager(QuestManager* manager);
const std::vector<QuestReward>& getPendingChoices() const;
void setProgressByType(ObjectiveType type, int value);
void updatePosition(const sf::Vector2f& pos);
Quest(const std::string& id, const std::string& name);
const std::string& getId() const;
const std::string& getName() const;
const std::string& getDescription() const;
const std::string& getGiverNPC() const;
const std::string& getTargetNPC() const;
const std::string& getCompletionNPC() const;
QuestType getType() const;
QuestState getState() const;
int getPriority() const;
float getProgress() const;
bool isComplete() const;
bool isFailed() const;
bool isActive() const;
bool isAvailable() const;
void setId(const std::string& id);
void setName(const std::string& name);
void setDescription(const std::string& desc);
void setState(QuestState state);
void setType(QuestType type);
void setPriority(int priority);
void setGiverNPC(const std::string& npc);
void setTargetNPC(const std::string& npc);
void setCompletionNPC(const std::string& npc);
void setTimeLimit(float seconds);
void setAvailableAfter(const std::chrono::system_clock::time_point& time);
void setExpiresAt(const std::chrono::system_clock::time_point& time);
void setMaxRepeat(int max);
void setGameAvailableAfter(double gameHours);
void setGameExpiresAt(double gameHours);
void setGameDuration(float gameHours);
void setGenerated(bool generated);
bool isGenerated() const;
double getGameExpiresAt() const;
double getGameDeadline() const;
void setAutoDetectionEnabled(bool enabled);
void setStartSound(const std::string& soundId);
void setCompleteSound(const std::string& soundId);
void setFailSound(const std::string& soundId);
void setUpdateSound(const std::string& soundId);
const std::string& getStartSound() const;
const std::string& getCompleteSound() const;
const std::string& getFailSound() const;
const std::string& getUpdateSound() const;
Quest& addObjective(const QuestObjective& objective);
Quest& addOptionalObjective(const QuestObjective& objective);
Quest& addSubObjective(int objectiveIndex, const QuestObjective& subObjective);
void updateObjective(const std::string& objectiveId, int amount = 1);
void updateObjectiveByTarget(const std::string& target, int amount = 1);
void updateObjectiveByType(ObjectiveType type, const std::string& target, int amount = 1);
void updateAnyObjective(int amount = 1);
void completeObjective(int index);
void completeCurrentObjective();
const std::vector<QuestObjective>& getObjectives() const;
const std::vector<QuestObjective>& getOptionalObjectives() const;
QuestObjective* getObjective(const std::string& id);
QuestObjective* getCurrentObjective();
int getCurrentObjectiveIndex() const;
Quest& addPrerequisite(const QuestCondition& condition);
Quest& addCompletionCondition(const QuestCondition& condition);
Quest& addFailureCondition(const QuestCondition& condition);
bool checkPrerequisites() const;
bool checkCompletionConditions() const;
bool checkFailureConditions() const;
Quest& addReward(const QuestReward& reward);
Quest& addBonusReward(const QuestReward& reward);
void giveRewards();
void giveBonusRewards();
void start();
void update(float dt);
void complete();
void fail();
void abandon();
void reset();
void repeat();
Quest& onStart(std::function<void(Quest&)> callback);
Quest& onComplete(std::function<void(Quest&)> callback);
Quest& onFail(std::function<void(Quest&)> callback);
Quest& onAbandon(std::function<void(Quest&)> callback);
Quest& onObjectiveUpdate(std::function<void(Quest&, const QuestObjective&)> callback);
Quest& onProgress(std::function<void(Quest&)> callback);
template<typename T> void setData(const std::string& key, const T& value);
bool hasData(const std::string& key) const;
void autoUpdate(float dt);
nlohmann::json toJson() const;
bool loadFromJson(const nlohmann::json& j);
bool saveToJsonFile(const std::string& filePath) const;
bool loadFromJsonFile(const std::string& filePath);
void toIni(CSimpleIniA& ini, const std::string& section = "") const;
bool loadFromIni(CSimpleIniA& ini, const std::string& section = "");
bool saveToIniFile(const std::string& filePath) const;
bool loadFromIniFile(const std::string& filePath);
static Quest fromJson(const nlohmann::json& j);
static Quest fromIni(CSimpleIniA& ini, const std::string& section);
```

##### `class win::Quest::QuestManager`

**Membres / champs publics (1) :**
```cpp
Quest* generateKillQuest(const std::string& enemyType, int count, const sf::Vector2f& area =;
```

**Methodes publiques / signatures (168) :**
```cpp
QuestManager();
~QuestManager();
void setAudioManager(win::AudioManager& audio);
void setRewardHandler(std::function<bool(const QuestReward&, int)> handler);
void setValueProvider(std::function<bool(ConditionType, const std::string&, int&)> provider);
void setTimeOfDay(float hour);
void setGameTime(int day, float hour);
bool hasGameTime() const;
int getGameDay() const;
double getGameHours() const;
bool evaluateCondition(const QuestCondition& condition) const;
void grantReward(const QuestReward& reward);
void notifyItemUsed(const std::string& itemId, int amount = 1);
void notifyItemDelivered(const std::string& itemId, int amount = 1);
void registerQuest(std::unique_ptr<Quest> quest);
void registerQuest(const Quest& quest);
void unregisterQuest(const std::string& id);
Quest* getQuest(const std::string& id);
const Quest* getQuestConst(const std::string& id) const;
bool hasQuest(const std::string& id) const;
void clearQuests();
const std::vector<Quest*>& getActiveQuests() const;
const std::vector<Quest*>& getCompletedQuests() const;
const std::vector<Quest*>& getAvailableQuests() const;
const std::vector<Quest*>& getFailedQuests() const;
std::vector<Quest*> getQuestsByGiver(const std::string& npcId);
std::vector<Quest*> getQuestsByType(QuestType type);
std::vector<Quest*> getQuestsByState(QuestState state);
bool startQuest(const std::string& id);
bool completeQuest(const std::string& id);
bool failQuest(const std::string& id);
bool abandonQuest(const std::string& id);
void updateObjective(const std::string& questId, const std::string& objectiveId, int amount = 1);
void updateObjectiveByTarget(const std::string& target, int amount = 1);
void updateObjectiveByType(ObjectiveType type, const std::string& target, int amount = 1);
void updateAnyObjective(int amount = 1);
std::vector<Quest*> getQuestsFromNPC(const std::string& npcId);
void talkToNPC(const std::string& npcId);
bool canTurnInQuest(const std::string& questId, const std::string& npcId);
void turnInQuest(const std::string& questId, const std::string& npcId);
void setPlayerLevel(int level);
void addPlayerGold(int amount);
void addPlayerScore(int amount);
void addPlayerDistance(float meters);
void addReputation(const std::string& faction, int amount);
void addKillCount(const std::string& enemyType, int amount = 1);
void addItemCount(const std::string& itemId, int amount = 1);
void addInteractCount(const std::string& objectId, int amount = 1);
void removeItemCount(const std::string& itemId, int amount = 1);
void learnSkill(const std::string& skillId);
void addCustomStat(const std::string& statName, int amount = 1);
void setPlayerFaction(const std::string& faction);
void setPlayerClass(const std::string& playerClass);
void setPlayerRace(const std::string& race);
void setPlayerPosition(const sf::Vector2f& pos);
void setInParty(bool inParty);
int getReputation(const std::string& faction) const;
int getPlayerLevel() const;
int getPlayerGold() const;
int getKillCount(const std::string& enemyType) const;
int getItemCount(const std::string& itemId) const;
int getInteractCount(const std::string& objectId) const;
int getCustomStat(const std::string& statName) const;
bool hasSkill(const std::string& skillId) const;
Quest* generateCollectQuest(const std::string& itemId, int count);
Quest* generateDeliveryQuest(const std::string& fromNPC, const std::string& toNPC);
Quest* generateEscortQuest(const std::string& npcId, const sf::Vector2f& destination);
Quest* generateCustomQuest(const std::string& id, const std::string& name, std::function<void(Quest&)> builder);
void resetDailyQuests();
void resetWeeklyQuests();
bool canStartDaily(const std::string& questId) const;
bool canStartWeekly(const std::string& questId) const;
bool saveToFile(const std::string& filePath);
bool loadFromFile(const std::string& filePath);
bool savePlayerProgress(const std::string& filePath);
bool loadPlayerProgress(const std::string& filePath);
nlohmann::json toJson() const;
void fromJson(const nlohmann::json& j);
bool saveToIniFile(const std::string& filePath);
bool loadFromIniFile(const std::string& filePath);
bool savePlayerProgressToIni(const std::string& filePath);
bool loadPlayerProgressFromIni(const std::string& filePath);
void toIni(CSimpleIniA& ini) const;
void fromIni(CSimpleIniA& ini);
std::string exportToJsonString() const;
bool importFromJsonString(const std::string& jsonString);
std::string exportToIniString() const;
bool importFromIniString(const std::string& iniString);
bool exportToFile(const std::string& filePath);
bool importFromFile(const std::string& filePath);
void update(float dt);
void autoUpdate(float dt);
void setOnQuestStarted(std::function<void(Quest&)> cb);
void setOnQuestCompleted(std::function<void(Quest&)> cb);
void setOnQuestFailed(std::function<void(Quest&)> cb);
void setOnQuestAbandoned(std::function<void(Quest&)> cb);
void setOnObjectiveUpdated(std::function<void(Quest&, const QuestObjective&)> cb);
void setOnQuestProgress(std::function<void(Quest&)> cb);
size_t getActiveCount() const;
size_t getCompletedCount() const;
size_t getAvailableCount() const;
size_t getTotalCount() const;
void printQuestLog() const;
void resetAll();
void createQuest(const std::string& id, const std::string& name);
void deleteQuest(const std::string& id);
void setQuestDescription(const std::string& questId, const std::string& description);
void setQuestType(const std::string& questId, QuestType type);
void setQuestPriority(const std::string& questId, int priority);
void setQuestTimeLimit(const std::string& questId, float seconds);
void setQuestMaxRepeat(const std::string& questId, int maxRepeat);
void setQuestAutoDetection(const std::string& questId, bool enabled);
void setQuestGiver(const std::string& questId, const std::string& npcId);
void setQuestTargetNPC(const std::string& questId, const std::string& npcId);
void setQuestCompletionNPC(const std::string& questId, const std::string& npcId);
void addObjective(const std::string& questId, ObjectiveType type, const std::string& target, int required);
void addObjective(const std::string& questId, const QuestObjective& objective);
void addOptionalObjective(const std::string& questId, ObjectiveType type, const std::string& target, int required);
void addReachObjective(const std::string& questId, const sf::Vector2f& position, float radius = 50.f);
void addTalkObjective(const std::string& questId, const std::string& npcId);
void addCollectObjective(const std::string& questId, const std::string& itemId, int count);
void addKillObjective(const std::string& questId, const std::string& enemyType, int count);
void addDeliverObjective(const std::string& questId, const std::string& itemId, const std::string& toNPC, int count);
void addTimerObjective(const std::string& questId, float seconds);
void addUseItemObjective(const std::string& questId, const std::string& itemId, int count);
void addInteractObjective(const std::string& questId, const std::string& objectId, int count);
void addDistanceObjective(const std::string& questId, float meters);
void addReward(const std::string& questId, RewardType type, const std::string& target, int amount);
void addRewardXP(const std::string& questId, int amount);
void addRewardGold(const std::string& questId, int amount);
void addRewardItem(const std::string& questId, const std::string& itemId, int count = 1);
void addRewardSkill(const std::string& questId, const std::string& skillId);
void addRewardQuest(const std::string& questId, const std::string& nextQuestId);
void addRewardReputation(const std::string& questId, const std::string& faction, int amount);
void addRewardRandomItem(const std::string& questId, const std::string& itemId, int minCount, int maxCount);
void addRewardChoice(const std::string& questId, const std::vector<QuestReward>& choices);
void addPrerequisite(const std::string& questId, ConditionType type, const std::string& target, int value);
void addPrerequisiteLevel(const std::string& questId, int level);
void addPrerequisiteQuest(const std::string& questId, const std::string& requiredQuestId);
void addPrerequisiteItem(const std::string& questId, const std::string& itemId, int count = 1);
void addPrerequisiteSkill(const std::string& questId, const std::string& skillId);
void addPrerequisiteReputation(const std::string& questId, const std::string& faction, int amount);
void addPrerequisiteGold(const std::string& questId, int amount);
void addPrerequisiteClass(const std::string& questId, const std::string& className);
void addPrerequisiteRace(const std::string& questId, const std::string& race);
void addPrerequisiteFaction(const std::string& questId, const std::string& faction);
void addPrerequisiteStat(const std::string& questId, const std::string& statName, int value);
void addPrerequisiteKillCount(const std::string& questId, const std::string& enemyType, int count);
void addFailureCondition(const std::string& questId, ConditionType type, const std::string& target, int value);
void setQuestStartSound(const std::string& questId, const std::string& soundId);
void setQuestCompleteSound(const std::string& questId, const std::string& soundId);
void setQuestFailSound(const std::string& questId, const std::string& soundId);
void setQuestUpdateSound(const std::string& questId, const std::string& soundId);
void onQuestStart(const std::string& questId, std::function<void(Quest&)> callback);
void onQuestComplete(const std::string& questId, std::function<void(Quest&)> callback);
void onQuestFail(const std::string& questId, std::function<void(Quest&)> callback);
void onQuestAbandon(const std::string& questId, std::function<void(Quest&)> callback);
void onQuestProgress(const std::string& questId, std::function<void(Quest&)> callback);
void onObjectiveUpdate(const std::string& questId, std::function<void(Quest&, const QuestObjective&)> callback);
void startQuestNow(const std::string& questId);
void completeQuestNow(const std::string& questId);
void failQuestNow(const std::string& questId);
void abandonQuestNow(const std::string& questId);
bool isQuestActive(const std::string& questId) const;
bool isQuestCompleted(const std::string& questId) const;
bool isQuestAvailable(const std::string& questId) const;
bool isQuestFailed(const std::string& questId) const;
bool isQuestLocked(const std::string& questId) const;
```

##### `class win::Quest::QuestViewer`

**Methodes publiques / signatures (22) :**
```cpp
QuestViewer();
~QuestViewer() = default;
void setManager(QuestManager& manager);
void setFont(const sf::Font& font);
void setPosition(const sf::Vector2f& pos);
void setSize(const sf::Vector2f& size);
void show();
void hide();
void toggle();
bool isVisible() const;
void setShowCompleted(bool show);
void setSearchFilter(const std::string& filter);
void setTypeFilter(QuestType type);
void clearTypeFilter();
void refreshList();
void selectNext();
void selectPrevious();
void selectQuest(int index);
Quest* getSelectedQuest() const;
void handleEvent(const sf::Event& event, const sf::Vector2f& mousePos);
void update(float dt);
void render(sf::RenderWindow& window);
```

### `win/Gameplay/RPGCore.hpp` (25627 octets)

```cpp
#include <win/Gameplay/RPGCore.hpp>
```
- **Namespaces** : `RPG`, `Stat`, `win`

#### Enums

- **`win::RPG::ModType`** : `enum class ModType`
  - Valeurs (4) : `Flat`, `PercentAdd`, `PercentMult`, `Override`
- **`win::RPG::StackMode`** : `enum class StackMode`
  - Valeurs (4) : `RefreshDuration`, `AddDuration`, `Stack`, `Ignore`
- **`win::RPG::ApplyResult`** : `enum class ApplyResult`
  - Valeurs (6) : `Applied`, `Refreshed`, `Stacked`, `Ignored`, `Resisted`, `Unknown`
- **`win::RPG::UseEffectType`** : `enum class UseEffectType`
  - Valeurs (5) : `RestoreResource`, `ApplyStatus`, `AddXP`, `AddGold`, `Custom`
- **`win::RPG::TargetType`** : `enum class TargetType`
  - Valeurs (5) : `None`, `Self`, `Enemy`, `Ally`, `Ground`
- **`win::RPG::AbilityEffectType`** : `enum class AbilityEffectType`
  - Valeurs (7) : `Damage`, `Heal`, `RestoreResource`, `DrainResource`, `ApplyStatus`, `DispelTag`, `Custom`
- **`win::RPG::EffectTarget`** : `enum class EffectTarget`
  - Valeurs (2) : `Target`, `Self`
- **`win::RPG::UseResult`** : `enum class UseResult`
  - Valeurs (14) : `Ok`, `CastStarted`, `UnknownAbility`, `NotLearned`, `SkillLocked`, `OnCooldown`, `GlobalCooldown`, `NotEnoughResource`, `Casting`, `Stunned`, `Silenced`, `NoTarget`, `OutOfRange`, `Dead`

#### Classes & Structures

##### `struct win::RPG::Modifier`

**Membres / champs publics (8) :**
```cpp
std::string id;
std::string stat;
ModType type = ModType::Flat;
float value = 0.f;
std::string source;
float duration = -1.f;
float remaining = -1.f;
int priority = 0;
```

**Methodes publiques / signatures (2) :**
```cpp
nlohmann::json toJson() const;
static Modifier fromJson(const nlohmann::json& j);
```

##### `struct win::RPG::LevelCurve`

**Membres / champs publics (3) :**
```cpp
float baseXP = 100.f;
float exponent = 1.5f;
int maxLevel = 100;
```

**Methodes publiques / signatures (1) :**
```cpp
long long xpForNext(int level) const;
```

##### `struct win::RPG::ResourceRule`

**Enums imbriques :**
- `When` : `Always`, `Below`, `Above`

**Membres / champs publics (7) :**
```cpp
std::string id;
std::string resource;
float perSecond = 0.f;
When when = When::Always;
std::string watched;
float ratio = 0.f;
std::function<bool()> condition;
```

##### `class win::RPG::StatSheet`

**Methodes publiques / signatures (43) :**
```cpp
void setBase(const std::string& stat, float value);
float getBase(const std::string& stat) const;
void addBase(const std::string& stat, float delta);
float get(const std::string& stat) const;
bool has(const std::string& stat) const;
void setLimits(const std::string& stat, float minValue, float maxValue);
std::string addModifier(Modifier mod);
std::string addModifier(const std::string& stat, ModType type, float value, const std::string& source = "", float duration = -1.f, int priority = 0);
bool removeModifier(const std::string& id);
int removeModifiersFromSource(const std::string& source);
int removeModifiersWithPrefix(const std::string& sourcePrefix);
const std::vector<Modifier>& modifiers() const;
void defineResource(const std::string& name, const std::string& maxStat, const std::string& regenStat = "", bool startFull = true);
bool hasResource(const std::string& name) const;
float getResource(const std::string& name) const;
float getResourceMax(const std::string& name) const;
float getResourceRatio(const std::string& name) const;
void setResource(const std::string& name, float value);
float modifyResource(const std::string& name, float delta);
bool spendResource(const std::string& name, float amount);
void fillResource(const std::string& name);
bool isDepleted(const std::string& name) const;
void addResourceRule(ResourceRule rule);
bool removeResourceRule(const std::string& id);
void clearResourceRules();
void setLevelCurve(const LevelCurve& curve);
void setGrowth(const std::string& stat, float gainPerLevel);
void setFillOnLevelUp(bool fill);
int getLevel() const;
long long getXP() const;
long long getXPToNext() const;
int addXP(long long amount);
void setLevel(int level);
void update(float dt);
void onResourceChanged(std::function<void(const std::string&, float, float)> cb);
void onResourceDepleted(std::function<void(const std::string&)> cb);
void onLevelUp(std::function<void(int)> cb);
void onStatChanged(std::function<void(const std::string&, float, float)> cb);
void applyEquipment(Inventory::EquipmentSystem& equipment);
void syncToEntity(Entity& entity) const;
void syncFromEntity(const Entity& entity);
nlohmann::json toJson() const;
void fromJson(const nlohmann::json& j);
```

##### `struct win::RPG::StatModDef`

**Membres / champs publics (3) :**
```cpp
std::string stat;
ModType type = ModType::Flat;
float valuePerStack = 0.f;
```

##### `struct win::RPG::StatusEffectDef`

**Membres / champs publics (14) :**
```cpp
std::string id;
std::string name;
std::string description;
float duration = 5.f;
int maxStacks = 1;
StackMode stackMode = StackMode::RefreshDuration;
float tickInterval = 0.f;
float tickAmount = 0.f;
std::string tickResource = "health";
std::vector<StatModDef> modifiers;
std::vector<std::string> tags;
std::vector<std::string> flags;
bool positive = false;
bool dispellable = true;
```

**Methodes publiques / signatures (2) :**
```cpp
nlohmann::json toJson() const;
static StatusEffectDef fromJson(const nlohmann::json& j);
```

##### `class win::RPG::StatusEffectLibrary`

**Methodes publiques / signatures (5) :**
```cpp
void add(const StatusEffectDef& def);
const StatusEffectDef* get(const std::string& id) const;
size_t size() const;
bool loadFromJson(const nlohmann::json& j);
bool loadFromFile(const std::string& path);
```

##### `class win::RPG::StatusEffects`

**Membres / champs publics (1) :**
```cpp
struct Instance { ... };
```

**Methodes publiques / signatures (24) :**
```cpp
StatusEffects(StatSheet& sheet, const StatusEffectLibrary& library) : m_sheet(&sheet), m_lib(&library);
ApplyResult apply(const std::string& effectId, const std::string& sourceId = "", float durationOverride = -1.f);
bool remove(const std::string& effectId);
int dispelTag(const std::string& tag);
int dispelNegative();
int dispelPositive();
void clear();
bool has(const std::string& effectId) const;
int getStacks(const std::string& effectId) const;
float getRemaining(const std::string& effectId) const;
bool hasFlag(const std::string& flag) const;
bool hasTag(const std::string& tag) const;
bool isStunned() const;
bool isSilenced() const;
bool isRooted() const;
const std::vector<Instance>& active() const;
void addImmunity(const std::string& idOrTag);
void removeImmunity(const std::string& idOrTag);
void update(float dt);
nlohmann::json toJson() const;
void fromJson(const nlohmann::json& j);
void onApplied(std::function<void(const StatusEffectDef&, const Instance&)> cb);
void onExpired(std::function<void(const StatusEffectDef&)> cb);
void onTick(std::function<void(const StatusEffectDef&, float)> cb);
```

##### `struct win::RPG::UseEffect`

**Membres / champs publics (3) :**
```cpp
UseEffectType type = UseEffectType::RestoreResource;
std::string key;
float amount = 0.f;
```

**Methodes publiques / signatures (2) :**
```cpp
nlohmann::json toJson() const;
static UseEffect fromJson(const nlohmann::json& j);
```

##### `struct win::RPG::ItemDef`

**Membres / champs publics (3) :**
```cpp
Inventory::Item item;
std::vector<UseEffect> useEffects;
std::string category;
```

##### `class win::RPG::ItemDatabase`

**Methodes publiques / signatures (14) :**
```cpp
void add(ItemDef def);
bool has(const std::string& id) const;
const ItemDef* get(const std::string& id) const;
size_t size() const;
std::optional<Inventory::Item> create(const std::string& id, int quantity = 1) const;
void install();
static void uninstall();
bool give(Inventory::Inventory& inventory, const std::string& id, int quantity = 1) const;
bool applyUse(const std::string& itemId, StatSheet* sheet, StatusEffects* effects = nullptr, Inventory::Inventory* inventory = nullptr) const;
bool useFromInventory(Inventory::Inventory& inventory, int index, StatSheet* sheet, StatusEffects* effects = nullptr) const;
void onCustomUse(std::function<void(const std::string&, const Inventory::Item&)> cb);
bool loadFromJson(const nlohmann::json& j);
bool loadFromFile(const std::string& path);
nlohmann::json toJson() const;
```

##### `struct win::RPG::AbilityTarget`

**Membres / champs publics (4) :**
```cpp
StatSheet* sheet = nullptr;
StatusEffects* effects = nullptr;
sf::Vector2f position{0.f, 0.f};
void* userData = nullptr;
```

##### `struct win::RPG::AbilityEffect`

**Membres / champs publics (10) :**
```cpp
AbilityEffectType type = AbilityEffectType::Damage;
EffectTarget target = EffectTarget::Target;
float amount = 0.f;
std::string scaleStat;
float scaleCoeff = 0.f;
std::string damageType = "physical";
std::string key;
float radius = 0.f;
bool canCrit = true;
std::function<void(AbilityContext&)> custom;
```

##### `struct win::RPG::AbilityDef`

**Membres / champs publics (18) :**
```cpp
std::string id;
std::string name;
std::string description;
std::string iconId;
std::string resource = "mana";
float cost = 0.f;
float cooldown = 0.f;
float castTime = 0.f;
float range = 0.f;
TargetType targeting = TargetType::Enemy;
int maxCharges = 1;
bool usesGlobalCooldown = true;
bool interruptible = true;
bool moveWhileCasting = false;
bool usableWhenDead = false;
std::string skillId;
std::vector<std::string> tags;
std::vector<AbilityEffect> effects;
```

##### `struct win::RPG::DamageInfo`

**Membres / champs publics (4) :**
```cpp
float raw = 0.f;
float finalAmount = 0.f;
bool crit = false;
std::string type;
```

##### `struct win::RPG::AbilityEffectEvent`

**Membres / champs publics (6) :**
```cpp
std::string abilityId;
AbilityEffectType type = AbilityEffectType::Damage;
AbilityTarget* target = nullptr;
float amount = 0.f;
bool crit = false;
std::string damageType;
```

##### `struct win::RPG::AbilityContext`

**Membres / champs publics (5) :**
```cpp
class AbilityUser* user = nullptr; { ... };
const AbilityDef* ability = nullptr;
AbilityTarget target;
std::vector<AbilityTarget> area;
sf::Vector2f direction{0.f, 0.f};
```

##### `class win::RPG::AbilityLibrary`

**Methodes publiques / signatures (9) :**
```cpp
using DamageFormula = std::function<float(const StatSheet*, const StatSheet*, float raw, const std::string& type, bool crit)>;
void add(const AbilityDef& def);
const AbilityDef* get(const std::string& id) const;
size_t size() const;
void setDamageFormula(DamageFormula f);
const DamageFormula& damageFormula() const;
static float defaultFormula(const StatSheet* attacker, const StatSheet* defender, float raw, const std::string& type, bool crit);
bool loadFromJson(const nlohmann::json& j);
bool loadFromFile(const std::string& path);
```

##### `class win::RPG::AbilityUser`

**Membres / champs publics (2) :**
```cpp
UseResult canUse(const std::string& abilityId, const AbilityContext& ctx =;
UseResult use(const std::string& abilityId, AbilityContext ctx =;
```

**Methodes publiques / signatures (27) :**
```cpp
AbilityUser(StatSheet& sheet, StatusEffects* effects, const AbilityLibrary& library) : m_lib(&library), m_sheet(&sheet), m_effects(effects);
bool learn(const std::string& abilityId);
void forget(const std::string& abilityId);
bool knows(const std::string& abilityId) const;
const std::vector<std::string>& known() const;
void update(float dt);
void interrupt();
void notifyMoved();
bool isCasting() const;
const std::string& castingAbility() const;
float castProgress() const;
float cooldownRemaining(const std::string& abilityId) const;
int charges(const std::string& abilityId) const;
float globalCooldownRemaining() const;
void setPosition(const sf::Vector2f& p);
const sf::Vector2f& position() const;
void setGlobalCooldown(float seconds);
void setSeed(unsigned seed);
std::mt19937& rng();
StatSheet& sheet();
StatusEffects* effects();
void setSkillCheck(std::function<bool(const std::string&)> f);
void onUsed(std::function<void(const std::string&)> cb);
void onCastStart(std::function<void(const std::string&, float)> cb);
void onCastInterrupted(std::function<void(const std::string&)> cb);
void onDamage(std::function<void(const DamageInfo&, AbilityTarget&)> cb);
void onEffect(std::function<void(const AbilityEffectEvent&)> cb);
```

##### `struct win::RPG::LootEntry`

**Membres / champs publics (8) :**
```cpp
std::string itemId;
std::string tableRef;
float weight = 1.f;
int minQty = 1;
int maxQty = 1;
int minLevel = 0;
int maxLevel = 9999;
float luckBias = 0.f;
```

##### `struct win::RPG::LootTable`

**Membres / champs publics (7) :**
```cpp
std::string id;
int rollsMin = 1;
int rollsMax = 1;
std::vector<LootEntry> entries;
std::vector<LootEntry> guaranteed;
int goldMin = 0;
int goldMax = 0;
```

##### `struct win::RPG::LootResult`

**Membres / champs publics (2) :**
```cpp
std::vector<std::pair<std::string, int>> items;
int gold = 0;
```

##### `class win::RPG::LootRoller`

**Methodes publiques / signatures (7) :**
```cpp
void add(const LootTable& table);
bool has(const std::string& id) const;
void setSeed(unsigned seed);
LootResult roll(const std::string& tableId, int level = 1, float luck = 0.f);
std::vector<std::pair<std::string, int>> give(const LootResult& result, Inventory::Inventory& inventory, const ItemDatabase* db = nullptr);
bool loadFromJson(const nlohmann::json& j);
bool loadFromFile(const std::string& path);
```

### `win/Gameplay/SkillTree.hpp` (22475 octets)

```cpp
#include <win/Gameplay/SkillTree.hpp>
```
- **Namespaces** : `Inventory`, `win`

#### Enums

- **`win::SkillEffectType`** : `enum class SkillEffectType`
  - Valeurs (5) : `FlatBonus`, `PercentBonus`, `Multiplier`, `UnlockFeature`, `Custom`
- **`win::SkillTarget`** : `enum class SkillTarget`
  - Valeurs (5) : `Self`, `Team`, `Entity`, `Global`, `Skill`

#### Classes & Structures

##### `class win::SkillEffect`

**Methodes publiques / signatures (27) :**
```cpp
SkillEffect() = default;
SkillEffectType getType() const;
const std::string& getTarget() const;
float getValue() const;
float getEffectiveValue() const;
float getMinValue() const;
float getMaxValue() const;
bool isRandom() const;
int getStackLimit() const;
SkillTarget getTargetType() const;
SkillEffect& setType(SkillEffectType type);
SkillEffect& setTarget(const std::string& target);
SkillEffect& setValue(float value);
SkillEffect& setMinValue(float value);
SkillEffect& setMaxValue(float value);
SkillEffect& setRandom(bool random);
SkillEffect& setStackLimit(int limit);
SkillEffect& setTargetType(SkillTarget target);
SkillEffect& setCustom(std::function<void(void*)> cb);
void apply(void* userData = nullptr) const;
nlohmann::json toJson() const;
static SkillEffect fromJson(const nlohmann::json& j);
static SkillEffect flat(const std::string& target, float value);
static SkillEffect percent(const std::string& target, float value);
static SkillEffect multiplier(const std::string& target, float value);
static SkillEffect random(const std::string& target, float minVal, float maxVal);
static SkillEffect custom(std::function<void(void*)> cb);
```

##### `class win::SkillCondition`

**Methodes publiques / signatures (23) :**
```cpp
SkillCondition() = default;
const std::string& getType() const;
const std::string& getTarget() const;
int getIntValue() const;
float getFloatValue() const;
SkillCondition& setType(const std::string& type);
SkillCondition& setTarget(const std::string& target);
SkillCondition& setIntValue(int value);
SkillCondition& setFloatValue(float value);
SkillCondition& setCustom(std::function<bool()> cb);
bool check() const;
bool checkCustom() const;
nlohmann::json toJson() const;
static SkillCondition fromJson(const nlohmann::json& j);
static SkillCondition level(int lvl);
static SkillCondition points(int pts);
static SkillCondition skill(const std::string& skillId);
static SkillCondition skillLevel(const std::string& skillId, int level);
static SkillCondition gold(int amount);
static SkillCondition quest(const std::string& questId);
static SkillCondition kill(const std::string& enemyType, int count);
static SkillCondition time(float hours);
static SkillCondition custom(std::function<bool()> cb);
```

##### `class win::SkillCost`

**Methodes publiques / signatures (17) :**
```cpp
SkillCost() = default;
int getSkillPoints() const;
int getGold() const;
int getLevel() const;
const std::unordered_map<std::string, int>& getItems() const;
const std::string& getRequiredQuest() const;
SkillCost& setSkillPoints(int points);
SkillCost& setGold(int gold);
SkillCost& setLevel(int level);
SkillCost& addItem(const std::string& itemId, int quantity);
SkillCost& setRequiredQuest(const std::string& questId);
nlohmann::json toJson() const;
static SkillCost fromJson(const nlohmann::json& j);
static SkillCost points(int pts);
static SkillCost gold(int amount);
static SkillCost level(int lvl);
static SkillCost item(const std::string& itemId, int quantity);
```

##### `class win::Skill`

**Enums imbriques :**
- `Type` : `Passive`, `Active`, `Toggle`, `Upgrade`, `Threshold`, `Mastery`

**Methodes publiques / signatures (63) :**
```cpp
Skill() = default;
Skill(const std::string& id, const std::string& name);
const std::string& getId() const;
const std::string& getName() const;
const std::string& getDescription() const;
const std::string& getFlavorText() const;
const std::string& getIconId() const;
Type getType() const;
const std::vector<SkillEffect>& getEffects() const;
const std::vector<SkillCondition>& getConditions() const;
const std::vector<std::string>& getPrerequisites() const;
const std::vector<std::string>& getChildren() const;
const SkillCost& getCost() const;
int getMaxLevel() const;
int getCurrentLevel() const;
float getCooldown() const;
float getCurrentCooldown() const;
const sf::Vector2f& getPosition() const;
const sf::Color& getColor() const;
const std::string& getSoundId() const;
bool isUnlocked() const;
bool isMaxLevel() const;
bool isOnCooldown() const;
bool isActive() const;
bool isVisible() const;
bool isNew() const;
bool isToggle() const;
bool isActiveSkill() const;
bool isPassive() const;
bool isMastery() const;
Skill& setId(const std::string& id);
Skill& setName(const std::string& name);
Skill& setDescription(const std::string& desc);
Skill& setFlavorText(const std::string& text);
Skill& setIcon(const std::string& iconId);
Skill& setType(Type type);
Skill& setCost(const SkillCost& cost);
Skill& setMaxLevel(int level);
Skill& setCooldown(float seconds);
Skill& setPosition(float x, float y);
Skill& setColor(const sf::Color& color);
Skill& setSound(const std::string& soundId);
Skill& setVisible(bool visible);
Skill& setNew(bool isNew);
Skill& addEffect(const SkillEffect& effect);
Skill& addCondition(const SkillCondition& condition);
Skill& addPrerequisite(const std::string& skillId);
Skill& addChild(const std::string& skillId);
Skill& onLearn(std::function<void(Skill&, int)> cb);
Skill& onUpgrade(std::function<void(Skill&, int, int)> cb);
Skill& onActivate(std::function<void(Skill&)> cb);
Skill& onDeactivate(std::function<void(Skill&)> cb);
bool canLearn(const std::vector<std::string>& ownedSkills, int playerLevel, int availablePoints, int gold) const;
bool learn();
bool upgrade();
bool activate();
bool deactivate();
void updateCooldown(float dt);
void reset();
void setLevelUnchecked(int level, bool active);
nlohmann::json toJson() const;
void fromJson(const nlohmann::json& j);
static Skill create(const std::string& id, const std::string& name);
```

##### `struct win::PlayerSkillStats`

**Membres / champs publics (12) :**
```cpp
int level = 1;
int totalPoints = 0;
int spentPoints = 0;
int gold = 0;
float playTimeHours = 0.f;
std::unordered_map<std::string, int> kills;
std::unordered_map<std::string, int> questsCompleted;
std::unordered_map<std::string, int> itemsCollected;
std::unordered_map<std::string, float> customStats;
std::string playerClass;
std::string race;
std::string faction;
```

**Methodes publiques / signatures (3) :**
```cpp
void reset();
nlohmann::json toJson() const;
void fromJson(const nlohmann::json& j);
```

##### `class win::SkillTree`

**Methodes publiques / signatures (74) :**
```cpp
SkillTree() = default;
~SkillTree() = default;
void setInventory(win::Inventory::Inventory& inv);
void setConditionHandler(std::function<bool(const SkillCondition&)> h);
bool checkCondition(const SkillCondition& cond) const;
nlohmann::json saveProgress() const;
bool loadProgress(const nlohmann::json& j);
float computeStat(const std::string& target, float base) const;
void setName(const std::string& name);
void setVersion(const std::string& version);
void clear();
Skill& addSkill(const std::string& id, const std::string& name);
bool addRoot(const std::string& skillId);
bool addConnection(const std::string& from, const std::string& to);
bool setRoots(const std::vector<std::string>& rootIds);
bool loadFromFile(const std::string& filePath);
bool saveToFile(const std::string& filePath) const;
bool loadFromJson(const nlohmann::json& j);
nlohmann::json toJson() const;
PlayerSkillStats& getStats();
const PlayerSkillStats& getStats() const;
void setStats(const PlayerSkillStats& stats);
void addKill(const std::string& enemyType, int count = 1);
void addQuestCompleted(const std::string& questId);
void addItemCollected(const std::string& itemId, int count = 1);
void addGold(int amount);
void addPlayTime(float dt);
void setLevel(int level);
void setPlayerClass(const std::string& className);
void setRace(const std::string& race);
void setFaction(const std::string& faction);
void setCustomStat(const std::string& key, float value);
float getCustomStat(const std::string& key) const;
void addPoints(int amount);
void removePoints(int amount);
void setTotalPoints(int points);
int getTotalPoints() const;
int getSpentPoints() const;
int getAvailablePoints() const;
int getPlayerLevel() const;
int getPlayerGold() const;
bool canLearn(const std::string& skillId) const;
bool canUpgrade(const std::string& skillId) const;
bool learnSkill(const std::string& skillId);
bool upgradeSkill(const std::string& skillId);
bool activateSkill(const std::string& skillId);
bool deactivateSkill(const std::string& skillId);
void reset();
void resetTree();
Skill* getSkill(const std::string& id);
const Skill* getSkill(const std::string& id) const;
bool hasSkill(const std::string& id) const;
int getSkillLevel(const std::string& id) const;
float getSkillCooldown(const std::string& id) const;
bool isSkillOnCooldown(const std::string& id) const;
const std::vector<std::string>& getLearnedSkills() const;
const std::unordered_map<std::string, Skill>& getAllSkills() const;
const std::vector<std::string>& getRootSkills() const;
std::vector<std::string> getAvailableSkills() const;
float getCompletionPercentage() const;
size_t getSkillCount() const;
float getEffectValue(const std::string& target, SkillEffectType type = SkillEffectType::FlatBonus) const;
std::vector<SkillEffect> getEffectsByTarget(const std::string& target) const;
std::vector<SkillEffect> getEffectsByType(SkillEffectType type) const;
void applyAllEffects();
void applyEffect(const SkillEffect& effect);
void update(float dt);
void onSkillLearned(std::function<void(const std::string&, int)> cb);
void onSkillUpgraded(std::function<void(const std::string&, int, int)> cb);
void onSkillActivated(std::function<void(const std::string&, float)> cb);
void onEffectApplied(std::function<void(const SkillEffect&)> cb);
void onPointsChanged(std::function<void(int, int)> cb);
void print() const;
void validate() const;
```

##### `class win::SkillTreeView`

**Methodes publiques / signatures (21) :**
```cpp
SkillTreeView();
~SkillTreeView() = default;
void setTree(SkillTree& tree);
void setFont(sf::Font& font);
void setPosition(const sf::Vector2f& pos);
void setSize(const sf::Vector2f& size);
void show();
void hide();
void toggle();
bool isVisible() const;
void setZoom(float zoom);
void setViewOffset(const sf::Vector2f& offset);
void centerOnNode(const std::string& skillId);
void resetView();
void setOnLearn(std::function<void(const std::string&)> cb);
void setOnUpgrade(std::function<void(const std::string&)> cb);
void setOnClose(std::function<void()> cb);
bool learnOrUpgradeSelected();
void handleEvent(const sf::Event& event, const sf::Vector2f& mousePos);
void update(float dt);
void render(sf::RenderWindow& window);
```

## UI — Interface Utilisateur : HUD, Boutons, DebugOverlay, Navigation

### Guide & Test d'apprentissage complet — UI

`HUD` (TGUI), `Button`, `DebugOverlay` et `NavigationSystem` fournissent les outils d'interface de jeu.
Pour des **logiciels de bureau** ou des outils internes, tu peux utiliser directement **ImGui-SFML** qui est deja initialise dans `win::RenderWindow::engineRun()`.

### `win/UI/Button.hpp` (10861 octets)

```cpp
#include <win/UI/Button.hpp>
```
- **Namespaces** : `detail`, `win`

#### Enums

- **`win::HoverEffect`** : `enum class HoverEffect`
  - Valeurs (4) : `None`, `ColorDim`, `TextureChange`, `Shader`

#### Classes & Structures

##### `struct win::detail::HoverToken`

**Membres / champs publics (1) :**
```cpp
bool on = false;
```

**Methodes publiques / signatures (5) :**
```cpp
HoverToken() = default;
HoverToken(const HoverToken&);
HoverToken& operator=(const HoverToken&);
~HoverToken();
void set(bool value);
```

##### `class win::Button`

**Methodes publiques / signatures (24) :**
```cpp
Button() : m_sprite(getDummyTexture());
void init(const sf::Texture& normalTex, sf::Vector2f position);
void setHoverTexture(const sf::Texture& hoverTex);
void setPressedTexture(const sf::Texture& pressedTex);
void setHoverShader(sf::Shader& shader);
void setHoverEffect(HoverEffect effect);
void setSounds(const std::string& hoverSoundId, const std::string& clickSoundId);
void setOnClick(std::function<void()> callback);
void setCursorSprite(sf::Sprite& cursorSprite, const sf::Texture& normal, const sf::Texture& hover, const sf::Texture& pressed);
const sf::Texture* getCursorNormal() const;
const sf::Texture* getCursorHover() const;
const sf::Texture* getCursorPressed() const;
sf::Sprite* getCursorSprite() const;
void setCursorChangeCallback(std::function<void(const std::string&)> callback);
void setParticleEffect(win::Effects::ParticleSystem& system, const std::string& emitterName);
void setParticleBurstCount(int count);
void setParticleContinuous(bool continuous);
void update(const sf::Vector2f& mouseWorldPos, win::AudioManager& audio, bool isLeftClickingNow);
void update(const sf::Vector2f& mouseWorldPos, win::AudioManager& audio);
void update(sf::RenderWindow& window, win::AudioManager& audio);
void render(sf::RenderWindow& window);
sf::Sprite& getSprite();
bool isHovered() const;
bool isPressed() const;
```

### `win/UI/DebugOverlay.hpp` (6841 octets)

```cpp
#include <win/UI/DebugOverlay.hpp>
```
- **Namespaces** : `win`

#### Enums

- **`win::DebugEntryType`** : `enum class DebugEntryType`
  - Valeurs (30) : `Text`, `TextColored`, `Float`, `Int`, `Bool`, `Vec2`, `Separator`, `Header`, `Spacing`, `SliderFloat`, `SliderInt`, `DragFloat`, `DragInt`, `InputFloat`, `InputInt`, `InputText`, `Checkbox`, `ProgressBar`, `FpsGraph`, `Image`, `PlotHistogram`, `ColorEdit`, `ColorPicker`, `ComboBox`, `Button`, `Tree`, `CollapsingHeader`, `Tooltip`, `PlotLines`, `TextWrapped`

#### Classes & Structures

##### `struct win::DebugEntry`

**Membres / champs publics (27) :**
```cpp
DebugEntryType type;
std::string label;
std::string valueStr;
float valueFloat = 0.f;
int valueInt = 0;
bool valueBool = false;
float min = 0.f;
float max = 1.f;
float* pFloat = nullptr;
int* pInt = nullptr;
bool* pBool = nullptr;
std::string* pStr = nullptr;
sf::Color color;
sf::Texture* texture = nullptr;
ImVec4 textColor = {1.f, 1.f, 1.f, 1.f};
float dragSpeed = 1.f;
std::vector<std::string> comboItems;
int comboSelected = 0;
std::function<void()> onClick;
std::function<void(int)> onComboChange;
std::function<void(const std::string&)> onTextChange;
std::function<void(float, float, float)> onColorChange;
std::vector<float> plotData;
int plotSize = 100;
bool treeOpen = false;
std::vector<DebugEntry> treeChildren;
float rgb[3] = {0.f, 0.f, 0.f};
```

##### `class win::DebugOverlay`

**Methodes publiques / signatures (55) :**
```cpp
DebugOverlay();
void toggle();
void setVisible(bool visible);
bool isVisible() const;
void update(float dt);
void render();
void clear();
void setFontScale(float scale);
void setWindowSize(float width, float height);
float getFPS() const;
float getDeltaTime() const;
float getFrameTime() const;
size_t getEntryCount() const;
void showDefaultMetrics(bool show);
bool isShowingDefaultMetrics() const;
void enableCategories(bool enable);
void addToCategory(const std::string& category, const DebugEntry& entry);
void setCategory(const std::string& category);
void setSearchFilter(const std::string& filter);
void clearSearch();
void setCpuUsage(float usage);
void setMemoryUsage(float usage);
void addText(const std::string& label, const std::string& value);
void addTextColored(const std::string& text, float r, float g, float b, float a = 1.f);
void addFloat(const std::string& label, float value);
void addInt(const std::string& label, int value);
void addBool(const std::string& label, bool value);
void addVec2(const std::string& label, float x, float y);
void addSeparator();
void addHeader(const std::string& label);
void addSpacing();
void addProgressBar(const std::string& label, float value, float max);
void addFpsGraph();
void addPlotHistogram(const std::string& label, std::vector<float>& values, float min, float max);
void addImage(const std::string& label, sf::Texture& texture, float width, float height);
void addTextWrapped(const std::string& text);
void addPlotLines(const std::string& label, const std::vector<float>& values, float min = 0.f, float max = 100.f, int width = 300, int height = 100);
void addColorEdit(const std::string& label, sf::Color& color);
void addColorPicker(const std::string& label, sf::Color& color, std::function<void(float, float, float)> onChange = nullptr);
void addComboBox(const std::string& label, std::vector<std::string>& items, int& selected, std::function<void(int)> onChange = nullptr);
void addButton(const std::string& label, std::function<void()> onClick);
void addCollapsingHeader(const std::string& label, std::function<void()> content);
void beginTree(const std::string& label, bool& open);
void endTree();
void addTooltip(const std::string& label, const std::string& tooltip);
void addMetrics();
void addPerformanceGraph();
void addSliderFloat(const std::string& label, float& value, float min, float max);
void addSliderInt(const std::string& label, int& value, int min, int max);
void addDragFloat(const std::string& label, float& value, float speed = 1.f);
void addDragInt(const std::string& label, int& value, float speed = 1.f);
void addInputFloat(const std::string& label, float& value);
void addInputInt(const std::string& label, int& value);
void addInputText(const std::string& label, std::string& value, std::function<void(const std::string&)> onChange = nullptr);
void addCheckbox(const std::string& label, bool& value);
```

### `win/UI/HUD.hpp` (10017 octets)

```cpp
#include <win/UI/HUD.hpp>
```
- **Namespaces** : `win`

#### Enums

- **`win::HUDType`** : `enum class HUDType`
  - Valeurs (6) : `Game`, `Menu`, `Pause`, `Inventory`, `Settings`, `SkillTree`

#### Classes & Structures

##### `struct win::AudioCallbacks`

**Membres / champs publics (2) :**
```cpp
std::function<void(const std::string&)> playSound;
std::function<void(const std::string&)> stopSound;
```

##### `struct win::HUDStyle`

**Membres / champs publics (7) :**
```cpp
std::string themePath = "";
sf::Color textColor = sf::Color::White;
bool enableSounds = true;
std::string hoverSound = "hover";
std::string clickSound = "click";
std::string skillLearnSound = "skill_learn";
std::string skillUpgradeSound = "skill_upgrade";
```

**Methodes publiques / signatures (5) :**
```cpp
sf::Color backgroundColor = sf::Color(0, 0, 0, 0);
sf::Color buttonNormal = sf::Color(70, 70, 90);
sf::Color buttonHover = sf::Color(100, 100, 130);
sf::Color buttonPressed = sf::Color(50, 50, 70);
sf::Color accentColor = sf::Color(0, 150, 200);
```

##### `struct win::MenuItemData`

**Membres / champs publics (8) :**
```cpp
std::string id;
std::string label;
std::string icon;
std::function<void()> action;
std::vector<MenuItemData> subItems;
bool enabled = true;
bool visible = true;
int shortcutKey = -1;
```

##### `struct win::ImageButtonData`

**Membres / champs publics (4) :**
```cpp
tgui::Button::Ptr button;
std::string normalTextureId;
std::string hoverTextureId;
std::string pressedTextureId;
```

##### `struct win::ImageCheckBoxData`

**Membres / champs publics (3) :**
```cpp
tgui::CheckBox::Ptr checkBox;
std::string uncheckedTextureId;
std::string checkedTextureId;
```

##### `struct win::ImageSliderData`

**Membres / champs publics (3) :**
```cpp
tgui::Slider::Ptr slider;
std::string trackTextureId;
std::string thumbTextureId;
```

##### `struct win::ImageRadioData`

**Membres / champs publics (3) :**
```cpp
tgui::RadioButton::Ptr radio;
std::string uncheckedTextureId;
std::string checkedTextureId;
```

##### `class win::HUD`

**Membres / champs publics (2) :**
```cpp
class MenuManager { ... };
MenuManager m_menuManager;
```

**Methodes publiques / signatures (50) :**
```cpp
HUD();
~HUD() = default;
void init(sf::RenderWindow& window, InputManager& input);
void setAudioCallbacks(std::function<void(const std::string&)> play, std::function<void(const std::string&)> stop);
void setStyle(const HUDStyle& style);
HUDStyle& getStyle();
void applyStyle();
void setVirtualSize(const sf::Vector2f& size);
sf::Vector2f getVirtualSize() const;
void setScreenSize(const sf::Vector2u& size);
void onResize(const sf::Vector2u& newSize);
void setView(const sf::View& view);
void setHUDType(HUDType type);
HUDType getHUDType() const;
void addWidgetToLayer(tgui::Widget::Ptr widget, HUDType type);
void setOnHUDChange(std::function<void(HUDType)> callback);
void setOnMenuAction(std::function<void(const std::string&)> callback);
tgui::Button::Ptr addButton(const std::string& id, const std::string& text, const sf::Vector2f& pos, const sf::Vector2f& size);
tgui::Picture::Ptr addImage(const std::string& id, const sf::Texture& texture, const sf::Vector2f& pos);
tgui::Label::Ptr addLabel(const std::string& id, const std::string& text, const sf::Vector2f& pos, unsigned int fontSize = 16);
tgui::ProgressBar::Ptr addProgressBar(const std::string& id, const sf::Vector2f& pos, const sf::Vector2f& size, float min = 0.f, float max = 100.f, float value = 100.f);
tgui::Slider::Ptr addSlider(const std::string& id, const sf::Vector2f& pos, const sf::Vector2f& size, float min = 0.f, float max = 100.f, float value = 50.f);
tgui::Knob::Ptr addKnob(const std::string& id, const sf::Vector2f& pos, const sf::Vector2f& size, float min = 0.f, float max = 360.f, float value = 0.f);
tgui::CheckBox::Ptr addCheckBox(const std::string& id, const std::string& text, const sf::Vector2f& pos, bool checked = false);
tgui::RadioButton::Ptr addRadioButton(const std::string& id, const std::string& text, const sf::Vector2f& pos, bool checked = false);
tgui::ComboBox::Ptr addComboBox(const std::string& id, const sf::Vector2f& pos, const sf::Vector2f& size);
tgui::EditBox::Ptr addInputText(const std::string& id, const sf::Vector2f& pos, const sf::Vector2f& size);
tgui::ScrollablePanel::Ptr addScrollView(const std::string& id, const sf::Vector2f& pos, const sf::Vector2f& size);
tgui::Panel::Ptr addPanel(const std::string& id, const sf::Vector2f& pos, const sf::Vector2f& size);
tgui::MenuBar::Ptr addMenuBar(const std::string& id, const sf::Vector2f& size);
tgui::Button::Ptr addImageButton(const std::string& id, const sf::Texture& normalTexture, const sf::Vector2f& pos, const sf::Vector2f& size, const sf::Texture* hoverTexture = nullptr, const sf::Texture* pressedTexture = nullptr);
tgui::CheckBox::Ptr addImageCheckBox(const std::string& id, const sf::Vector2f& pos, bool checked, const sf::Texture& uncheckedTexture, const sf::Texture& checkedTexture);
tgui::Slider::Ptr addImageSlider(const std::string& id, const sf::Vector2f& pos, const sf::Vector2f& size, float min, float max, float value, const sf::Texture& trackTexture, const sf::Texture& thumbTexture);
tgui::RadioButton::Ptr addImageRadioButton(const std::string& id, const sf::Vector2f& pos, bool checked, const sf::Texture& uncheckedTexture, const sf::Texture& checkedTexture);
tgui::Panel::Ptr addImagePanel(const std::string& id, const sf::Vector2f& pos, const sf::Vector2f& size, const sf::Texture& backgroundTexture);
tgui::ProgressBar::Ptr addImageProgressBar(const std::string& id, const sf::Vector2f& pos, const sf::Vector2f& size, float min, float max, float value, const sf::Texture& backgroundTexture, const sf::Texture& fillTexture);
void updateImageButtonTexture(const std::string& id, const sf::Texture& texture, const std::string& state = "normal");
void updateImageCheckBox(const std::string& id, bool checked);
void updateImageRadio(const std::string& id, bool checked);
tgui::Gui& getGui();
tgui::Widget::Ptr getWidget(const std::string& id);
template<typename T> typename T::Ptr getWidgetAs(const std::string& id);
void removeWidget(const std::string& id);
void clear();
void show(const std::string& id);
void hide(const std::string& id);
void handleEvent(const sf::Event& event);
void update(float dt);
void render(sf::RenderWindow& window);
void render();
```

### `win/UI/NavigationSystem.hpp` (5840 octets)

```cpp
#include <win/UI/NavigationSystem.hpp>
```
- **Namespaces** : `Inventory`, `Quest`, `win`

#### Enums

- **`win::InputDevice`** : `enum class InputDevice`
  - Valeurs (5) : `Keyboard`, `Mouse`, `Gamepad`, `Touch`, `Unknown`
- **`win::NavigationAction`** : `enum class NavigationAction`
  - Valeurs (15) : `Up`, `Down`, `Left`, `Right`, `Select`, `Back`, `Menu`, `Start`, `Next`, `Previous`, `PageUp`, `PageDown`, `Tab`, `ShiftTab`, `Custom`

#### Classes & Structures

##### `struct win::NavigationEvent`

**Membres / champs publics (5) :**
```cpp
NavigationAction action;
InputDevice device;
int gamepadId = 0;
sf::Vector2f mousePos;
bool consumed = false;
```

##### `class win::Focusable`

**Membres / champs publics (2) :**
```cpp
virtual bool canFocus() const = 0;
virtual std::string getFocusId() const = 0;
```

**Methodes publiques / signatures (5) :**
```cpp
virtual ~Focusable() = default;
virtual void onFocusGained() = 0;
virtual void onFocusLost() = 0;
virtual void onAction(NavigationAction action) = 0;
virtual bool capturesDirections() const;
```

##### `class win::NavigationManager`

**Methodes publiques / signatures (11) :**
```cpp
NavigationManager();
void setInputManager(InputManager& input);
void bindKeyboard(NavigationAction action, sf::Keyboard::Key key);
void bindGamepad(NavigationAction action, unsigned int button);
void setGamepadDeadzone(float deadzone);
void setKeyRepeat(float delay, float interval);
void update(float dt);
void handleEvent(const sf::Event& event);
void setOnNavigation(std::function<void(const NavigationEvent&)> cb);
void setOnDeviceChanged(std::function<void(InputDevice)> cb);
InputDevice getLastDevice() const;
```

##### `class win::FocusManager`

**Methodes publiques / signatures (14) :**
```cpp
void registerFocusable(Focusable* focusable);
void unregisterFocusable(Focusable* focusable);
void setFocus(Focusable* focusable);
void setFocus(const std::string& id);
void setFocusNext();
void setFocusPrevious();
void clearFocus();
void setGroupNavigation(const std::string& group, const std::vector<std::string>& focusIds);
void setCurrentGroup(const std::string& group);
Focusable* getCurrentFocus() const;
bool hasFocus() const;
void setCyclicNavigation(bool cyclic);
void setRememberLastFocus(bool remember);
void handleNavigation(NavigationAction action);
```

##### `class win::TGUIWidgetFocusAdapter` `: public Focusable`

**Membres / champs publics (2) :**
```cpp
bool canFocus() const override;
std::string getFocusId() const override;
```

**Methodes publiques / signatures (5) :**
```cpp
TGUIWidgetFocusAdapter(tgui::Widget::Ptr widget, const std::string& id);
void onFocusGained() override;
void onFocusLost() override;
void onAction(NavigationAction action) override;
tgui::Widget::Ptr getWidget() const;
```

##### `class win::QuestViewerFocusAdapter` `: public Focusable`

**Membres / champs publics (3) :**
```cpp
bool canFocus() const override;
std::string getFocusId() const override;
bool capturesDirections() const override;
```

**Methodes publiques / signatures (4) :**
```cpp
QuestViewerFocusAdapter(Quest::QuestViewer* viewer);
void onFocusGained() override;
void onFocusLost() override;
void onAction(NavigationAction action) override;
```

##### `class win::InventoryViewFocusAdapter` `: public Focusable`

**Membres / champs publics (3) :**
```cpp
bool canFocus() const override;
std::string getFocusId() const override;
bool capturesDirections() const override;
```

**Methodes publiques / signatures (4) :**
```cpp
InventoryViewFocusAdapter(Inventory::InventoryView* viewer);
void onFocusGained() override;
void onFocusLost() override;
void onAction(NavigationAction action) override;
```

## Editor — Editeur : LevelEditor

### Guide & Test d'apprentissage complet — Editor

`win::Editor::LevelEditor` est integre directement dans `win::RenderWindow` (`window.initEditor(...)`, `window.toggleEditor()`, `window.isEditorVisible()`).

### `win/Editor/LevelEditor.hpp` (3883 octets)

```cpp
#include <win/Editor/LevelEditor.hpp>
```
- **Namespaces** : `Editor`, `win`

#### Classes & Structures

##### `class win::Editor::LevelEditor`

**Methodes publiques / signatures (17) :**
```cpp
LevelEditor();
~LevelEditor();
void init(sf::RenderWindow& window, MapLoader& mapLoader, EntityManager& entityManager, Effects::LightSystem& lightSystem, Effects::ParticleSystem* particleSystem = nullptr, TimerManager* timerManager = nullptr, InputManager* inputManager = nullptr);
void setVisible(bool visible);
bool isVisible() const;
void toggle();
void setCurrentMap(const std::string& path);
bool saveMap();
void update(float dt);
void handleEvent(const sf::Event& event);
void render();
void renderDebug();
void setOnMapChanged(std::function<void()> callback);
bool isGridVisible() const;
bool areCollisionsVisible() const;
float getZoom() const;
const sf::View& getEditorView() const;
```

## Scripting — Scripting : LuaManager (Lua 5.4 / sol2)

### Guide & Test d'apprentissage complet — Scripting

`LuaManager` encapsule **Lua 5.4** (via `sol2`). Note importante verifiee dans le moteur : `LuaManager.cpp` conserve une ancienne ligne de log indiquant que les bindings IA etaient desactives. Verifie dans le dictionnaire ci-dessous toutes les methodes de `LuaManager.hpp` effectivement exposees.

### `win/Scripting/LuaManager.hpp` (20442 octets)

```cpp
#include <win/Scripting/LuaManager.hpp>
```
- **Namespaces** : `AI`, `Achievement`, `Dialogue`, `Effects`, `Fighting`, `Inventory`, `Physics`, `Quest`, `fs`, `win`

#### Enums

- **`win::LuaScriptEvent`** : `enum class LuaScriptEvent`
  - Valeurs (7) : `Loaded`, `Reloaded`, `Unloaded`, `Error`, `HotReloaded`, `StatePreserved`, `ExecutionTimeout`

#### Classes & Structures

##### `struct win::LuaScriptCallback`

**Membres / champs publics (5) :**
```cpp
std::function<void(const std::string&)> onLoaded;
std::function<void(const std::string&)> onReloaded;
std::function<void(const std::string&)> onUnloaded;
std::function<void(const std::string&, const std::string&)> onError;
std::function<void(const std::string&, LuaScriptEvent, const std::string&)> onEvent;
```

##### `struct win::LuaResult`

**Membres / champs publics (6) :**
```cpp
bool success = true;
std::string error;
std::string stackTrace;
float executionTime = 0.f;
sol::object returnValue;
bool timeout = false;
```

##### `struct win::LuaScriptInfo`

**Membres / champs publics (19) :**
```cpp
std::string name;
std::string filePath;
std::string author = "Unknown";
std::string version = "1.0.0";
std::string description;
std::vector<std::string> dependencies;
bool enabled = true;
bool isModule = false;
bool autoReload = true;
bool preserveState = true;
std::chrono::system_clock::time_point loadedAt;
std::chrono::system_clock::time_point lastModified;
size_t fileSize = 0;
int loadCount = 0;
int errorCount = 0;
int executionCount = 0;
std::string lastError;
float totalExecutionTime = 0.f;
std::unordered_map<std::string, std::string> customMetadata;
```

##### `struct win::LuaConfig`

**Membres / champs publics (18) :**
```cpp
std::string scriptsDirectory = "scripts/";
std::string modulesDirectory = "scripts/modules/";
bool enableHotReload = true;
float hotReloadCheckInterval = 0.5f;
bool preserveStateOnReload = true;
bool autoReloadOnChange = true;
bool enableSandbox = true;
size_t maxMemoryPerScript = 100 * 1024 * 1024;
size_t maxInstructionsPerCall = 10000000;
float maxExecutionTimePerCall = 5.0f;
bool enableExecutionTimeout = true;
std::vector<std::string> allowedRequirePaths = {"scripts/", "data/", "modules/"};
std::vector<std::string> allowedFilePaths = {"scripts/", "data/", "saves/"};
bool enableDebugLog = true;
bool showDetailedErrors = true;
bool enableStackTrace = true;
bool autoScanOnInit = true;
std::vector<std::string> preloadPackages = {"base", "math", "string", "table", "coroutine"};
```

##### `class win::LuaExecScope`

**Membres / champs publics (1) :**
```cpp
struct Budget { ... };
```

**Methodes publiques / signatures (5) :**
```cpp
explicit LuaExecScope(const LuaConfig& cfg);
~LuaExecScope();
LuaExecScope(const LuaExecScope&) = delete;
LuaExecScope& operator=(const LuaExecScope&) = delete;
static void installHook(lua_State* L);
```

##### `class win::LuaManager`

**Membres / champs publics (1) :**
```cpp
template<typename T> T getGlobal(const std::string& scriptName, const std::string& varName, const T& defaultValue = T;
```

**Methodes publiques / signatures (75) :**
```cpp
LuaManager();
~LuaManager();
bool init(const LuaConfig& config = LuaConfig());
void shutdown();
void configure(const LuaConfig& config);
const LuaConfig& getConfig() const;
bool isInitialized() const;
void setEntityManager(EntityManager& em);
void setInputManager(InputManager& input);
void setAudioManager(AudioManager& audio);
void setTimerManager(TimerManager& timer);
void setEventBus(EventBus& bus);
void setResourceManager(ResourceManager& res);
void setAIManager(AI::AIManager& ai);
void setQuestManager(Quest::QuestManager& qm);
void setInventory(Inventory::Inventory& inv);
void setAchievementManager(Achievement::AchievementManager& am);
void setDialogueManager(Dialogue::DialogueManager& dm);
void setFightingManager(Fighting::FightingGameManager& fm);
void setPhysics(Physics::WorldPhysics& phys);
void setCollisionSystem(Physics::CollisionSystem& col);
void setParticleSystem(Effects::ParticleSystem& ps);
void setLightSystem(Effects::LightSystem& ls);
bool createScript(const std::string& scriptName, const std::string& code = "");
bool loadScript(const std::string& scriptName, const std::string& filePath, bool autoReload = true, bool preserveState = true);
bool loadScriptFromString(const std::string& scriptName, const std::string& code);
int loadScriptsFromDirectory(const std::string& directory, bool recursive = true);
bool unloadScript(const std::string& scriptName);
bool reloadScript(const std::string& scriptName);
void unloadAll();
bool isLoaded(const std::string& scriptName) const;
LuaResult executeCode(const std::string& scriptName, const std::string& code);
LuaResult executeFile(const std::string& scriptName, const std::string& filePath);
template<typename... Args> LuaResult call(const std::string& scriptName, const std::string& funcName, Args&&... args);
LuaResult call(const std::string& scriptName, const std::string& funcName);
bool hasFunction(const std::string& scriptName, const std::string& funcName) const;
std::vector<std::string> getFunctions(const std::string& scriptName) const;
template<typename T> void setGlobal(const std::string& scriptName, const std::string& varName, const T& value);
std::vector<std::string> getGlobals(const std::string& scriptName) const;
void setCallback(const std::string& scriptName, LuaScriptCallback callback);
void setGlobalCallback(std::function<void(const std::string&, LuaScriptEvent, const std::string&)> cb);
LuaScriptInfo* getScriptInfo(const std::string& scriptName);
std::vector<LuaScriptInfo> getAllScriptsInfo() const;
bool hasScript(const std::string& scriptName) const;
size_t getScriptCount() const;
bool saveState(const std::string& scriptName, const std::string& filePath);
bool loadState(const std::string& scriptName, const std::string& filePath);
bool registerModule(const std::string& moduleName, const std::string& code);
bool loadModule(const std::string& moduleName, const std::string& filePath);
void setModulePath(const std::string& path);
void enableHotReload(bool enable);
bool isHotReloadEnabled() const;
void setHotReloadInterval(float seconds);
void setPreserveState(bool preserve);
void hotReloadAll();
void scanAndReloadChanged();
sol::state& getState(const std::string& scriptName);
sol::state& getGlobalState();
void update(float dt);
void printScriptInfo(const std::string& scriptName) const;
void printAllScripts() const;
void printStats() const;
void clearErrors(const std::string& scriptName);
void resetStats();
void enableSandbox(bool enable);
bool isSandboxEnabled() const;
void setMemoryLimit(size_t bytes);
void setInstructionLimit(size_t instructions);
void setExecutionTimeout(float seconds);
void addAllowedPath(const std::string& path);
void clearAllowedPaths();
static std::string createScriptTemplate(const std::string& scriptName);
bool validateSyntax(const std::string& code, std::string& errorOut) const;
static std::string minify(const std::string& code);
static std::string beautify(const std::string& code);
```

## Tools — Outils : Integration runtime WinTools (WinToolsAssets : animations, palettes, entites, banques audio)

### `win/Tools/WinToolsAssets.hpp` (3506 octets)

```cpp
#include <win/Tools/WinToolsAssets.hpp>
```
- **Namespaces** : `win::tools`

#### Enums

- **`PaletteMode`** : `enum class PaletteMode`
  - Valeurs (2) : `Indexed`, `Shader`

#### Classes & Structures

##### `struct FrameShape`

**Membres / champs publics (4) :**
```cpp
std::string semantic = "hitbox";
sf::FloatRect bounds;
Physics::CollisionShapeData collision;
std::string name = "Collider";
```

**Methodes publiques / signatures (2) :**
```cpp
nlohmann::json toJson() const;
void fromJson(const nlohmann::json& json);
```

##### `struct AnimationFrameData`

**Membres / champs publics (5) :**
```cpp
std::string name;
sf::IntRect rect;
float duration = 1.f / 12.f;
sf::Vector2f pivot = {0.5f, 1.f};
std::vector<FrameShape> shapes;
```

**Methodes publiques / signatures (2) :**
```cpp
nlohmann::json toJson() const;
void fromJson(const nlohmann::json& json);
```

##### `struct AnimationDocument`

**Membres / champs publics (6) :**
```cpp
static constexpr int CurrentVersion = 3;
std::string spriteSheet;
std::string clipName = "animation";
std::vector<std::string> tags;
SpriteSheetCutterConfig cutterConfig;
std::vector<AnimationFrameData> frames;
```

**Methodes publiques / signatures (7) :**
```cpp
void setFramesFromCutter(const std::vector<SpriteFrame>& cutFrames, float frameDuration);
bool validate(std::string* error = nullptr) const;
bool toRuntimeAnimation(Animation& animation, std::string* error = nullptr) const;
nlohmann::json toJson() const;
bool fromJson(const nlohmann::json& json, std::string* error = nullptr);
bool load(const std::filesystem::path& path, std::string* error = nullptr);
bool save(const std::filesystem::path& path, std::string* error = nullptr) const;
```

##### `struct PaletteAsset`

**Membres / champs publics (6) :**
```cpp
static constexpr int CurrentVersion = 1;
static constexpr std::size_t MaxColors = 256;
std::string name = "Palette";
PaletteMode mode = PaletteMode::Indexed;
std::vector<sf::Color> colors;
std::vector<sf::Color> sourceColors;
```

**Methodes publiques / signatures (8) :**
```cpp
PaletteAsset();
bool validate(std::string* error = nullptr) const;
nlohmann::json toJson() const;
bool fromJson(const nlohmann::json& json, std::string* error = nullptr);
bool load(const std::filesystem::path& path, std::string* error = nullptr);
bool save(const std::filesystem::path& path, std::string* error = nullptr) const;
bool applyToImage(sf::Image& image, std::string* error = nullptr) const;
bool configureShader(sf::Shader& shader, std::string* error = nullptr) const;
```

##### `struct AnimationProject`

**Membres / champs publics (4) :**
```cpp
static constexpr int CurrentVersion = 1;
std::string name = "Project";
std::vector<AnimationDocument> clips;
std::vector<PaletteAsset> palettes;
```

**Methodes publiques / signatures (5) :**
```cpp
bool validate(std::string* error = nullptr) const;
nlohmann::json toJson() const;
bool fromJson(const nlohmann::json& json, std::string* error = nullptr);
bool load(const std::filesystem::path& path, std::string* error = nullptr);
bool save(const std::filesystem::path& path, std::string* error = nullptr) const;
```

##### `struct EntityDocument`

**Membres / champs publics (4) :**
```cpp
static constexpr int CurrentVersion = 1;
std::string name = "Entity";
std::string animationProject;
std::string defaultClip;
```

**Methodes publiques / signatures (5) :**
```cpp
bool validate(std::string* error = nullptr) const;
nlohmann::json toJson() const;
bool fromJson(const nlohmann::json& json, std::string* error = nullptr);
bool load(const std::filesystem::path& path, std::string* error = nullptr);
bool save(const std::filesystem::path& path, std::string* error = nullptr) const;
```

## Network — Reseau : PeerToPeerLocal, GGPO, EOS

### Guide & Test d'apprentissage complet — Network

Trois briques reseau :
- `PeerToPeerLocal` : P2P local
- `GGPOIntegration` : rollback netcode (**active par defaut** dans CMake via `WINENGINE_ENABLE_GGPO=ON`)
- `EOSManager` : Epic Online Services (**desactive par defaut** via `-DWINENGINE_ENABLE_EOS=OFF`; d'apres `DEPENDANCES_SYSTEME.txt`, `login`, `createLobby` et `joinLobby` sont encore provisoires).

### `win/Network/EOSManager.hpp` (4438 octets)

```cpp
#include <win/Network/EOSManager.hpp>
```
- **Namespaces** : `Network`, `win`

#### Classes & Structures

##### `class win::Network::EOSManager`

**Methodes publiques / signatures (27) :**
```cpp
EOSManager();
~EOSManager();
bool init(const std::string& productId, const std::string& sandboxId, const std::string& deploymentId, const std::string& clientId, const std::string& clientSecret);
void shutdown();
void tick();
bool isInitialized() const;
void login(const std::string& username);
void logout();
bool isLoggedIn() const;
std::string getLocalUserId() const;
void createLobby(const std::string& name, int maxPlayers = 4, bool isPrivate = false);
void joinLobby(const std::string& lobbyId);
void leaveLobby();
void sendLobbyMessage(const std::vector<uint8_t>& data);
std::string getCurrentLobbyId() const;
int getLobbyMemberCount() const;
bool openP2PSocket(uint16_t port = 7777);
void closeP2PSocket();
void sendToPeer(const std::string& targetUserId, const std::vector<uint8_t>& data);
void sendToAll(const std::vector<uint8_t>& data);
void onLobbyCreated(std::function<void(const std::string&, int)> cb);
void onLobbyJoined(std::function<void(const std::string&)> cb);
void onLobbyLeft(std::function<void()> cb);
void onPlayerJoined(std::function<void(int, const std::string&)> cb);
void onPlayerLeft(std::function<void(int, const std::string&)> cb);
void onDataReceived(std::function<void(const std::vector<uint8_t>&, const std::string&)> cb);
void onError(std::function<void(const std::string&)> cb);
```

### `win/Network/GGPOIntegration.hpp` (5741 octets)

```cpp
#include <win/Network/GGPOIntegration.hpp>
```
- **Namespaces** : `Network`, `win`

#### Classes & Structures

##### `class win::Network::IGGPOGame`

**Methodes publiques / signatures (10) :**
```cpp
virtual ~IGGPOGame() = default;
virtual bool beginGame(const char* gameName) = 0;
virtual void advanceFrame(int flags) = 0;
virtual void saveState(unsigned char** buffer, int* len, int* checksum, int frame) = 0;
virtual void loadState(unsigned char* buffer, int len) = 0;
virtual void logState(char* filename, unsigned char* buffer, int len) = 0;
virtual void freeBuffer(void* buffer) = 0;
virtual bool onEvent(GGPOEvent* event) = 0;
virtual void getLocalInput(int playerId, GameInput& input) = 0;
virtual void applyRemoteInput(int playerId, const GameInput& input) = 0;
```

##### `class win::Network::GGPOIntegration`

**Methodes publiques / signatures (25) :**
```cpp
GGPOIntegration();
~GGPOIntegration();
bool init(IGGPOGame* game, int numPlayers, unsigned short localPort = 0);
void shutdown();
bool isRunning() const;
bool isSynchronizing() const;
bool addLocalPlayer(int playerNum);
bool addRemotePlayer(int playerNum, const std::string& ipAddress, unsigned short port);
void removePlayer(int playerNum);
void clearPlayers();
void setLocalInput(const GameInput& input);
void synchronizeInputs();
bool getSynchronizedInputs(GameInput* inputs, int numPlayers, int* disconnectFlags);
void idle(int timeoutMs = 0);
void advanceFrame();
void disconnectPlayer(int playerNum);
void setFrameDelay(int playerNum, int delay);
void setDisconnectTimeout(int timeoutMs);
void setDisconnectNotifyStart(int timeoutMs);
FrameNumber getCurrentFrame() const;
bool getNetworkStats(int playerNum, GGPONetworkStats& stats);
void log(const char* fmt, ...);
void onSendInput(std::function<void(int, const GameInput&)> cb);
void onRollback(std::function<void(FrameNumber, bool)> cb);
void onNetworkStats(std::function<void(int, float, float)> cb);
```

### `win/Network/NetworkTypes.hpp` (5865 octets)

```cpp
#include <win/Network/NetworkTypes.hpp>
```
- **Namespaces** : `Network`, `win`

#### Enums

- **`win::Network::NetEventType`** : `enum class NetEventType`
  - Valeurs (15) : `None`, `Connected`, `Disconnected`, `LobbyCreated`, `LobbyJoined`, `LobbyLeft`, `PlayerJoined`, `PlayerLeft`, `GameStarted`, `GameEnded`, `InputReceived`, `RollbackOccurred`, `DesyncDetected`, `SyncComplete`, `Error`

#### Alias de types

- `using FrameNumber = uint32_t;`
- `using InputHash = uint32_t;`
- `using PlayerId = uint8_t;`

#### Classes & Structures

##### `struct win::Network::GameInput`

**Membres / champs publics (8) :**
```cpp
FrameNumber frame = 0;
uint32_t buttons = 0;
float leftStickX = 0.f;
float leftStickY = 0.f;
float rightStickX = 0.f;
float rightStickY = 0.f;
uint8_t playerId = 0;
InputHash hash = 0;
```

**Methodes publiques / signatures (6) :**
```cpp
bool operator==(const GameInput& other) const;
bool operator!=(const GameInput& other) const;
std::vector<uint8_t> serialize() const;
static GameInput deserialize(const uint8_t* data, size_t size);
static GameInput deserialize(const std::vector<uint8_t>& data);
InputHash calculateHash() const;
```

##### `struct win::Network::EOSConfig`

**Membres / champs publics (7) :**
```cpp
std::string productId;
std::string sandboxId;
std::string deploymentId;
std::string clientId;
std::string clientSecret;
int maxPlayers = 4;
int port = 7777;
```

##### `struct win::Network::GameLobby`

**Membres / champs publics (9) :**
```cpp
std::string lobbyId;
std::string name;
std::string ownerId;
std::vector<std::string> playerIds;
int maxPlayers = 4;
int currentPlayers = 1;
bool hasPassword = false;
std::string bucketId;
int level = 1;
```

**Methodes publiques / signatures (2) :**
```cpp
std::string toJson() const;
static GameLobby fromJson(const std::string& json);
```

##### `struct win::Network::NetEvent`

**Membres / champs publics (5) :**
```cpp
NetEventType type = NetEventType::None;
std::string data;
int playerId = -1;
FrameNumber frame = 0;
float timestamp = 0.f;
```

### `win/Network/PeerToPeerLocal.hpp` (3382 octets)

```cpp
#include <win/Network/PeerToPeerLocal.hpp>
```
- **Namespaces** : `Network`, `win`

#### Classes & Structures

##### `struct win::Network::LocalNetworkMessage`

**Membres / champs publics (5) :**
```cpp
uint32_t type = 0;
uint32_t sequence = 0;
int senderId = -1;
std::vector<uint8_t> data;
std::chrono::steady_clock::time_point timestamp;
```

##### `struct win::Network::PeerInfo`

**Membres / champs publics (5) :**
```cpp
sf::IpAddress address;
unsigned short port = 0;
int id = -1;
std::chrono::steady_clock::time_point lastHeartbeat;
bool connected = false;
```

**Methodes publiques / signatures (2) :**
```cpp
PeerInfo() : address(sf::IpAddress::LocalHost), port(0), id(-1), lastHeartbeat(std::chrono::steady_clock::now()), connected(false);
PeerInfo(const sf::IpAddress& addr, unsigned short p, int i) : address(addr), port(p), id(i), lastHeartbeat(std::chrono::steady_clock::now()), connected(true);
```

##### `class win::Network::PeerToPeerLocal`

**Methodes publiques / signatures (21) :**
```cpp
PeerToPeerLocal();
~PeerToPeerLocal();
bool host(unsigned short port = 12345);
bool join(const std::string& hostIp, unsigned short port = 12345);
void stop();
void setSessionSecret(const std::string& secret);
void setMaxQueueSize(size_t maxSize);
void setMaxPeers(size_t maxPeers);
bool isRunning() const;
bool isHost() const;
int getMyId() const;
int getPeerCount() const;
std::vector<int> getPeerIds() const;
void sendToAll(const std::vector<uint8_t>& data);
void sendToPeer(int peerId, const std::vector<uint8_t>& data);
void sendChat(const std::string& message);
void update();
void onReceive(std::function<void(int, const std::vector<uint8_t>&)> cb);
void onPeerConnected(std::function<void(int)> cb);
void onPeerDisconnected(std::function<void(int)> cb);
void onError(std::function<void(const std::string&)> cb);
```

## Utils — Utilitaires : EventBus, FixedTimestep, GameExtras, SaveManager, ObjectPool, Logger, Localization, VariableStore, Utilities

### Guide & Test d'apprentissage complet — Utils

Outils transverses essentiels :
- `EventBus` : communication decouplee par evenements
- `FixedTimestep` : boucle physique a pas fixe
- `ObjectPool` : reutilisation memoire sans allocations repetees
- `SaveManager` : sauvegarde JSON persistante
- `LocalizationManager` : traductions multi-langues
- `Logger` : journaux (`WIN_LOG_INFO`, etc.)
- `Utilis` : helpers mathematiques et utilitaires divers

### `win/Utils/EventBus.hpp` (13373 octets)

```cpp
#include <win/Utils/EventBus.hpp>
```
- **Namespaces** : `win`

#### Classes & Structures

##### `struct win::Event`

**Membres / champs publics (2) :**
```cpp
int priority = 0;
bool consumed = false;
```

**Methodes publiques / signatures (3) :**
```cpp
virtual ~Event() = default;
virtual std::string getName() const;
std::chrono::steady_clock::time_point timestamp = std::chrono::steady_clock::now();
```

##### `struct win::GenericEvent` `: public Event`

**Membres / champs publics (2) :**
```cpp
T data;
virtual std::string getName() const override;
```

**Methodes publiques / signatures (1) :**
```cpp
GenericEvent(const T& d) : data(d);
```

##### `struct win::SubscribeOptions`

**Membres / champs publics (4) :**
```cpp
int priority = 0;
bool once = false;
std::string filterKey;
float cooldown = 0.f;
```

##### `struct win::HandlerBase`

**Membres / champs publics (6) :**
```cpp
int id = 0;
int priority = 0;
bool once = false;
std::string filterKey;
float cooldown = 0.f;
float lastCallTime = 0.f;
```

**Methodes publiques / signatures (1) :**
```cpp
virtual ~HandlerBase() = default;
```

##### `struct win::Handler` `: public HandlerBase`

**Membres / champs publics (1) :**
```cpp
std::function<void(const T&)> callback;
```

##### `struct win::DelayedEvent`

**Membres / champs publics (3) :**
```cpp
std::function<void(class EventBus&)> dispatch;
float delay = 0.f;
float elapsed = 0.f;
```

##### `class win::EventBus`

**Membres / champs publics (1) :**
```cpp
template<typename T> int subscribe(std::function<void(const T&)> callback, const SubscribeOptions& options =;
```

**Methodes publiques / signatures (24) :**
```cpp
EventBus() = default;
~EventBus() = default;
template<typename T> int subscribeFiltered(const std::string& filterKey, std::function<void(const T&)> callback);
template<typename T> int subscribeOnce(std::function<void(const T&)> callback);
template<typename T> int subscribePriority(int priority, std::function<void(const T&)> callback);
template<typename T> void publish(const T& event);
template<typename T> void publishWithFilter(const T& event, const std::string& filterKey);
template<typename T> void publishGeneric(const T& data);
template<typename T> void publishDelayed(const T& event, float delaySeconds);
template<typename T> void publishDelayedGeneric(const T& data, float delaySeconds);
void updateDelayedEvents(float dt);
template<typename T> void unsubscribe(int id);
void unsubscribeAll(int id);
template<typename T> void clear();
void clearAll();
template<typename T> size_t getCount() const;
size_t getTotalHandlerCount() const;
const Stats& getStats() const;
void resetStats();
void onPublish(std::function<void(const Event&)> callback);
void onHandle(std::function<void(const Event&, int)> callback);
void setGlobalTime(float time);
float getGlobalTime() const;
void printStats() const;
```

##### `struct win::OnUpdate` `: public Event`

**Membres / champs publics (2) :**
```cpp
float deltaTime;
std::string getName() const override;
```

**Methodes publiques / signatures (1) :**
```cpp
OnUpdate(float dt) : deltaTime(dt);
```

##### `struct win::OnRender` `: public Event`

**Membres / champs publics (2) :**
```cpp
sf::RenderWindow* window;
std::string getName() const override;
```

**Methodes publiques / signatures (1) :**
```cpp
OnRender(sf::RenderWindow* w) : window(w);
```

##### `struct win::OnKeyPressed` `: public Event`

**Membres / champs publics (2) :**
```cpp
sf::Keyboard::Key key;
std::string getName() const override;
```

**Methodes publiques / signatures (1) :**
```cpp
OnKeyPressed(sf::Keyboard::Key k) : key(k);
```

##### `struct win::OnMouseClick` `: public Event`

**Membres / champs publics (3) :**
```cpp
sf::Vector2f position;
sf::Mouse::Button button;
std::string getName() const override;
```

**Methodes publiques / signatures (1) :**
```cpp
OnMouseClick(const sf::Vector2f& pos, sf::Mouse::Button btn) : position(pos), button(btn);
```

##### `struct win::OnCollision` `: public Event`

**Membres / champs publics (4) :**
```cpp
std::string tagA;
std::string tagB;
sf::Vector2f point;
std::string getName() const override;
```

**Methodes publiques / signatures (1) :**
```cpp
OnCollision(const std::string& a, const std::string& b, const sf::Vector2f& p) : tagA(a), tagB(b), point(p);
```

##### `struct win::OnDamage` `: public Event`

**Membres / champs publics (4) :**
```cpp
int damage;
std::string source;
std::string target;
std::string getName() const override;
```

**Methodes publiques / signatures (1) :**
```cpp
OnDamage(int d, const std::string& src, const std::string& tgt) : damage(d), source(src), target(tgt);
```

##### `struct win::OnDeath` `: public Event`

**Membres / champs publics (2) :**
```cpp
std::string entityName;
std::string getName() const override;
```

**Methodes publiques / signatures (1) :**
```cpp
OnDeath(const std::string& name) : entityName(name);
```

##### `struct win::OnScore` `: public Event`

**Membres / champs publics (3) :**
```cpp
int points;
std::string reason;
std::string getName() const override;
```

**Methodes publiques / signatures (1) :**
```cpp
OnScore(int p, const std::string& r) : points(p), reason(r);
```

### `win/Utils/FixedTimestep.hpp` (13981 octets)

```cpp
#include <win/Utils/FixedTimestep.hpp>
```
- **Namespaces** : `win`

#### Enums

- **`win::InterpolationMode`** : `enum class InterpolationMode`
  - Valeurs (6) : `Linear`, `SmoothStep`, `SmootherStep`, `Cubic`, `Cosine`, `None`

#### Classes & Structures

##### `struct win::TimestepStats`

**Membres / champs publics (9) :**
```cpp
int totalUpdates = 0;
int updatesThisFrame = 0;
float averageDeltaTime = 0.f;
float minDeltaTime = 0.f;
float maxDeltaTime = 0.f;
float totalTime = 0.f;
float lastFrameTime = 0.f;
float maxFrameTime = 0.f;
float fixedUpdateTime = 0.f;
```

##### `class win::FixedTimestep`

**Methodes publiques / signatures (28) :**
```cpp
explicit FixedTimestep(float fixedDt = 1.f / 60.f, float maxAccumulator = 0.25f) : m_fixedDt(fixedDt), m_maxAccumulator(maxAccumulator);
void update(float dt, std::function<void(float)> fixedUpdate);
void update(float dt, std::function<void(float)> fixedUpdate, std::function<void(float)> renderUpdate);
void updatePredicted(float dt, std::function<void(float)> fixedUpdate, std::function<void(float)> renderUpdate);
float getAlpha() const;
float getInterpolatedAlpha() const;
void setInterpolationMode(InterpolationMode mode);
void enableInterpolation(bool enable);
void enablePrediction(bool enable, float amount = 0.5f);
void setFixedDt(float dt);
float getFixedDt() const;
void setMaxAccumulator(float max);
float getMaxAccumulator() const;
void setTimeScale(float scale);
float getTimeScale() const;
void enableAutoAdapt(bool enable, float targetFPS = 60.f);
void onPreUpdate(std::function<void(float)> callback);
void onPostUpdate(std::function<void(float)> callback);
void onFixedUpdateStart(std::function<void(float)> callback);
void onFixedUpdateEnd(std::function<void(float)> callback);
void onInterpolation(std::function<void(float)> callback);
void addPendingUpdate(std::function<void(float)> update);
void addPendingInterpolation(std::function<void(float)> interpolation);
void reset();
float getElapsedTime() const;
bool isLagging() const;
const TimestepStats& getStats() const;
void printStats() const;
```

##### `class win::GameLoop`

**Methodes publiques / signatures (9) :**
```cpp
GameLoop(float fixedDt = 1.f / 60.f) : m_timestep(fixedDt);
void run();
void stop();
void onInit(std::function<void()> cb);
void onInput(std::function<void(float)> cb);
void onUpdate(std::function<void(float)> cb);
void onRender(std::function<void(float)> cb);
void onShutdown(std::function<void()> cb);
FixedTimestep& getTimestep();
```

### `win/Utils/GameExtras.hpp` (11718 octets)

```cpp
#include <win/Utils/GameExtras.hpp>
```
- **Namespaces** : `win::Extras`

#### Enums

- **`FogState`** : `enum class FogState : unsigned char`
  - Valeurs (3) : `Hidden = 0`, `Explored = 1`, `Visible = 2`

#### Classes & Structures

##### `class SettingsManager`

**Methodes publiques / signatures (25) :**
```cpp
using Value = std::variant<bool, int, float, std::string>;
void setOnChanged(std::function<void(const std::string&)> cb);
void defineBool(const std::string& key, bool def);
void defineInt(const std::string& key, int def, int minV, int maxV);
void defineFloat(const std::string& key, float def, float minV, float maxV);
void defineString(const std::string& key, const std::string& def);
bool has(const std::string& key) const;
bool getBool(const std::string& key, bool fallback = false) const;
int getInt(const std::string& key, int fallback = 0) const;
float getFloat(const std::string& key, float fallback = 0.f) const;
std::string getString(const std::string& key, const std::string& fallback = "") const;
bool setBool(const std::string& key, bool v);
bool setInt(const std::string& key, int v);
bool setFloat(const std::string& key, float v);
bool setString(const std::string& key, const std::string& v);
bool setFromString(const std::string& key, const std::string& text);
std::string toString(const std::string& key) const;
void reset(const std::string& key);
void resetAll();
std::vector<std::string> keys(const std::string& prefix = "") const;
bool isDirty() const;
nlohmann::json toJson() const;
void fromJson(const nlohmann::json& j);
bool save(const std::string& path);
bool load(const std::string& path);
```

##### `class DevConsole`

**Methodes publiques / signatures (12) :**
```cpp
using Command = std::function<std::string(const std::vector<std::string>& args)>;
DevConsole();
void registerCommand(const std::string& name, const std::string& help, Command fn);
void unregisterCommand(const std::string& name);
void bindSettings(SettingsManager* s);
static std::vector<std::string> tokenize(const std::string& line);
std::string execute(const std::string& line);
std::vector<std::string> complete(const std::string& prefix) const;
std::string historyPrev();
std::string historyNext();
const std::vector<std::string>& log() const;
void clearLog();
```

##### `struct Bullet`

**Membres / champs publics (7) :**
```cpp
sf::Vector2f position, velocity;
float radius = 4.f;
float damage = 1.f;
float life = 5.f;
int team = 0;
std::string type;
float homingTurnRate = 0.f;
```

##### `struct BulletPattern`

**Membres / champs publics (12) :**
```cpp
int count = 1;
float spreadDeg = 0.f;
float angleOffsetDeg = 0.f;
float spinPerBurstDeg = 0.f;
float speed = 200.f;
float speedStep = 0.f;
float radius = 4.f;
float damage = 1.f;
float life = 5.f;
int team = 0;
std::string type = "bullet";
float homingTurnRate = 0.f;
```

##### `class BulletSpawner`

**Membres / champs publics (1) :**
```cpp
int collide(sf::Vector2f center, float radius, int ownTeam, const std::function<void(const Bullet&)>& onHit =;
```

**Methodes publiques / signatures (12) :**
```cpp
void setMaxBullets(size_t n);
void setTarget(std::function<bool(sf::Vector2f&)> fn);
void fire(sf::Vector2f origin, float aimDeg, const BulletPattern& p);
void fireAt(sf::Vector2f origin, sf::Vector2f target, const BulletPattern& p);
void addEmitter(const std::string& id, sf::Vector2f origin, const BulletPattern& p, float interval, int bursts = -1, bool aimAtTarget = false, float baseAngleDeg = 0.f);
void moveEmitter(const std::string& id, sf::Vector2f origin);
void removeEmitter(const std::string& id);
void update(float dt, const sf::Vector2f& boundsMin, const sf::Vector2f& boundsMax);
void clearBullets();
void clearEmitters();
const std::vector<Bullet>& bullets() const;
size_t emitterCount() const;
```

##### `class HitFeedback`

**Methodes publiques / signatures (7) :**
```cpp
void hit(float hitstop, float shakeAmp = 0.f, float shakeDuration = 0.15f, float flashDuration = 0.f);
void slowMotion(float scale, float duration);
void update(float realDt);
float timeScale() const;
sf::Vector2f shakeOffset() const;
float flashAlpha() const;
bool isFrozen() const;
```

##### `class Knockback`

**Methodes publiques / signatures (5) :**
```cpp
void apply(sf::Vector2f dir, float force, float duration = 0.2f, float resistance = 0.f);
sf::Vector2f update(float dt);
bool isActive() const;
void cancel();
void setResistance(float r);
```

##### `class FogOfWar`

**Membres / champs publics (1) :**
```cpp
sf::Image renderMinimap(const std::function<sf::Color(int, int)>& tileColor, int pixelsPerTile = 2, const std::vector<std::pair<sf::Vector2i, sf::Color>>& markers =;
```

**Methodes publiques / signatures (10) :**
```cpp
FogOfWar(int width, int height);
void setOpaqueFunction(std::function<bool(int, int)> fn);
void beginFrame();
void reveal(int cx, int cy, int radius);
void revealAll();
void reset();
FogState at(int x, int y) const;
int countExplored() const;
nlohmann::json toJson() const;
void fromJson(const nlohmann::json& j);
```

### `win/Utils/LocalizationManager.hpp` (4538 octets)

```cpp
#include <win/Utils/LocalizationManager.hpp>
```
- **Namespaces** : `fs`, `win`

#### Classes & Structures

##### `struct win::LanguageChangedEvent` `: public Event`

**Membres / champs publics (3) :**
```cpp
std::string previousLang;
std::string newLang;
std::string getName() const override;
```

##### `class win::LocalizationManager`

**Methodes publiques / signatures (9) :**
```cpp
static LocalizationManager& instance();
void setEventBus(EventBus& bus);
bool loadLanguageFolder(const std::string& folderPath);
bool setLanguage(const std::string& langId);
void setFallbackLanguage(const std::string& langId);
void autoDetectLanguage(const std::string& defaultLang = "en");
const std::string& tr(const std::string& key) const;
const std::string& getCurrentLanguage() const;
const std::vector<std::string>& getAvailableLanguages() const;
```

### `win/Utils/Logger.hpp` (8397 octets)

```cpp
#include <win/Utils/Logger.hpp>
```
- **Namespaces** : `fs`, `win`

#### Enums

- **`win::LogLevel`** : `enum class LogLevel`
  - Valeurs (6) : `Debug`, `Info`, `Warning`, `Error`, `Critical`, `Success`
- **`win::LogCategory`** : `enum class LogCategory`
  - Valeurs (13) : `General`, `Input`, `Render`, `Audio`, `Network`, `Physics`, `Entity`, `Scene`, `Save`, `Loading`, `UI`, `AI`, `Custom`

#### Alias de types

- `using LogCallback = std::function<void(const LogEntry&)>;`

#### Classes & Structures

##### `struct win::LogEntry`

**Membres / champs publics (8) :**
```cpp
LogLevel level;
LogCategory category;
std::string message;
std::string timestamp;
std::string file;
std::string function;
int line;
std::thread::id threadId;
```

**Methodes publiques / signatures (2) :**
```cpp
std::string toString(bool withColors = false) const;
std::string toJson() const;
```

##### `struct win::LoggerConfig`

**Membres / champs publics (19) :**
```cpp
std::string logDirectory = "logs/";
std::string logFileName = "winengine.log";
bool writeToFile = true;
bool writeToConsole = true;
size_t maxFileSizeMB = 10;
int maxBackupFiles = 5;
bool autoRotate = true;
LogLevel minConsoleLevel = LogLevel::Debug;
LogLevel minFileLevel = LogLevel::Debug;
bool showTimestamp = true;
bool showLevel = true;
bool showCategory = true;
bool showThreadId = false;
bool showLocation = false;
bool useColors = true;
std::vector<LogCategory> enabledCategories;
std::vector<LogLevel> enabledLevels;
bool async = true;
size_t bufferSize = 1000;
```

##### `class win::Logger`

**Methodes publiques / signatures (62) :**
```cpp
std::string getLevelString(LogLevel level, bool withColors = false) const;
std::string getCategoryString(LogCategory category) const;
std::string getColorCode(LogLevel level) const;
std::string getResetCode() const;
const LoggerConfig& getConfig() const;
Logger(const Logger&) = delete;
Logger& operator=(const Logger&) = delete;
static Logger& get();
void configure(const LoggerConfig& config);
LoggerConfig& getMutableConfig();
void reset();
void log(LogLevel level, LogCategory category, const std::string& message, const std::string& file = "", const std::string& function = "", int line = 0);
void debug(const std::string& message, LogCategory category = LogCategory::General);
void info(const std::string& message, LogCategory category = LogCategory::General);
void warning(const std::string& message, LogCategory category = LogCategory::General);
void error(const std::string& message, LogCategory category = LogCategory::General);
void critical(const std::string& message, LogCategory category = LogCategory::General);
void success(const std::string& message, LogCategory category = LogCategory::General);
void debugInput(const std::string& message);
void infoInput(const std::string& message);
void warningInput(const std::string& message);
void errorInput(const std::string& message);
void debugRender(const std::string& message);
void infoRender(const std::string& message);
void warningRender(const std::string& message);
void errorRender(const std::string& message);
void debugAudio(const std::string& message);
void infoAudio(const std::string& message);
void warningAudio(const std::string& message);
void errorAudio(const std::string& message);
void debugEntity(const std::string& message);
void infoEntity(const std::string& message);
void warningEntity(const std::string& message);
void errorEntity(const std::string& message);
void debugScene(const std::string& message);
void infoScene(const std::string& message);
void warningScene(const std::string& message);
void errorScene(const std::string& message);
void debugSave(const std::string& message);
void infoSave(const std::string& message);
void warningSave(const std::string& message);
void errorSave(const std::string& message);
void debugLoading(const std::string& message);
void infoLoading(const std::string& message);
void warningLoading(const std::string& message);
void errorLoading(const std::string& message);
void debugAI(const std::string& message);
void infoAI(const std::string& message);
void warningAI(const std::string& message);
void errorAI(const std::string& message);
void addCallback(LogCallback callback);
void removeCallbacks();
void enableCategory(LogCategory category, bool enable = true);
void enableLevel(LogLevel level, bool enable = true);
void enableAll();
void disableAll();
void printStats() const;
Stats getStats() const;
void resetStats();
void flush();
void waitForPending();
void shutdown();
```

### `win/Utils/ObjectPool.hpp` (17855 octets)

```cpp
#include <win/Utils/ObjectPool.hpp>
```
- **Namespaces** : `win`

#### Enums

- **`win::GrowthPolicy`** : `enum class GrowthPolicy`
  - Valeurs (4) : `None`, `Linear`, `Exponential`, `Dynamic`

#### Classes & Structures

##### `struct win::PoolStats`

**Membres / champs publics (8) :**
```cpp
size_t capacity = 0;
size_t activeCount = 0;
size_t freeCount = 0;
size_t peakActive = 0;
size_t totalAcquired = 0;
size_t totalReleased = 0;
size_t timesFull = 0;
float utilization = 0.f;
```

##### `struct win::PoolOptions`

**Membres / champs publics (10) :**
```cpp
size_t initialSize = 32;
size_t maxSize = 0;
GrowthPolicy growthPolicy = GrowthPolicy::Exponential;
size_t growthAmount = 16;
float growthThreshold = 0.8f;
bool threadSafe = false;
bool autoReset = true;
std::function<void(T&)> onAcquire;
std::function<void(T&)> onRelease;
std::function<void(T&)> onReset;
```

##### `class win::ObjectPool`

**Membres / champs publics (1) :**
```cpp
explicit ObjectPool(const PoolOptions<T>& options =;
```

**Methodes publiques / signatures (28) :**
```cpp
explicit ObjectPool(size_t size) : ObjectPool();
~ObjectPool();
T* acquire();
template<typename... Args> T* acquireEmplace(Args&&... args);
T* acquireWait();
T* acquireTimeout(std::chrono::milliseconds timeout);
void release(T* obj);
void releaseIf(std::function<bool(T&)> condition);
void releaseAll();
void forEach(std::function<void(T&)> fn);
void forEachConst(std::function<void(const T&)> fn) const;
template<typename Predicate> T* find(Predicate pred);
template<typename Predicate> std::vector<T*> findAll(Predicate pred);
bool resize(size_t newSize);
void shrinkToFit();
bool grow();
T* get(size_t index);
bool isActive(size_t index) const;
PoolStats getStats() const;
size_t getActiveCount() const;
size_t getFreeCount() const;
size_t getCapacity() const;
bool isFull() const;
float getUtilization() const;
bool isValid(T* obj) const;
void setOnAcquire(std::function<void(T&)> cb);
void setOnRelease(std::function<void(T&)> cb);
void setOnReset(std::function<void(T&)> cb);
```

##### `class win::PoolHandle`

**Methodes publiques / signatures (12) :**
```cpp
PoolHandle() = default;
PoolHandle(ObjectPool<T>& pool) : m_pool(&pool);
~PoolHandle();
PoolHandle(const PoolHandle&) = delete;
PoolHandle& operator=(const PoolHandle&) = delete;
PoolHandle(PoolHandle&& other) noexcept : m_pool(other.m_pool), m_obj(other.m_obj);
PoolHandle& operator=(PoolHandle&& other) noexcept;
T* get() const;
T* operator->() const;
T& operator*() const;
explicit operator bool() const;
void release();
```

### `win/Utils/SaveManager.hpp` (22608 octets)

```cpp
#include <win/Utils/SaveManager.hpp>
```
- **Namespaces** : `fs`, `win`

#### Enums

- **`win::EncryptionType`** : `enum class EncryptionType`
  - Valeurs (3) : `None`, `AES128`, `AES256`
- **`win::CompressionType`** : `enum class CompressionType`
  - Valeurs (3) : `None`, `Zstd`, `ZstdMax`
- **`win::HashType`** : `enum class HashType`
  - Valeurs (3) : `SHA256`, `SHA3_256`, `HMAC_SHA256`
- **`win::RetentionPolicy`** : `enum class RetentionPolicy`
  - Valeurs (5) : `KeepNone`, `KeepLast`, `KeepDaily`, `KeepWeekly`, `KeepMonthly`
- **`win::SaveMode`** : `enum class SaveMode`
  - Valeurs (3) : `Normal`, `Async`, `Diff`
- **`win::SaveSlotType`** : `enum class SaveSlotType`
  - Valeurs (4) : `Auto`, `Quick`, `Manual`, `Checkpoint`
- **`win::SlotState`** : `enum class SlotState`
  - Valeurs (4) : `Empty`, `Occupied`, `Corrupted`, `Locked`
- **`win::ExportFormat`** : `enum class ExportFormat`
  - Valeurs (4) : `JSON`, `INI`, `Binary`, `Encrypted`
- **`win::SaveFormat`** : `enum class SaveFormat`
  - Valeurs (3) : `JSON`, `INI`, `Binary`

#### Classes & Structures

##### `struct win::SaveMetadata`

**Membres / champs publics (19) :**
```cpp
std::string saveName;
std::string timestamp;
int version = 1;
int playtimeSeconds = 0;
int playerLevel = 1;
std::string playerName;
std::string thumbnail;
float fileSizeMB = 0.f;
std::string checksum;
std::string hmacSignature;
SaveSlotType slotType = SaveSlotType::Manual;
SlotState state = SlotState::Empty;
uint64_t saveCounter = 0;
std::string machineId;
std::string sessionId;
nlohmann::json customData;
float compressionRatio = 1.f;
HashType hashType = HashType::HMAC_SHA256;
std::chrono::system_clock::time_point lastModified;
```

**Methodes publiques / signatures (2) :**
```cpp
std::string getFormattedPlaytime() const;
std::string getFormattedDate() const;
```

##### `struct win::RetentionRule`

**Membres / champs publics (2) :**
```cpp
RetentionPolicy policy;
int value;
```

##### `struct win::ChunkData`

**Membres / champs publics (7) :**
```cpp
std::string chunkId;
nlohmann::json data;
std::string checksum;
std::string hmacSignature;
std::chrono::system_clock::time_point lastModified;
size_t compressedSize = 0;
size_t originalSize = 0;
```

##### `struct win::SaveProgress`

**Membres / champs publics (5) :**
```cpp
float percent = 0.f;
std::string currentStep;
bool completed = false;
bool error = false;
std::string errorMessage;
```

##### `class win::SaveManager`

**Membres / champs publics (1) :**
```cpp
sf::Vector2f getVector2(const std::string& key, const sf::Vector2f& defaultValue =;
```

**Methodes publiques / signatures (188) :**
```cpp
SaveManager();
explicit SaveManager(const std::string& filePath);
~SaveManager();
void setFilePath(const std::string& filePath);
void setStandardPaths(const std::string& gameName);
void setSaveMode(SaveMode mode);
void setSaveFormat(SaveFormat format);
void setJsonIndent(int indent);
void setVersion(int version);
void setEncryption(EncryptionType type, const std::string& key);
void setHashType(HashType type);
void setCompression(CompressionType type);
void setZstdCompressionLevel(int level);
void setPbkdf2Iterations(int iterations);
void update(float dt);
void setEventBus(EventBus& bus);
void enableProtection(bool enable);
bool isProtectionEnabled() const;
void setEncryptionKey(const std::string& key);
void setHMACKey(const std::string& key);
void setProtectionKeys(const std::string& encryptionKey, const std::string& hmacKey);
void setOnTamperDetected(std::function<void(const std::string&)> callback);
void onUpgrade(std::function<void(int, nlohmann::json&)> callback);
bool upgradeData(nlohmann::json& data, int fromVersion, int toVersion);
void setSlotsDirectory(const std::string& directory);
std::string getSlotPath(int slot) const;
void refreshSlots();
bool saveSlot(int slot, const std::string& name = "", SaveSlotType type = SaveSlotType::Manual);
bool loadSlot(int slot);
bool deleteSlot(int slot);
bool hasSlot(int slot) const;
bool isSlotOccupied(int slot) const;
bool isSlotCorrupted(int slot) const;
SlotState getSlotState(int slot) const;
SaveMetadata getSlotMetadata(int slot) const;
std::vector<SaveMetadata> listSaves() const;
std::vector<SaveMetadata> listSavesWithMetadata() const;
int getCurrentSlot() const;
int getFreeSlot() const;
int getLastSlot() const;
int getSlotCount() const;
void quickSave();
bool quickLoad();
void autoSave();
bool autoLoad();
bool save();
bool load();
bool saveAs(const std::string& filePath);
bool loadFrom(const std::string& filePath);
bool saveWithProgress(std::function<void(float, const std::string&)> onProgress);
bool loadWithProgress(std::function<void(float, const std::string&)> onProgress);
std::future<bool> saveAsync();
std::future<bool> loadAsync();
void cancelAsync();
bool isSaving() const;
bool isLoading() const;
void beginDiff();
void endDiff();
bool saveDiff();
bool applyDiff();
void clearDiff();
void enableAutoSave(float intervalSeconds = 60.f);
void disableAutoSave();
void setAutoSaveOnSceneChange(bool enabled);
void setAutoSaveOnDamage(bool enabled, float minDamage = 10.f);
void setAutoSaveOnLevelUp(bool enabled);
void enableDebouncedSave(float delaySeconds);
void disableDebouncedSave();
void triggerDebouncedSave();
void enableHotReloading(bool enable, float intervalSeconds = 1.0f);
void setOnHotReload(std::function<void()> callback);
void saveUndoState();
bool undo();
bool redo();
bool canUndo() const;
bool canRedo() const;
void clearUndoHistory();
void setChunksDirectory(const std::string& directory);
bool saveChunk(const std::string& chunkId, const nlohmann::json& data);
nlohmann::json loadChunk(const std::string& chunkId);
bool hasChunk(const std::string& chunkId) const;
void deleteChunk(const std::string& chunkId);
void clearChunks();
void saveAllChunks();
void loadAllChunks();
std::vector<std::string> listChunks() const;
CompressionStats getCompressionStats() const;
void saveEntities(EntityManager& entities, const std::string& key = "entities");
void loadEntities(EntityManager& entities, const std::string& key = "entities");
void saveCamera(Camera2D& camera);
void loadCamera(Camera2D& camera);
void savePreferences(const std::string& filePath);
void loadPreferences(const std::string& filePath);
void setMetadata(const std::string& key, const nlohmann::json& value);
nlohmann::json getMetadata(const std::string& key, const nlohmann::json& defaultValue = nullptr);
bool hasMetadata(const std::string& key) const;
void setThumbnail(const std::string& base64Image);
std::string getThumbnail() const;
void setPlaytime(int seconds);
int getPlaytime() const;
void incrementPlaytime(float dt);
void set(const std::string& key, const nlohmann::json& value);
nlohmann::json get(const std::string& key, const nlohmann::json& defaultValue = nullptr);
bool has(const std::string& key) const;
void remove(const std::string& key);
void clear();
bool isEmpty() const;
void setBool(const std::string& key, bool value);
bool getBool(const std::string& key, bool defaultValue = false);
void setInt(const std::string& key, int value);
int getInt(const std::string& key, int defaultValue = 0);
void setFloat(const std::string& key, float value);
float getFloat(const std::string& key, float defaultValue = 0.f);
void setDouble(const std::string& key, double value);
double getDouble(const std::string& key, double defaultValue = 0.0);
void setString(const std::string& key, const std::string& value);
std::string getString(const std::string& key, const std::string& defaultValue = "");
void setVector2(const std::string& key, float x, float y);
void setVector2(const std::string& key, const sf::Vector2f& vec);
void setColor(const std::string& key, uint8_t r, uint8_t g, uint8_t b, uint8_t a = 255);
void setColor(const std::string& key, const sf::Color& color);
sf::Color getColor(const std::string& key, const sf::Color& defaultValue = sf::Color::White);
void setArray(const std::string& key, const std::vector<std::string>& values);
std::vector<std::string> getArray(const std::string& key) const;
void setIntArray(const std::string& key, const std::vector<int>& values);
std::vector<int> getIntArray(const std::string& key) const;
void setFloatArray(const std::string& key, const std::vector<float>& values);
std::vector<float> getFloatArray(const std::string& key) const;
void setVector2Array(const std::string& key, const std::vector<sf::Vector2f>& values);
std::vector<sf::Vector2f> getVector2Array(const std::string& key) const;
void setBoolArray(const std::string& key, const std::vector<bool>& values);
std::vector<bool> getBoolArray(const std::string& key) const;
void setMap(const std::string& key, const std::unordered_map<std::string, int>& values);
std::unordered_map<std::string, int> getMap(const std::string& key) const;
void setStringMap(const std::string& key, const std::unordered_map<std::string, std::string>& values);
std::unordered_map<std::string, std::string> getStringMap(const std::string& key) const;
void setFloatMap(const std::string& key, const std::unordered_map<std::string, float>& values);
std::unordered_map<std::string, float> getFloatMap(const std::string& key) const;
void setObject(const std::string& key, const nlohmann::json& object);
nlohmann::json getObject(const std::string& key) const;
void protectKey(const std::string& key);
void unprotectKey(const std::string& key);
bool isProtected(const std::string& key) const;
void setReadOnly(const std::string& key, bool readOnly);
bool isReadOnly(const std::string& key) const;
void setAllowPlayerModify(bool allow);
bool getAllowPlayerModify() const;
bool setIfAllowed(const std::string& key, const nlohmann::json& value);
bool verifyIntegrity();
bool validate() const;
void repair();
std::string getFileChecksum();
bool verifySlotIntegrity(int slot);
bool createBackup();
bool restoreBackup();
bool hasBackup() const;
void setMaxAutoBackups(int max);
std::string exportToJson(bool pretty = true) const;
std::string exportToIni() const;
std::vector<uint8_t> exportToBinary() const;
std::string exportToEncrypted() const;
bool importFromJson(const std::string& json);
bool importFromIni(const std::string& ini);
bool importFromBinary(const std::vector<uint8_t>& data);
bool importFromEncrypted(const std::string& encrypted);
bool exportToFile(const std::string& path, ExportFormat format = ExportFormat::JSON);
bool importFromFile(const std::string& path);
bool exportSlot(int slot, const std::string& path, ExportFormat format = ExportFormat::JSON);
bool importToSlot(int slot, const std::string& path);
void setOnSaveComplete(std::function<void(bool, const std::string&)> callback);
void setOnLoadComplete(std::function<void(bool, const std::string&)> callback);
void setOnProgress(std::function<void(float, const std::string&)> callback);
void setOnError(std::function<void(const std::string&)> callback);
void setOnSlotUpdated(std::function<void(int, const SaveMetadata&)> callback);
bool uploadToCloud(const std::string& url, const std::string& token);
bool downloadFromCloud(const std::string& url, const std::string& token);
bool isModified() const;
void markAsSaved();
void markAsModified();
size_t getSize() const;
size_t getRawSize() const;
void printContents() const;
nlohmann::json& getData();
const nlohmann::json& getData() const;
std::string getCurrentTimestamp() const;
void showSaveUI();
void showLoadUI();
std::string getFormattedTimestamp(int slot) const;
```

### `win/Utils/Utilities.hpp` (18167 octets)

```cpp
#include <win/Utils/Utilities.hpp>
```
- **Namespaces** : `win`

#### Classes & Structures

##### `class win::Random`

**Methodes publiques / signatures (14) :**
```cpp
Random() : m_rng(std::chrono::steady_clock::now().time_since_epoch().count());
explicit Random(uint32_t seed) : m_rng(seed);
void setSeed(uint32_t seed);
float range(float min, float max);
double range(double min, double max);
int range(int min, int max);
uint32_t range(uint32_t min, uint32_t max);
bool chance(float percent);
bool boolean();
sf::Color color();
sf::Color color(uint8_t minAlpha, uint8_t maxAlpha);
sf::Vector2f direction();
sf::Vector2f pointInCircle(float radius);
sf::Vector2f pointInRect(const sf::FloatRect& rect);
```

##### `class win::Stopwatch`

**Methodes publiques / signatures (7) :**
```cpp
void start();
void stop();
void reset();
void restart();
float getElapsed() const;
float getElapsedMs() const;
bool isRunning() const;
```

##### `class win::FPSCounter`

**Methodes publiques / signatures (5) :**
```cpp
FPSCounter(float updateInterval = 0.5f) : m_updateInterval(updateInterval);
void update();
float getFPS() const;
float getFrameTime() const;
float getFrameTimeMs() const;
```

##### `class win::ThreadPool`

**Methodes publiques / signatures (5) :**
```cpp
explicit ThreadPool(size_t threads = std::thread::hardware_concurrency());
~ThreadPool();
template<typename F> void enqueue(F&& f);
size_t pendingTasks() const;
void waitForAll();
```

##### `class win::ScopeGuard`

**Methodes publiques / signatures (7) :**
```cpp
explicit ScopeGuard(F&& func) : m_func(std::forward<F>(func));
~ScopeGuard();
void dismiss();
ScopeGuard(ScopeGuard&& other) noexcept : m_func(std::move(other.m_func)), m_active(other.m_active);
ScopeGuard& operator=(ScopeGuard&& other) noexcept;
ScopeGuard(const ScopeGuard&) = delete;
ScopeGuard& operator=(const ScopeGuard&) = delete;
```

##### `class win::Singleton`

**Methodes publiques / signatures (4) :**
```cpp
Singleton(const Singleton&) = delete;
Singleton& operator=(const Singleton&) = delete;
static T& get();
static void destroy();
```

##### `class win::Profiler`

**Methodes publiques / signatures (4) :**
```cpp
void begin(const std::string& name);
void end();
void printStats() const;
void reset();
```

### `win/Utils/VariableStore.hpp` (8240 octets)

```cpp
#include <win/Utils/VariableStore.hpp>
```
- **Namespaces** : `win`

#### Classes & Structures

##### `class win::VariableStore`

**Enums imbriques :**
- `LoadMode` : `Merge`, `Replace`

**Methodes publiques / signatures (28) :**
```cpp
using Variable = std::variant<bool, int, float, std::string>;
using Listener = std::function<void(const std::string& key)>;
virtual ~VariableStore() = default;
void setBool(const std::string& k, bool v);
void setInt(const std::string& k, int v);
void setFloat(const std::string& k, float v);
void setString(const std::string& k, const std::string& v);
int addInt(const std::string& k, int delta);
bool getBool(const std::string& k, bool d = false) const;
int getInt(const std::string& k, int d = 0) const;
float getFloat(const std::string& k, float d = 0.f) const;
std::string getString(const std::string& k, const std::string& d = "") const;
bool hasBool(const std::string& k) const;
bool hasInt(const std::string& k) const;
bool hasFloat(const std::string& k) const;
bool hasString(const std::string& k) const;
bool has(const std::string& k) const;
size_t size() const;
double number(const std::string& k, double d = 0.0) const;
void remove(const std::string& k);
virtual void clear(bool notifyListeners = false);
void setOnChanged(Listener cb);
int subscribe(Listener cb);
void unsubscribe(int id);
nlohmann::json toJson() const;
void fromJson(const nlohmann::json& j, LoadMode mode = LoadMode::Merge);
void toIni(CSimpleIniA& ini, const std::string& section) const;
void fromIni(CSimpleIniA& ini, const std::string& section, LoadMode mode = LoadMode::Merge);
```

---

## Suite WinTools — Application de bureau & ateliers integres

### WinTools

`WinTools` est l'application de bureau dédiée d'intégration **WinEngine** (compilée séparément du jeu). Elle s'ouvre sur un **Accueil** orienté intention : vous choisissez directement ce que vous venez faire sans réinventer Tiled ni vos logiciels audio ou de dessin.

#### Navigation et principes

- **Onglets persistants fermables** : sous la barre de menus, chaque atelier s'ouvre dans un onglet qui garde son état en mémoire lorsque vous basculez vers un autre atelier. Chaque onglet possède un bouton de fermeture (`×`) et un astérisque (`*`) si des modifications ne sont pas enregistrées. **Accueil** reste toujours accessible (`Esc` quitte d'abord le Test Live, puis revient à l'accueil sans fermer vos onglets).
- **« Nouveau » strictement vierge** : créer une nouvelle animation ou un nouveau combattant part d'un document vide (sans preset injecté). Les exemples (**Exemple Idle**, **+ Pack exemple**) ne sont chargés que sur clic explicite.
- **Grille et axes unifiés (`X/Y`, `0,0`)** : tous les viewports (Animation, Entité, FightingCharacter Édition/Live, Particules / VFX, Niveau Tiled) partagent la même grille adaptative à double pas (`WinToolsViewportGrid.hpp`) et l'origine `(0, 0)` visible.
- **Aucune réinvention** : Tiled reste votre éditeur de cartes `.tmx` et vos DAW/logiciels audio restent externes. WinTools connecte directement les formats et sous-systèmes natifs de WinEngine.

#### Ateliers disponibles

##### 1. Animation, Spritesheet Cutter & Palettes (`.anim.json`)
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

##### 2. Entité (`.wtentity.json`)
Assemble une entité réutilisable en liant :
- un projet/clip d'animation (`.anim.json`),
- un fichier `FightingCharacter` optionnel (avec ouverture directe dans l'onglet combattant),
- des slots audio issus de la **Banque Audio**,
- des slots VFX issus du **Connecteur Particules**,
- des propriétés clé/valeur libres.

##### 3. FightingCharacter (`.fighter.json`) + Test Live 60 Hz
- **Nouveau FightingCharacter (vide)** : stats neutres, 0 coup, 0 motion (bouton explicite **+ Pack exemple** pour charger un kit de départ de 3 coups).
- Édition des coups, frame data, hitboxes/hurtboxes/pushboxes directement sur le viewport à grille adaptative, cancels, sons et VFX liés.
- **Test Live** : lance une simulation temps réel branchée sur le sous-système `WinEngine Fighting` (`Esc` quitte le mode live).

##### 4. Niveau Tiled (`.tmx`)
- Connecteur `MapLoader` en lecture/placement d'objets runtime (aucune édition de tuiles).
- Vue centrée par défaut sur **`(0, 0)`**, boutons **Centrer (0,0)** et **Recadrer la carte**, case **Axes** et **Recharger depuis Tiled**.
- Visibilité des calques Tiled, inspection des objets existants, placement d'entités `.wtentity.json` ou de combattants `.fighter.json`, sauvegarde dans la couche runtime du `.tmx`.

##### 5. Banque Audio (`AudioManager`) & Particules / VFX (`ParticleSystem`)
- **Banque Audio** (`.audiobank.json`) : référencement de fichiers `.wav/.ogg/.flac/.mp3`, catégories (Music/SFX/Voice/UI/Ambient), volume, pitch, pan, boucles, effets moteur et écoute live via `win::AudioManager` (sans éditeur waveform/trim).
- **Particules / VFX** : gestion des émetteurs natifs `win::Effects::ParticleSystem`, presets, aperçu sur grille unifiée et sauvegarde/chargement JSON/INI.

#### Compilation (Windows)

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

#### Intégration runtime C++

##### Animations et collisions (`WorldPhysics`)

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

##### Palettes (`.wtpal.json`) — CPU ou shader GLSL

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

#### Guide développeur

Documentation détaillée en français : [Guide HTML](https://www.google.com/search?q=docs%2FGuide_developpeur_WinTools.html).

#### GGPO loopback harness

Le harnais CLI démarre deux sessions P2P GGPO locales sur `127.0.0.1`, vérifie la synchronisation, le rollback sur 120 frames simulées et la convergence déterministe :

```powershell
cmake --build build --target GGPOHarness
.\build\WinTools\GGPOHarness.exe
```

La sortie est enregistrée dans `logs\GGPOHarness.log`.


---

## Sommaire du Tome II

- [Partie I — Apprentissage pas-à-pas de tous les systèmes (16 modules)](#partie-i--apprentissage-pas-à-pas-de-tous-les-systèmes-16-modules)
- [Partie II — Combinaisons de systèmes (6 architectures complètes)](#partie-ii--combinaisons-de-systèmes-6-architectures-complètes)
- [Partie III — Code brut hors WinEngine (C++17, SFML 3, Lua 5.4, ImGui, JSON)](#partie-iii--code-brut-hors-winengine-c17-sfml-3-lua-54-imgui-json)
- [Partie IV — Recettes de mécaniques de plusieurs genres de jeux](#partie-iv--recettes-de-mécaniques-de-plusieurs-genres-de-jeux)
- [Partie V — Finir un projet de A à Z SANS l'aide de l'IA](#partie-v--finir-un-projet-de-a-à-z-sans-laide-de-lia)

---

## Partie I — Apprentissage pas-à-pas de tous les systèmes (16 modules)

### 0. Vue d'ensemble — La boucle exacte de `WinEngine`

Avant d'apprendre chaque module isolément, grave cette image dans ta tête : **tout** passe par cette boucle dans `win::RenderWindow::engineRun()`.

```text
┌──────────────────────────────────────────────────────────────────────┐
│                     win::RenderWindow::engineRun()                   │
│                                                                      │
│   [1] ImGui::SFML::Init(m_window)   (1 seule fois au démarrage)      │
│                          │                                           │
│                          ▼                                           │
│   ┌──────────────────────────────────────────────────────────────┐   │
│   │  BOUCLE PRINCIPALE : tant que window.isOpen()                │   │
│   │                                                              │   │
│   │  ① calcul dt = m_clock.restart().asSeconds()                 │   │
│   │     (plafonné à m_maxFrameTime = 0.033s par défaut)          │   │
│   │                          │                                   │   │
│   │  ② handleEvents()        ▼                                   │   │
│   │     ├── Closed / Resized                                     │   │
│   │     ├── ImGui::SFML::ProcessEvent                            │   │
│   │     ├── SceneManager::handleEvents  (ta scène)               │   │
│   │     ├── InputManager::handleEvents                           │   │
│   │     ├── HUD::handleEvent                                     │   │
│   │     └── LevelEditor::handleEvent                             │   │
│   │                          │                                   │   │
│   │  ③ update(dt)            ▼                                   │   │
│   │     ├── ImGui::SFML::Update   ◄── ImGui démarre SA frame ici │   │
│   │     ├── DebugOverlay::update                                 │   │
│   │     ├── SceneManager::update  ◄── ÉCRIS TON IMGUI ICI !      │   │
│   │     ├── HUD::update                                          │   │
│   │     └── LevelEditor::update                                  │   │
│   │                          │                                   │   │
│   │  ④ render()              ▼                                   │   │
│   │     ├── clear() + fond m_clearColor                          │   │
│   │     ├── SceneManager::render  (jeu / monde 2D)               │   │
│   │     ├── HUD::render + DebugOverlay::render                   │   │
│   │     ├── barres letterbox si actif                            │   │
│   │     ├── LevelEditor::render                                  │   │
│   │     ├── ImGui::SFML::Render   ◄── ImGui est dessiné ici      │   │
│   │     └── m_window.display()                                   │   │
│   └──────────────────────────────────────────────────────────────┘   │
│                          │                                           │
│                          ▼                                           │
│   [5] ImGui::SFML::Shutdown()       (1 seule fois à la fermeture)    │
└──────────────────────────────────────────────────────────────────────┘
```

**Règle d'or** : ne confonds jamais **`update(dt)`** (logique, déplacements, collisions, IA, ImGui) et **`render(window)`** (dessin SFML uniquement : formes, sprites, textes).

---

### 1. Apprendre `Core` (Fenêtre, Scènes, Timers)

```text
   ┌──────────────┐   goToSceneWithFade("jeu")   ┌──────────────┐
   │  MenuScene   │ ───────────────────────────► │   GameScene  │
   │  onEnter()   │                              │  onEnter()   │
   │  update(dt)  │ ◄─────────────────────────── │  update(dt)  │
   │  render(rw)  │        Escape / Menu         │  render(rw)  │
   └──────────────┘                              └──────────────┘
```

**Fonctions clés à connaître avant de coder :**
- `sf::VideoMode({1920, 1080})` : crée une résolution logique 1920×1080 (en SFML 3, la taille est passée entre accolades `{largeur, hauteur}`).
- `window.setResolutionPolicy(win::ResolutionPolicy::SHOW_ALL)` : garde les proportions 16:9 quand tu redimensionnes la fenêtre. Pour une app de bureau ImGui, préfère `EXPAND`.
- `window.getScene().registerScene("nom", scene)` : enregistre une scène existante (par référence, **sans** `shared_ptr`).
- `window.getRenderWindow().getSize()` : donne la vraie taille actuelle en pixels (`sf::Vector2u`).

**Mini-test d'apprentissage (`Core` + `TimerManager` + transition) :**
```cpp
#include <win/Core/Window.hpp>
#include <win/Core/Scene.hpp>
#include <win/Core/TimerManager.hpp>
#include <SFML/Graphics.hpp>

class DemoScene : public win::Scene {
    sf::RectangleShape m_carre;
    float m_vitesse = 300.f;
    int m_compteurSecondes = 0;
    float m_chrono = 0.f;

public:
    DemoScene(win::SceneManager& sm, win::InputManager& in,
              win::DebugOverlay& dbg, win::RenderWindow& win)
        : win::Scene(sm, in, dbg, win) {}

    void onEnter() override {
        m_window.setClearColor(sf::Color(25, 30, 42));
        m_carre.setSize({80.f, 80.f});
        m_carre.setOrigin({40.f, 40.f});
        m_carre.setPosition({960.f, 540.f});
        m_carre.setFillColor(sf::Color(80, 190, 255));
    }

    void onExit() override {}

    void handleEvents(const sf::Event& e) override {
        if (const auto* key = e.getIf<sf::Event::KeyPressed>()) {
            if (key->code == sf::Keyboard::Key::Space) {
                m_carre.setFillColor(sf::Color(255, 180, 60));
            }
        }
    }

    void update(float& dt) override {
        // Chrono manuel (comprendre comment fonctionne un timer)
        m_chrono += dt;
        if (m_chrono >= 1.0f) {
            m_chrono -= 1.0f;
            m_compteurSecondes++;
        }

        // Deplacement classique avec if
        sf::Vector2f pos = m_carre.getPosition();
        if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::Left))  pos.x -= m_vitesse * dt;
        if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::Right)) pos.x += m_vitesse * dt;
        if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::Up))    pos.y -= m_vitesse * dt;
        if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::Down))  pos.y += m_vitesse * dt;
        m_carre.setPosition(pos);

        ImGui::Begin("Core Monitor");
        ImGui::Text("Secondes : %d", m_compteurSecondes);
        ImGui::Text("Position : (%.0f, %.0f)", pos.x, pos.y);
        ImGui::SliderFloat("Vitesse", &m_vitesse, 50.f, 900.f);
        ImGui::End();
    }

    void render(sf::RenderWindow& rw) override {
        // Vue explicite 0..1920 x 0..1080
        sf::View v;
        v.setSize({1920.f, 1080.f});
        v.setCenter({960.f, 540.f});
        rw.setView(v);
        rw.draw(m_carre);
    }
};

int main() {
    win::RenderWindow window("Apprentissage Core", sf::VideoMode({1280, 720}), sf::State::Windowed);
    window.setFrameLimit(60);
    window.setResolutionPolicy(win::ResolutionPolicy::SHOW_ALL);

    DemoScene scene(window.getScene(), window.getInput(), window.getDebug(), window);
    window.getScene().registerScene("demo", scene);
    window.getScene().setScene("demo");
    window.engineRun();
    return 0;
}
```
**Exercice solo (sans IA)** : ajoute une 2e scène `PauseScene` accessible avec `P` qui affiche « PAUSE » et permet de revenir avec `P` ou un bouton ImGui.

---

### 2. Apprendre `Entity` (`Entity` & `EntityManager`)

```text
   EntityManager
   ├── config : EntityManagerConfig { autoRemoveDead, maxEntities }
   ├── entity #1 ("Joueur")  ──► pos, vel, tag="player", alive=true
   ├── entity #2 ("Ennemi")  ──► pos, vel, tag="enemy",  alive=true
   └── entity #3 ("Piece")   ──► pos, vel, tag="coin",   alive=true
```

**Ce qu'il faut retenir :**
- Ne modifie jamais `autoRemoveDead` directement sur `EntityManager`. Utilise toujours :
  `auto cfg = em.getConfig(); cfg.autoRemoveDead = true; em.setConfig(cfg);`
- Pense à donner un **tag** clair à chaque type d'objet (`"player"`, `"enemy"`, `"bullet"`, `"pickup"`).
- **Exercice solo** : fais apparaître 10 entités `"enemy"` alignées sur une ligne, déplace-les vers la gauche, et détruis celles qui sortent de l'écran (`x < 0`).

---

### 3. Apprendre `Input` (`InputManager` & Manettes)

```text
   Clavier / Souris / Manette
              │
              ▼
   ┌─────────────────────────┐
   │  sf::Event (ponctuel)   │  ──► saut, menu, tir unique, Ctrl+S
   │  isKeyPressed (continu) │  ──► marcher, courir, tourner, viser
   └─────────────────────────┘
```

**Piège classique de débutant** :
- Si tu mets le **saut** ou le **clic bouton** dans `isKeyPressed(...)`, il se répète 60 fois par seconde !
- Mets les **actions ponctuelles** dans `handleEvents(const sf::Event& e)` (`e.getIf<sf::Event::KeyPressed>()`).
- Mets les **mouvements continus** dans `update(float& dt)` (`sf::Keyboard::isKeyPressed(...)`).

**Exercice solo** : crée une fonction `lireDirectionJoueur()` qui retourne un `sf::Vector2f` normalisé (longueur = 1 même en diagonale !). Indice : si `x != 0 && y != 0`, divise `x` et `y` par `std::sqrt(x*x + y*y)`.

---

### 4. Apprendre `Graphics` (`Camera2D`, `CameraManager`, `MapLoader`, `FrustumCulling`, `SpriteBatch`)

```text
   MONDE (ex: 4000 x 2000 px)
   ┌──────────────────────────────────────────┐
   │         ┌─────────────────┐              │
   │         │   Camera2D      │ ──► écran    │
   │         │   1920 x 1080   │     visible  │
   │         └─────────────────┘              │
   └──────────────────────────────────────────┘
   FrustumCulling : ne dessine PAS ce qui est hors du rectangle Camera2D !
```

**Rappel critique (`Camera2D.cpp`)** :
- `Camera2D` démarre centrée en `{0, 0}` et `setPosition()` ne modifie `m_view` qu'après `update(dt)`.
- Pour suivre un joueur en douceur (*lerp*), calcule :
  ```cpp
  camPos.x = camPos.x + (target.x - camPos.x) * std::min(1.f, smooth * dt);
  camPos.y = camPos.y + (target.y - camPos.y) * std::min(1.f, smooth * dt);
  ```
- **Exercice solo** : crée un monde de 3000×2000 avec une grille de repères, fais bouger un carré et empêche la caméra de sortir des bords du monde (`std::clamp`).

---

### 5. Apprendre `Animation` (`AnimationSystem`)

```text
   Spritesheet horizontal (ex: 4 frames de 64x64)
   ┌────┬────┬────┬────┐
   │ F0 │ F1 │ F2 │ F3 │   textureRect.position.x = currentFrame * 64
   └────┴────┴────┴────┘
      ▲
      └── avance toutes les (frameDuration) secondes
```

**Comment raisonner sans jamais se tromper :**
1. Une animation = **ligne de sprites** + **largeur/hauteur d'une frame** + **nombre de frames** + **durée par frame** + **boucle oui/non**.
2. Quand l'état du joueur change (`Idle` → `Run` → `Jump` → `Attack`), **change d'animation seulement si c'est une autre animation** (sinon tu la remets à la frame 0 à chaque image et le personnage reste figé !).

---

### 6. Apprendre `Audio` (`AudioManager` + `miniaudio`)

**Les 3 canaux à toujours séparer dans un jeu :**
- **Musique** (1 seule piste en boucle à la fois, volume `0.3` à `0.5`)
- **Effets sonores / SFX** (plusieurs en simultané, volume `0.6` à `1.0`)
- **UI** (clics, validations, erreurs — courts et nets)

**Exercice solo** : branche un son sur le saut, un son sur la pièce ramassée, et ajoute un slider ImGui « Volume Master » qui ajuste le son en direct.

---

### 7. Apprendre `Resources` (`RessourceManager` & `ImageManager`)

**Règle fondamentale** : ne charge **JAMAIS** `texture.loadFromFile(...)` dans `update()` ou `render()` !
Charge tout **une seule fois** dans `onEnter()` (ou dans un `LoadingScreen`), stocke dans `RessourceManager` (ou une `std::unordered_map<std::string, sf::Texture>`), et réutilise la référence.

---

### 8. Apprendre `Physic` (`CollisionSystem` vs `WorldPhysics`)

```text
   Quel système choisir ?
   ├── Jeu arcade / Zelda-like / Shoot'em up / UI simple ──► CollisionSystem (AABB / cercles)
   └── Plateformer réaliste / Chutes / Empilements / Cordes ──► WorldPhysics (Box2D)
```

**Formule AABB brute (à connaître par cœur même si tu utilises un moteur) :**
```cpp
bool chevaucheAABB(float ax, float ay, float aw, float ah,
                   float bx, float by, float bw, float bh) {
    if (ax + aw <= bx) return false; // A trop à gauche
    if (ax >= bx + bw) return false; // A trop à droite
    if (ay + ah <= by) return false; // A trop en haut
    if (ay >= by + bh) return false; // A trop en bas
    return true;                     // Collision !
}
```

---

### 9. Apprendre `Effects` (Particules, Lumières, Météo, Shaders, Transitions)

L'ordre de dessin compte énormément :
```text
   1. Fond / Ciel / ParallaxSystem
   2. Carte (MapLoader) + Ombres
   3. Entités (joueur, ennemis, objets) + Trail
   4. ParticleSystem + Weather (pluie/neige)
   5. LightSystem (calque d'éclairage / nuit)
   6. TextEffect (dégâts flottants "-25 !")
   7. HUD / ImGui / Transition
```
**Règle d'or** : un jeu paraît « pro » avec 3 petits effets simples : **particules d'impact**, **petit screen shake** (0.12s) et **dégât flottant**.

---

### 10. Apprendre `AI` (La pyramide complète de l'IA)

```text
                    ┌──────────────┐
                    │  GOAPPlanner │  ← Planifie plusieurs étapes (Survivre, Soigner, Attaquer)
                    ├──────────────┤
                    │ BehaviorTree │  ← Décisions modulaires (Selector / Sequence)
                    ├──────────────┤
                    │     FSM      │  ← États simples (Patrouille / Alerte / Poursuite / Attaque)
                    ├──────────────┤
                    │SensorySystem │  ← Vision + Ouïe (qui vois-je ? qui ai-je entendu ?)
                    ├──────────────┤
                    │  Pathfinder  │  ← Comment aller du point A au point B ?
                    └──────────────┘
                     Orchestré par : AIManager (+ FormationSystem pour escouades)
```

**Pièges vérifiés dans WinEngine (à connaître)** :
- `GOAPGoal` est passé par référence constante/valeur à `addGoal(goal)`.
- `AIManager::reset()` ne deadlock plus depuis le correctif verrou.
- Dans `createGuardAI()`, toujours vérifier que la distance entre deux waypoints est `> 1e-4f` pour éviter une division par zéro lors de la normalisation.

---

### 11. Apprendre `Gameplay` (Les 7 modules)

| Module | Rôle principal | À combiner souvent avec |
|---|---|---|
| `InventorySystem` | Sac, équipements, recettes, JSON | `CraftSystem`, `QuestSystem`, `HUD` |
| `AchievementSystem` | Succès, progression, notifications | `EventBus`, `SaveManager` |
| `SkillTree` | Compétences, prérequis, points, reset | `InventorySystem`, `FightingSystem` |
| `QuestSystem` | Quêtes actives, objectifs, récompenses | `DialogueSystem`, `InventorySystem` |
| `FightingSystem` | Coups, garde, dégâts, frame data, KO | `AnimationSystem`, `ParticleSystem` |
| `DialogueSystem` | Dialogues à choix, portraits, drapeaux | `QuestSystem`, `AudioManager` |
| `LightNovelSystem` | Scènes narratives, fondus, choix, texte | `DialogueSystem`, `SaveManager` |

---

### 12. Apprendre `UI` & `Editor` (`HUD`, `Button`, `DebugOverlay`, `NavigationSystem`, `LevelEditor`)

- Pour un **jeu** : utilise `HUD` (TGUI) + `Button` + `NavigationSystem`.
- Pour un **logiciel de bureau, éditeur de données, ou outil de debug** : utilise **ImGui-SFML** dans `Scene::update(float& dt)`.
- Pour les tests rapides : affiche les FPS, position joueur et compteurs d'entités dans `DebugOverlay` ou une petite fenêtre ImGui.

---

### 13. Apprendre `Scripting` (`LuaManager`)

Pourquoi utiliser Lua ? Pour modifier les dialogues, quêtes, vagues d'ennemis et équilibrages **sans recompiler le C++**.
```text
   C++ (moteur rapide : rendu, physique, audio)
          ◄──────── API exposée (setHP, playSound, spawnEnemy) ────────►
   Lua (logique souple : scripts de niveaux, boss, quêtes, events)
```
Note vérifiée : un ancien log de `LuaManager.cpp` indique encore que les bindings IA étaient désactivés ; pense à vérifier dans le header ce qui est réellement exposé avant d'appeler une fonction Lua.

---

### 14. Apprendre `Network` (`PeerToPeerLocal`, `GGPOIntegration`, `EOSManager`)

- Commence **toujours** par un jeu **100 % local** qui fonctionne parfaitement.
- Pour du **multi local / LAN**, teste `PeerToPeerLocal`.
- Pour du **jeu de combat en ligne**, `GGPOIntegration` (rollback) est activé par défaut dans CMake (`WINENGINE_ENABLE_GGPO=ON`).
- `EOSManager` (Epic Online Services) est désactivé par défaut et ses fonctions `login`, `createLobby`, `joinLobby` sont encore provisoires.

---

### 15. Apprendre `Utils` (`EventBus`, `FixedTimestep`, `ObjectPool`, `SaveManager`, `LocalizationManager`, `Logger`, `Utilis`)

- **`EventBus`** : évite de tout coupler. Au lieu que `Enemy` connaisse `AchievementSystem` ET `HUD` ET `AudioManager`, l'ennemi publie `EnemyKilled` et les autres systèmes réagissent !
- **`ObjectPool`** : réutilise les balles/particules au lieu de faire `new`/`delete` 100 fois par seconde.
- **`SaveManager`** : persistance JSON propre.
- **`FixedTimestep`** : stabilité physique identique sur un PC 60 Hz et un PC 240 Hz.

---

## Partie II — Combinaisons de systèmes (6 architectures complètes)

### Combinaison 1 : Action-RPG 2D
```text
  [InputManager] ──► [Entity (Joueur)] ──► [AnimationSystem]
                          │
                    hitbox attaque
                          ▼
                  [CollisionSystem] ──► [Enemy + FightingSystem]
                          │
              ┌───────────┼───────────┐
              ▼           ▼           ▼
       [ParticleSys] [AudioMgr] [EventBus] ──► [AchievementSys]
                                            └─► [QuestSystem]
                                            └─► [InventorySys (loot)]
```
**Flux concret** : le joueur frappe → `CollisionSystem` détecte l'ennemi → `takeDamage()` baisse ses PV → `ParticleSystem` + `TextEffect` + `AudioManager` jouent le feedback → à `PV == 0`, `EventBus` déclenche la progression de quête, le drop d'objet dans `InventorySystem` et la vérification d'un succès.

### Combinaison 2 : Infiltration / IA Tactique
```text
  [SensorySystem] (cône vision + bruit des pas)
         │
         ▼
   [FSM] : Patrouille ──► Suspect ──► Alerte ──► Poursuite
         │                                         │
         ▼                                         ▼
   [Pathfinder]                             [GOAPPlanner]
   (suivre waypoints)                    (se cacher / se soigner / alerter)
```

### Combinaison 3 : Plateformer 2D nerveux
`FixedTimestep` (pas fixe 1/60s) + `CollisionSystem`/`WorldPhysics` + `Camera2D` (suivi lissé + léger look-ahead devant le joueur) + `ParallaxSystem` (3 couches de décor) + `Trail` (dash) + `TimerManager` (coyote time / respawn).

### Combinaison 4 : Visual Novel & RPG narratif
`LightNovelSystem` (fonds, portraits, fondus) + `DialogueSystem` (branches & conditions) + `QuestSystem` (objectifs débloqués par les choix) + `LocalizationManager` (FR/EN) + `SaveManager` (sauvegarde du nœud courant + drapeaux).

### Combinaison 5 : Survie & Craft
`InventorySystem` + `CraftSystem` (recettes) + `Weather` (pluie/tempête) + `LightSystem` (jour/nuit + torche) + `ObjectPool` (ressources & projectiles) + `SaveManager` (sauvegarde automatique toutes les 60s).

### Combinaison 6 : Logiciel de bureau professionnel (non-jeu)
`win::RenderWindow` (`EXPAND`) + 1 `win::Scene` racine + **ImGui-SFML** (barre de menu, onglets, tables triables, formulaires, modales) + `nlohmann::json` (sauvegarde `Ctrl+S`) + export CSV (`;`) pour Excel.

---

## Partie III — Code brut hors WinEngine (C++17, SFML 3, Lua 5.4, ImGui, JSON)

Tout moteur a des limites. Pour finir un vrai projet sans dépendre de l'IA, tu dois savoir écrire confortablement ces **5 briques brutes**.

### A. C++17 brut — L'essentiel pour être autonome

#### 1. Variables, conditions `if/else`, boucles
```cpp
int vies = 3;
float energie = 75.5f;
bool estInvincible = false;

if (vies <= 0) {
    // Game over
} else if (vies == 1) {
    // Derniere chance !
} else {
    // Continue de jouer
}

// Boucle classique sur un vector
std::vector<int> scores = {100, 250, 400};
for (size_t i = 0; i < scores.size(); ++i) {
    // acces : scores[i]
}
```

#### 2. `struct` vs `class` et séparation `.hpp` / `.cpp`
- Mets les **données simples** (coordonnées, stats, item) dans un `struct`.
- Mets la **logique protégée** dans une `class`.
- Dans le `.hpp` : **déclarations** seulement + `#pragma once`.
- Dans le `.cpp` : **implémentations** des fonctions (`MaClasse::maMethode() { ... }`).

#### 3. Les 3 conteneurs STL que tu utiliseras 90 % du temps
- `std::vector<T>` : liste dynamique (ennemis, balles, tâches, notes).
- `std::unordered_map<std::string, T>` : dictionnaire clé → valeur (inventaire par ID, traductions, textures).
- `std::unique_ptr<T>` : pointeur propriétaire unique (détruit automatiquement, zéro fuite mémoire).

#### 4. Les 4 crashs les plus fréquents (et comment les repérer en 10 secondes)
```text
  1. Pointeur nul (Segmentation fault)
     └── Tu as fait ptr->methode() sans vérifier if (ptr != nullptr) !

  2. Index hors limites
     └── vec[i] alors que i < 0 ou i >= vec.size() !

  3. Division par zéro
     └── a / b alors que b == 0.f (fréquent sur vecteurs nuls ou zoom == 0) !

  4. Itérateur invalidé (Use-after-free)
     └── Tu supprimes un élément d'un vector PENDANT une boucle for(auto& x : vec) !
         Solution : stocke l'id/index à supprimer, puis erase() APRÈS la boucle.
```

---

### B. SFML 3 brut (en résolution logique 1920×1080)

Les différences clés à ne **jamais** oublier en SFML 3 :
- `sf::VideoMode({1920, 1080})` (accolades obligatoires)
- `sf::Keyboard::Key::Space` (scoped enum `Key::`)
- `while (std::optional event = window.pollEvent())`
- `if (const auto* key = event->getIf<sf::Event::KeyPressed>())`
- `sf::Sprite` demande une texture valide dès la construction (`sf::Sprite sprite(texture);`)
- `sf::Text` demande une police dès la construction (`sf::Text text(font, "Bonjour", 32);`)

---

### C. Lua 5.4 brut — Le mini-manuel complet

```lua
-- Commentaire sur une ligne
local nom = "Hero"          -- variable locale (TOUJOURS mettre local !)
local hp = 100
local vivant = true

-- Table = liste OU dictionnaire
local inventaire = { "Epee", "Potion", "Cle" }
local stats = { force = 12, defense = 8, vitesse = 15.5 }

-- Condition
if hp <= 0 then
    vivant = false
    print(nom .. " est KO !")
elseif hp < 30 then
    print("Attention, PV bas !")
else
    print("Tout va bien.")
end

-- Boucle numerique (commence a 1 en Lua, pas 0 !)
for i = 1, #inventaire do
    print(i, inventaire[i])
end

-- Boucle sur dictionnaire
for cle, valeur in pairs(stats) do
    print(cle .. " = " .. tostring(valeur))
end

-- Fonction reutilisable
local function calculerDegats(attaque, defense)
    local degats = attaque - math.floor(defense * 0.5)
    if degats < 1 then
        degats = 1
    end
    return degats
end

print("Degats infliges :", calculerDegats(stats.force, stats.defense))
```

**Piège Lua n°1** : les tableaux commencent à l'index **`1`** (pas `0` !).
**Piège Lua n°2** : si tu oublies `local`, la variable devient **globale** et peut écraser une autre variable d'un autre script !

---

### D. ImGui brut — Les briques de base pour outils & logiciels

```cpp
// Fenetre plein ecran redimensionnable automatiquement
const ImGuiViewport* vp = ImGui::GetMainViewport();
ImGui::SetNextWindowPos(vp->WorkPos);
ImGui::SetNextWindowSize(vp->WorkSize);

ImGui::Begin("MonOutil", nullptr,
             ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize |
             ImGuiWindowFlags_NoMove | ImGuiWindowFlags_MenuBar);

// Buffer texte C (compatible toutes versions ImGui sans imgui_stdlib.h)
static char recherche[128] = "";
ImGui::InputTextWithHint("##search", "Rechercher...", recherche, sizeof(recherche));

// Boutons dans une boucle : TOUJOURS PushID / PopID !
for (int i = 0; i < 5; ++i) {
    ImGui::PushID(i);
    if (ImGui::Button("Action")) {
        // sait exactement quelle ligne i a ete cliquee
    }
    ImGui::PopID();
}

// Tableau propre
if (ImGui::BeginTable("MaTable", 3, ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg)) {
    ImGui::TableSetupColumn("ID");
    ImGui::TableSetupColumn("Nom");
    ImGui::TableSetupColumn("Valeur");
    ImGui::TableHeadersRow();

    ImGui::TableNextRow();
    ImGui::TableNextColumn(); ImGui::Text("1");
    ImGui::TableNextColumn(); ImGui::TextUnformatted("Exemple");
    ImGui::TableNextColumn(); ImGui::Text("%.2f", 42.5f);
    ImGui::EndTable();
}

ImGui::End();
```

---

### E. `nlohmann::json` brut — Sauvegarder et charger sans jamais crasher

```cpp
#include <nlohmann/json.hpp>
#include <fstream>
using json = nlohmann::json;

// SAUVEGARDE
json j;
j["joueur"] = "Alex";
j["niveau"] = 5;
j["position"] = { {"x", 420.f}, {"y", 310.f} };
j["items"] = json::array({ "epee", "bouclier", "potion" });

std::ofstream out("save.json");
if (out.is_open()) {
    out << j.dump(2); // 2 = indentation lisible
}

// CHARGEMENT SECURISE (.value() evite les crashs si une cle manque !)
std::ifstream in("save.json");
if (in.is_open()) {
    try {
        json data;
        in >> data;
        std::string nom = data.value("joueur", "Inconnu");
        int niveau = data.value("niveau", 1);
    } catch (const std::exception& e) {
        // Fichier corrompu : garder les valeurs par defaut
    }
}
```

---

## Partie IV — Recettes de mécaniques de plusieurs genres de jeux

### Recette 1 : Plateformer nerveux (Coyote Time + Jump Buffer + Gravité variable)

```text
  Plateforme
  ═══════════╗
             ║   coyote time (0.12s)
             ╚───► tu peux encore sauter juste après avoir quitté le bord !

  Avant de toucher le sol :
      [appui ESPACE] ──► jump buffer (0.12s) ──► saute dès l'atterrissage !
```

```cpp
struct PlayerPlatformer {
    sf::Vector2f pos{200.f, 500.f};
    sf::Vector2f vel{0.f, 0.f};
    bool onGround = false;

    float coyoteTimer = 0.f;      // temps restant apres avoir quitte le sol
    float jumpBufferTimer = 0.f;  // temps restant pour memoriser l'appui saut
    const float coyoteMax = 0.12f;
    const float jumpBufferMax = 0.12f;
    const float gravityUp = 1500.f;
    const float gravityFall = 2400.f; // chute plus rapide = meilleur "feeling"
    const float jumpSpeed = 720.f;

    void onJumpPressed() {
        jumpBufferTimer = jumpBufferMax;
    }

    void update(float dt, bool jumpHeld) {
        if (onGround) {
            coyoteTimer = coyoteMax;
        } else {
            coyoteTimer = std::max(0.f, coyoteTimer - dt);
        }

        if (jumpBufferTimer > 0.f) {
            jumpBufferTimer = std::max(0.f, jumpBufferTimer - dt);
        }

        // Declenche le saut si buffer + coyote valides
        if (jumpBufferTimer > 0.f && coyoteTimer > 0.f) {
            vel.y = -jumpSpeed;
            onGround = false;
            coyoteTimer = 0.f;
            jumpBufferTimer = 0.f;
        }

        // Gravite variable : si on relache saut en montant, on coupe la montee
        if (vel.y < 0.f) {
            float g = jumpHeld ? gravityUp : gravityUp * 2.2f;
            vel.y += g * dt;
        } else {
            vel.y += gravityFall * dt;
        }

        pos += vel * dt;
    }
};
```

---

### Recette 2 : Action-RPG (Hitstop, Invincibilité Frames, Knockback, Combo)

```text
  Attaque touche !
  ├── 1. Baisse les PV de l'ennemi
  ├── 2. Hitstop = 0.05s (gèle la logique brièvement = sensation d'impact !)
  ├── 3. Knockback = pousse l'ennemi en arrière
  ├── 4. I-Frames = 0.60s (clignote et ignore les coups suivants)
  └── 5. Camera shake = 0.12s
```

```cpp
struct CombatState {
    float hitstopTimer = 0.f;
    float iFrameTimer = 0.f;
    int comboStep = 0;
    float comboWindowTimer = 0.f;

    bool triggerAttack() {
        if (comboWindowTimer > 0.f) {
            comboStep = (comboStep + 1) % 3; // Combo 3 coups : 0 -> 1 -> 2
        } else {
            comboStep = 0;
        }
        comboWindowTimer = 0.65f;
        return true;
    }

    bool canTakeDamage() const { return iFrameTimer <= 0.f; }

    void onHitDealt() { hitstopTimer = 0.05f; }
    void onHitTaken() { iFrameTimer = 0.60f; }

    bool updateTimers(float dt) {
        if (iFrameTimer > 0.f) iFrameTimer = std::max(0.f, iFrameTimer - dt);
        if (comboWindowTimer > 0.f) {
            comboWindowTimer = std::max(0.f, comboWindowTimer - dt);
            if (comboWindowTimer <= 0.f) comboStep = 0;
        }
        if (hitstopTimer > 0.f) {
            hitstopTimer = std::max(0.f, hitstopTimer - dt);
            return false; // true = monde normal, false = freeze frame !
        }
        return true;
    }
};
```

---

### Recette 3 : Jeu de combat (Frame Data : Startup / Active / Recovery)

```text
   Coup de poing léger (12 frames à 60 FPS)
   ┌──────────┬──────────┬──────────────┐
   │ STARTUP  │  ACTIVE  │   RECOVERY   │
   │  3 fr    │   3 fr   │     6 fr     │
   │ (prépa)  │ (touche) │  (vulnérable)│
   └──────────┴──────────┴──────────────┘
```
- **Startup** : le coup démarre mais ne touche pas encore.
- **Active** : la hitbox est allumée, peut toucher ou être parée.
- **Recovery** : le coup revient ; si tu as raté, l'adversaire peut punir !
- **Cancel** : permettre d'interrompre le recovery d'un coup faible pour lancer un coup fort si le coup a touché.

---

### Recette 4 : Shooter 2D (Object Pool + Cadence de tir + Rechargement + Camera Shake)

```cpp
struct Bullet {
    bool active = false;
    sf::Vector2f pos{0.f, 0.f};
    sf::Vector2f vel{0.f, 0.f};
    float life = 0.f;
};

struct Weapon {
    std::vector<Bullet> pool;
    int ammo = 12;
    int maxAmmo = 12;
    float fireCooldown = 0.f;
    float reloadTimer = 0.f;

    Weapon() : pool(100) {} // 100 balles pre-allouees, ZERO new/delete en jeu !

    void fire(const sf::Vector2f& start, const sf::Vector2f& dir) {
        if (fireCooldown > 0.f || reloadTimer > 0.f) return;
        if (ammo <= 0) { reloadTimer = 1.2f; return; }

        for (auto& b : pool) {
            if (!b.active) {
                b.active = true;
                b.pos = start;
                b.vel = dir * 1100.f;
                b.life = 2.0f;
                ammo--;
                fireCooldown = 0.14f;
                return;
            }
        }
    }

    void update(float dt) {
        if (fireCooldown > 0.f) fireCooldown -= dt;
        if (reloadTimer > 0.f) {
            reloadTimer -= dt;
            if (reloadTimer <= 0.f) ammo = maxAmmo;
        }
        for (auto& b : pool) {
            if (!b.active) continue;
            b.pos += b.vel * dt;
            b.life -= dt;
            if (b.life <= 0.f) b.active = false;
        }
    }
};
```

---

### Recette 5 : Infiltration / IA (Cône de vision par produit scalaire)

```text
         Ennemi regardant à droite (dir = {1, 0})
                ╱
               ╱  angle <= 35°
         ●───────►  Joueur dans le cône ?
               ╲
                ╲  distance <= portéeVision (ex: 380 px)
```

```cpp
bool peutVoirJoueur(const sf::Vector2f& enemyPos,
                    const sf::Vector2f& enemyForwardNorm,
                    const sf::Vector2f& playerPos,
                    float porteeMax,
                    float cosDemiAngle) {
    sf::Vector2f d = playerPos - enemyPos;
    float distSq = d.x * d.x + d.y * d.y;
    if (distSq > porteeMax * porteeMax || distSq < 0.0001f) return false;

    float dist = std::sqrt(distSq);
    sf::Vector2f dirVersJoueur{ d.x / dist, d.y / dist };

    // Produit scalaire : 1.0 = pile devant, 0.0 = sur le côté, -1.0 = derrière
    float dot = enemyForwardNorm.x * dirVersJoueur.x +
                enemyForwardNorm.y * dirVersJoueur.y;
    return dot >= cosDemiAngle; // ex: cos(35 deg) ~= 0.819f
}
```

---

### Recette 6 : Survie (Cycle Jour/Nuit + Faim/Endurance)

```cpp
struct SurvivalCycle {
    float timeOfDay = 0.25f; // 0.0=minuit, 0.5=midi, 1.0=minuit
    float dayDuration = 120.f;
    float hunger = 100.f;
    float stamina = 100.f;

    void update(float dt, bool isSprinting) {
        timeOfDay += dt / dayDuration;
        if (timeOfDay >= 1.f) timeOfDay -= 1.f;

        hunger = std::max(0.f, hunger - 0.6f * dt);

        if (isSprinting && stamina > 0.f) {
            stamina = std::max(0.f, stamina - 25.f * dt);
        } else {
            stamina = std::min(100.f, stamina + 14.f * dt);
        }
    }

    // 0.0 = jour plein, 0.72 = nuit sombre (alpha d'un calque bleu fonce)
    float getNightDarkness() const {
        float sun = std::sin(timeOfDay * 3.14159265f); // 0 la nuit, 1 à midi
        return std::clamp((1.f - sun) * 0.72f, 0.f, 0.72f);
    }
};
```

---

## Partie V — Finir un projet de A à Z SANS l'aide de l'IA

### 1. La carte complète de l'idée jusqu'au `.exe` final

```text
  [1. IDÉE EN 1 PHRASE]
          │
          ▼
  [2. PAPIER / MVP] ──► max 3 mécaniques principales ! (coupe tout le reste)
          │
          ▼
  [3. PROTOTYPE GRIS] ──► des carrés colorés qui BOUGENT et qui sont FUN
          │
          ▼
  [4. VERTICAL SLICE] ──► 1 niveau complet (début -> jeu -> victoire/défaite)
          │
          ▼
  [5. CONTENU & POLISH] ──► graphismes, sons, particules, UI, sauvegarde
          │
          ▼
  [6. TEST & BUGFIX] ──► faire tester par quelqu'un d'autre sans rien expliquer
          │
          ▼
  [7. RELEASE] ──► build Release + DLLs + assets + archive ZIP finale
```

**Le secret des créateurs qui finissent leurs jeux** : ils ne commencent **jamais** par 200 objets, 10 boss et un scénario de 40 pages. Ils font d'abord **1 salle, 1 joueur, 1 ennemi, 1 objectif** qui tourne du début à la fin.

---

### 2. Architecture de dossiers propre pour un projet solo

```text
MonProjet/
├── CMakeLists.txt (ou MonProjet.cbp)
├── assets/
│   ├── images/
│   ├── audio/
│   ├── fonts/
│   ├── maps/
│   └── scripts/          ← fichiers .lua
├── saves/                ← JSON de sauvegarde
├── include/
│   ├── Core/
│   ├── Gameplay/
│   └── UI/
└── src/
    ├── main.cpp          ← ultra court : crée la fenêtre et lance la scène
    ├── Core/
    ├── Gameplay/
    └── UI/
```

---

### 3. La méthode de débogage en 6 étapes (sans jamais paniquer)

Quand ton code plante ou fait n'importe quoi :
1. **Reproduire** : note exactement comment provoquer le bug 100 % du temps.
2. **Lire la première erreur** : si le compilateur affiche 40 erreurs, **ne lis que la #1** (souvent les 39 autres disparaissent quand tu corriges la #1).
3. **Afficher les vraies valeurs** : ajoute `std::cout << "DEBUG pos=" << pos.x << " hp=" << hp << "\n";` (ou une petite fenêtre ImGui).
4. **Isoler** : désactive temporairement une moitié de la fonction pour savoir dans quelle moitié se cache le bug.
5. **Corriger la cause**, pas le symptôme.
6. **Re-tester** le bug + ce qui marchait juste avant.

---

### 4. Programme d'entraînement progressif (de débutant à 100 % autonome)

| Niveau | Projet à faire seul (sans IA) | Ce que tu maîtrises à la fin |
|---|---|---|
| **Niveau 1** | **Pong** ou **Esquive de carrés** (1 scène, score, game over, relancer) | Boucle de jeu, `dt`, AABB, texte, états |
| **Niveau 2** | **Mini Plateformer 1 écran** (plateformes, pièces, saut + coyote time, son) | Gravité, collisions résolues, caméra, audio |
| **Niveau 3** | **Mini Logiciel de bureau** (notes ou stock avec ImGui + sauvegarde JSON + CSV) | CRUD, buffers `char[]`, tables ImGui, fichiers |
| **Niveau 4** | **Arène Action-RPG** (ennemis IA patrouille/poursuite, inventaire, quêtes, Lua) | Combinaison de 6+ systèmes WinEngine |
| **Niveau 5** | **Ton vrai jeu / logiciel publié** (menu, options, sauvegarde, 3+ niveaux, build Release) | Cycle de production complet de A à Z |

---

### 5. Checklist finale avant de distribuer ton `.exe`

- [ ] Compilé en mode **Release** (pas Debug).
- [ ] Aucun chemin absolu `C:\Users\...` écrit en dur dans le code (tout en chemins relatifs `assets/...`).
- [ ] Toutes les **DLL** nécessaires sont à côté de l'exécutable.
- [ ] Tester dans un **nouveau dossier vide** sur ton bureau (ou sur un autre PC) pour vérifier qu'il ne manque ni fichier ni police ni image.
- [ ] Sauvegarde / chargement testés avec un fichier **absent** (premier lancement) et un fichier **vide/corrompu**.
- [ ] Fermeture propre de la fenêtre (`X`) et raccourci `Échap` fonctionnels.
- [ ] Aucun crash en redimensionnant la fenêtre (petite, grande, plein écran).

---

*Fin du Tome II — Tu disposes maintenant du dictionnaire complet de WinEngine ET du grimoire d'apprentissage autonome.*


# TOME III — GRAND RECUEIL D'EXEMPLES `main.cpp` COMPLETS (PRÊTS À COMPILER)

Chaque section ci-dessous contient un **`main.cpp` complet**, autonome, prêt à copier-coller dans ton projet lié à `libWinEngine.a`.
Les exemples graphiques suivent l'architecture officielle de WinEngine : **`win::RenderWindow` + `win::Scene` + `registerScene()` + `setScene()` + `engineRun()`**.
> **Rappel important** : si tu utilises `ImGui::StyleColorsDark()` ou `ImGui::GetStyle()`, appelle-les dans `render()` (avec un booléen `m_styleInit`), **pas** dans `onEnter()`, car `ImGui::SFML::Init()` est exécuté au début de `engineRun()`.

---

## 1. Core — Fenêtre, Scènes & Timers (`RenderWindow`, `Scene`, `SceneManager`, `TimerManager`)

```cpp
// main_core_exemple.cpp
#include "win/Core/Window.hpp"
#include "win/Core/Scene.hpp"
#include "win/Core/TimerManager.hpp"
#include "win/Utils/FixedTimestep.hpp"
#include <SFML/Graphics.hpp>
#include <iostream>

class JeuScene : public win::Scene {
private:
    win::TimerManager m_timers;
    win::FixedTimestep m_fixed{1.f / 60.f};
    sf::CircleShape m_player{28.f};
    sf::Vector2f m_pos{640.f, 360.f};
    int m_ticks = 0;

public:
    JeuScene(win::SceneManager& sm, win::InputManager& input,
             win::DebugOverlay& debug, win::RenderWindow& window)
        : win::Scene(sm, input, debug, window) {}

    void onEnter() override {
        m_window.setClearColor(sf::Color(20, 24, 34));
        m_player.setOrigin({28.f, 28.f});
        m_player.setFillColor(sf::Color(80, 175, 255));
        m_player.setOutlineThickness(3.f);
        m_player.setOutlineColor(sf::Color::White);

        // Exécute une action toutes les 2 secondes
        m_timers.setInterval(2.0f, [this]() {
            std::cout << "[Timer] Ticks fixes ecoules : " << m_ticks << "\n";
        });
    }

    void onExit() override {
        std::cout << "Sortie de JeuScene\n";
    }

    void handleEvents(const sf::Event& e) override {
        if (const auto* kp = e.getIf<sf::Event::KeyPressed>()) {
            if (kp->code == sf::Keyboard::Key::Escape) {
                m_window.getRenderWindow().close();
            }
        }
    }

    void update(float& dt) override {
        m_timers.update(dt);

        // Simulation déterministe à 60 Hz via FixedTimestep
        m_fixed.update(dt, [this](float fixedDt) {
            ++m_ticks;
            const float speed = 280.f;
            if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::D) || sf::Keyboard::isKeyPressed(sf::Keyboard::Key::Right))
                m_pos.x += speed * fixedDt;
            if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::A) || sf::Keyboard::isKeyPressed(sf::Keyboard::Key::Left))
                m_pos.x -= speed * fixedDt;
            if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::W) || sf::Keyboard::isKeyPressed(sf::Keyboard::Key::Up))
                m_pos.y -= speed * fixedDt;
            if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::S) || sf::Keyboard::isKeyPressed(sf::Keyboard::Key::Down))
                m_pos.y += speed * fixedDt;
        });

        m_player.setPosition(m_pos);
    }

    void render(sf::RenderWindow& rw) override {
        rw.draw(m_player);
    }
};

int main() {
    win::RenderWindow window("WinEngine - Core Exemple",
                             sf::VideoMode({1280u, 720u}), sf::State::Windowed);
    window.setFrameLimit(60);

    JeuScene jeu(window.getScene(), window.getInput(), window.getDebug(), window);
    window.getScene().registerScene("jeu", jeu);
    window.getScene().setScene("jeu");

    window.engineRun();
    return 0;
}
```

---

## 2. Entity & Input — Créer un joueur, ses composants et lire le clavier

```cpp
// main_entity_input_exemple.cpp
#include "win/Core/Window.hpp"
#include "win/Core/Scene.hpp"
#include "win/Entity/EntityManager.hpp"
#include <SFML/Graphics.hpp>
#include <iostream>

class EntityScene : public win::Scene {
private:
    win::EntityManager m_entities;
    win::Entity* m_hero = nullptr;
    sf::RectangleShape m_box{{48.f, 48.f}};

public:
    EntityScene(win::SceneManager& sm, win::InputManager& input,
                win::DebugOverlay& debug, win::RenderWindow& window)
        : win::Scene(sm, input, debug, window) {}

    void onEnter() override {
        m_window.setClearColor(sf::Color(18, 22, 30));
        m_box.setOrigin({24.f, 24.f});
        m_box.setFillColor(sf::Color(100, 220, 130));

        // Création du joueur dans EntityManager
        m_hero = m_entities.createEntity("Hero");
        if (m_hero) {
            m_hero->setPosition({400.f, 300.f});
            m_hero->addHealthComponent(120.f);
            m_hero->addManaComponent(60.f);
        }
    }

    void onExit() override {}
    void handleEvents(const sf::Event&) override {}

    void update(float& dt) override {
        if (!m_hero) return;
        sf::Vector2f dir{0.f, 0.f};
        if (m_input.isKeyPressed(sf::Keyboard::Key::Right)) dir.x += 1.f;
        if (m_input.isKeyPressed(sf::Keyboard::Key::Left))  dir.x -= 1.f;
        if (m_input.isKeyPressed(sf::Keyboard::Key::Down))  dir.y += 1.f;
        if (m_input.isKeyPressed(sf::Keyboard::Key::Up))    dir.y -= 1.f;

        m_hero->setPosition(m_hero->getPosition() + dir * 240.f * dt);
        m_entities.update(dt);
        m_box.setPosition(m_hero->getPosition());
    }

    void render(sf::RenderWindow& rw) override {
        rw.draw(m_box);
    }
};

int main() {
    win::RenderWindow window("WinEngine - Entity & Input",
                             sf::VideoMode({1280u, 720u}), sf::State::Windowed);
    EntityScene scene(window.getScene(), window.getInput(), window.getDebug(), window);
    window.getScene().registerScene("entity", scene);
    window.getScene().setScene("entity");
    window.engineRun();
    return 0;
}
```

---

## 3. Animation — `AnimationSystem` avec `delay`, fondu (`renderBlended`) et calques (`renderLayers`)

```cpp
// main_animation_exemple.cpp
#include "win/Core/Window.hpp"
#include "win/Core/Scene.hpp"
#include "win/Animation/AnimationSystem.hpp"
#include <SFML/Graphics.hpp>
#include <iostream>

int main() {
    win::AnimationSystem anim;

    // 1) Événement déclenché sur la frame 2 avec un délai de 0.35 seconde
    anim.addFrameEvent("attack", 2, []() {
        std::cout << "[Animation] Impact de l'epee (avec delay 0.35s) !\n";
    }, true, 0.35f);

    // 2) Événement son avec volume 0.8 et délai 0.1s
    anim.addSoundEvent("attack", 0, "sword_swing", 0.8f, 0.1f);

    // 3) Cinématique inverse 2D (IK) avec angles relatifs à l'os parent
    win::IKChain2D arm;
    arm.enableAngleConstraints = true;
    arm.relativeAngleConstraints = true; // min/maxAngle relatifs au parent

    // Dans votre boucle render() :
    //   anim.renderBlended(rw, sprite, "default"); // fondu fluide entre animations
    //   anim.renderLayers(rw, sprite);             // rendu multi-calques

    std::cout << "AnimationSystem configure avec delay + IK relatif + blended/layers.\n";
    return 0;
}
```

---

## 4. Gameplay — `RPGCore` + `InventorySystem` (Stats, Effets, Sorts, Équipement, Butin)

```cpp
// main_rpgcore_exemple.cpp
#include "win/Gameplay/RPGCore.hpp"
#include "win/Gameplay/InventorySystem.hpp"
#include <iostream>

using namespace win;
using namespace win::RPG;

int main() {
    // 1) Base de données d'objets reliée à Inventory via ItemFactory
    ItemDatabase items;

    ItemDef potion;
    potion.item.id = "potion";
    potion.item.name = "Potion de soin";
    potion.item.type = Inventory::ItemType::Consumable;
    potion.item.maxStack = 20;
    potion.item.usable = true;
    potion.item.value = 15;
    potion.useEffects = {{UseEffectType::RestoreResource, "health", 40.f}};
    items.add(potion);

    ItemDef sword;
    sword.item.id = "iron_sword";
    sword.item.name = "Epee en fer";
    sword.item.type = Inventory::ItemType::Equipment;
    sword.item.rarity = Inventory::ItemRarity::Rare;
    sword.item.equippable = true;
    sword.item.slot = Inventory::EquipmentSlot::Weapon;
    sword.item.maxStack = 1;
    sword.item.attributes = {{Stat::Damage, 15.f}, {Stat::CritChance, 0.1f}};
    items.add(sword);

    items.install(); // addItem("id", n) et craft() créent de vrais objets

    // 2) Effets de statut & sorts
    StatusEffectLibrary statuses;
    StatusEffectDef poison;
    poison.id = "poison";
    poison.name = "Poison";
    poison.duration = 5.f;
    poison.maxStacks = 3;
    poison.stackMode = StackMode::Stack;
    poison.tickInterval = 1.f;
    poison.tickAmount = -4.f;
    poison.tags = {"poison"};
    statuses.add(poison);

    AbilityLibrary abilities;
    AbilityDef fireball;
    fireball.id = "fireball";
    fireball.cost = 20.f;
    fireball.cooldown = 3.f;
    fireball.range = 300.f;
    AbilityEffect dmg;
    dmg.type = AbilityEffectType::Damage;
    dmg.amount = 25.f;
    dmg.scaleStat = "magic";
    dmg.scaleCoeff = 1.0f;
    AbilityEffect psn;
    psn.type = AbilityEffectType::ApplyStatus;
    psn.key = "poison";
    fireball.effects = {dmg, psn};
    abilities.add(fireball);

    // 3) Personnages
    StatSheet hero;
    hero.setBase(Stat::MaxHealth, 120.f);
    hero.setBase(Stat::MaxMana, 80.f);
    hero.setBase(Stat::Damage, 10.f);
    hero.setBase("magic", 12.f);
    hero.defineResource("health", Stat::MaxHealth, Stat::HealthRegen);
    hero.defineResource("mana", Stat::MaxMana, Stat::ManaRegen);
    StatusEffects heroFx(hero, statuses);
    AbilityUser heroAbilities(hero, &heroFx, abilities);
    heroAbilities.learn("fireball");

    StatSheet goblin;
    goblin.setBase(Stat::MaxHealth, 90.f);
    goblin.defineResource("health", Stat::MaxHealth);
    StatusEffects goblinFx(goblin, statuses);

    // 4) Inventaire + Équipement sans duplication ni perte
    Inventory::Inventory bag(20);
    Inventory::EquipmentSystem eq;
    bag.addItem("iron_sword", 1);
    eq.equipFromInventory(bag, 0);
    hero.applyEquipment(eq);
    std::cout << "Degats heros avec epee : " << hero.get(Stat::Damage) << "\n";

    // 5) Lancer un sort
    AbilityContext ctx;
    ctx.target.sheet = &goblin;
    ctx.target.effects = &goblinFx;
    ctx.target.position = {120.f, 0.f};
    if (heroAbilities.use("fireball", ctx) == UseResult::Ok) {
        std::cout << "Gobelin apres boule de feu : " << goblin.getResource("health") << " PV\n";
    }

    // 6) Simulation de 2 secondes (ticks de poison)
    for (int i = 0; i < 120; ++i) {
        hero.update(1.f / 60.f);
        goblin.update(1.f / 60.f);
        heroFx.update(1.f / 60.f);
        goblinFx.update(1.f / 60.f);
        heroAbilities.update(1.f / 60.f);
    }
    std::cout << "Gobelin apres 2s (poison) : " << goblin.getResource("health") << " PV\n";

    // 7) Butin
    LootRoller loot;
    LootTable table;
    table.id = "gobelin";
    table.entries = {{"potion", "", 1.f, 1, 2, 0, 9999, 0.f}};
    table.goldMin = 5;
    table.goldMax = 15;
    loot.add(table);
    loot.give(loot.roll("gobelin", 1, 0.5f), bag, &items);
    std::cout << "Potions : " << bag.getItemCount("potion") << " | Or : " << bag.getGold() << "\n";

    items.uninstall();
    return 0;
}
```

---

## 5. Gameplay — `Dungeon` (Donjon procédural + Grotte + Placements)

```cpp
// main_dungeon_exemple.cpp
#include "win/Gameplay/Dungeon.hpp"
#include <iostream>

int main() {
    win::Dungeon::Params params;
    params.seed = 42;
    params.width = 50;
    params.height = 35;
    params.minRooms = 6;
    params.maxRooms = 10;
    params.lockedExit = true;
    params.bossAtExit = true;
    params.shopRoom = true;
    params.treasureRooms = 1;

    win::Dungeon::Level level = win::Dungeon::Generator::generate(params);
    win::Dungeon::PopulateParams pp;
    pp.seed = params.seed;
    auto placements = win::Dungeon::Generator::populate(level, pp);

    std::cout << "Salles : " << level.rooms().size()
              << " | Porte verrouillee : " << (level.hasLock() ? "oui" : "non")
              << " | Placements : " << placements.size() << "\n";
    std::cout << level.toAscii() << "\n";

    // Déverrouiller après ramassage de la clé
    level.unlockAll();
    auto accessibles = level.reachable(level.startTile(), true);
    std::cout << "Cases accessibles apres deverrouillage : " << accessibles.size() << "\n";

    // Variante grotte (automate cellulaire)
    win::Dungeon::Level cave = win::Dungeon::Generator::generateCave(40, 28, 99);
    std::cout << "Cases sol dans la grotte : " << cave.countTiles(win::Dungeon::Tile::Floor) << "\n";
    return 0;
}
```

---

## 6. Gameplay — `GameFlow` (Boutique, CraftQueue, Vagues, Tours, Horloge, Triggers, Checkpoints)

```cpp
// main_gameflow_exemple.cpp
#include "win/Gameplay/GameFlow.hpp"
#include "win/Gameplay/RPGCore.hpp"
#include <iostream>

using namespace win;

int main() {
    // Base d'objets
    RPG::ItemDatabase items;
    RPG::ItemDef potion;
    potion.item.id = "potion";
    potion.item.name = "Potion";
    potion.item.maxStack = 20;
    potion.item.value = 12;
    items.add(potion);
    RPG::ItemDef wood;
    wood.item.id = "wood";
    wood.item.name = "Bois";
    wood.item.maxStack = 99;
    items.add(wood);
    items.install();

    Inventory::Inventory bag(20);
    bag.addGold(100);
    bag.addItem("wood", 4);

    // 1) Boutique
    Flow::Shop shop("Forgeron");
    shop.addEntry({"potion", 15, 3, 3, 5.f, 1, 0});
    if (shop.buy(bag, "potion", 1) == Flow::ShopResult::Ok) {
        std::cout << "Achete 1 potion, or restant : " << bag.getGold() << "\n";
    }

    // 2) File de craft chronométrée
    Inventory::CraftSystem craft;
    Inventory::Recipe rec;
    rec.id = "r_potion";
    rec.resultId = "potion";
    rec.resultCount = 1;
    rec.requirements = {{"wood", 2}};
    rec.craftTime = 2.0f;
    craft.addRecipe(rec);

    Flow::CraftQueue queue(craft, bag);
    queue.setOnFinished([](const Flow::CraftQueue::Job& j) {
        std::cout << "Craft termine : " << j.recipeId << "\n";
    });
    queue.enqueue("r_potion");
    queue.update(2.1f);

    // 3) Vagues d'ennemis
    Flow::WaveSpawner spawner;
    spawner.addSpawnPoint({100.f, 100.f});
    spawner.setSpawnFunction([](const std::string& id, sf::Vector2f, int wave) {
        std::cout << "Spawn " << id << " (vague " << wave + 1 << ")\n";
    });
    Flow::WaveDef w;
    w.name = "Vague 1";
    w.delayBefore = 0.f;
    w.groups = {{"gobelin", 2, 0.2f, 0.f}};
    spawner.addWave(w);
    spawner.start();
    for (int i = 0; i < 10; ++i) spawner.update(0.1f);
    spawner.notifyEnemyDied(2);

    // 4) Combat au tour par tour
    Flow::TurnManager tm;
    tm.addActor({"Hero", 0, 20.f, true, 2});
    tm.addActor({"Gobelin", 1, 10.f, true, 2});
    tm.setOnCombatEnd([](int team) { std::cout << "Victoire equipe " << team << " !\n"; });
    tm.start();
    tm.spendAP(1);
    tm.endTurn();
    tm.setAlive("Gobelin", false);

    // 5) Horloge jour/nuit
    Flow::GameClock clock;
    clock.setTime(8.5f, 1);
    clock.setTimeScale(1800.f);
    clock.addDailyEvent(9.f, []() { std::cout << "Ouverture du marche !\n"; });
    clock.update(1.5f);
    std::cout << "Heure : " << clock.timeString() << " (lumiere: " << clock.daylight() << ")\n";

    // 6) Zone Trigger & Checkpoint
    Flow::TriggerSystem triggers;
    triggers.setOnEnter([](const Flow::TriggerZone& z, const std::string& who) {
        std::cout << who << " entre dans " << z.id << "\n";
    });
    Flow::TriggerZone tz;
    tz.id = "sortie";
    tz.center = {200.f, 200.f};
    tz.radius = 40.f;
    triggers.addZone(tz);
    triggers.update(0.1f, {{"player", {205.f, 200.f}}});

    Flow::CheckpointManager cp;
    cp.add({"cp_depart", {10.f, 20.f}, "lvl1"});
    cp.activate("cp_depart");
    auto resp = cp.respawnPosition({0.f, 0.f});
    std::cout << "Respawn : " << resp.x << ", " << resp.y << "\n";

    items.uninstall();
    return 0;
}
```

---

## 7. Gameplay — `GameExtras` (`SettingsManager`, `DevConsole`, `BulletSpawner`, `HitFeedback`, `FogOfWar`)

```cpp
// main_gameextras_exemple.cpp
#include "win/Gameplay/GameExtras.hpp"
#include <iostream>

using namespace win::Extras;

int main() {
    // 1) Options typées + JSON
    SettingsManager settings;
    settings.defineInt("volume", 70, 0, 100);
    settings.defineFloat("sens", 1.2f, 0.2f, 4.0f);
    settings.defineBool("fullscreen", false);
    settings.setInt("volume", 150); // borné automatiquement à 100
    std::cout << "Volume borne : " << settings.getInt("volume") << "\n";

    // 2) Console de debug branchée sur les options
    DevConsole console;
    console.bindSettings(&settings);
    console.registerCommand("ping", "Test simple", [](const std::vector<std::string>&) {
        return "pong!";
    });
    std::cout << console.execute("ping") << "\n";
    console.execute("set volume 45");
    std::cout << "Volume apres console : " << settings.getInt("volume") << "\n";

    // 3) BulletSpawner + collisions
    BulletSpawner spawner;
    BulletPattern pattern;
    pattern.count = 8;
    pattern.spreadDeg = 360.f;
    pattern.speed = 100.f;
    pattern.radius = 5.f;
    pattern.team = 0;
    spawner.fire({0.f, 0.f}, 0.f, pattern);
    spawner.update(0.5f, {-200.f, -200.f}, {200.f, 200.f});
    int hits = spawner.collide({50.f, 0.f}, 12.f, 1);
    std::cout << "Balles ayant touche : " << hits << "\n";

    // 4) HitFeedback (hitstop / shake / slowmo) & Knockback
    HitFeedback fx;
    fx.hit(0.08f, 8.f, 0.2f, 0.1f);
    std::cout << "Gele (hitstop) : " << (fx.isFrozen() ? "oui" : "non") << "\n";
    Knockback kb;
    kb.apply({1.f, 0.f}, 80.f, 0.2f, 0.f);
    auto delta = kb.update(0.05f);
    std::cout << "Recul frame : (" << delta.x << ", " << delta.y << ")\n";

    // 5) FogOfWar + génération d'image de minimap
    FogOfWar fog(20, 20);
    fog.setOpaqueFunction([](int x, int y) { return x == 10 && y >= 5 && y <= 15; });
    fog.beginFrame();
    fog.reveal(5, 10, 7);
    sf::Image minimap = fog.renderMinimap([](int, int) { return sf::Color(110, 120, 140); }, 2);
    std::cout << "Minimap generee : " << minimap.getSize().x << "x" << minimap.getSize().y << "\n";
    return 0;
}
```

---

## 8. Scripting — `LuaManager` avec bac à sable sécurisé (`enableSandbox = true`)

```cpp
// main_lua_exemple.cpp
#include "win/Scripting/LuaManager.hpp"
#include <iostream>

int main() {
    win::LuaConfig cfg;
    cfg.enableSandbox = true; // bloque io, require, load, package, debug, readFile, writeFile

    win::LuaManager lua;
    if (!lua.init(cfg)) return 1;

    auto ok = lua.executeCode("calcul", "return 21 + 21");
    std::cout << "Calcul Lua OK : " << (ok.success ? "oui" : "non") << "\n";

    auto blocked = lua.executeCode("test_io", "return require('io')");
    std::cout << "require('io') bloque : " << (!blocked.success ? "oui" : "non") << "\n";
    return 0;
}
```

---

## 9. Network — `PeerToPeerLocal` sécurisé (`setSessionSecret`, `setMaxQueueSize`, `setMaxPeers`)

```cpp
// main_network_exemple.cpp
#include "win/Network/PeerToPeerLocal.hpp"
#include <chrono>
#include <iostream>
#include <thread>

int main() {
    win::Network::PeerToPeerLocal host;
    host.setSessionSecret("MON_CODE_LAN");
    host.setMaxQueueSize(512);
    host.setMaxPeers(4);
    host.onPeerConnected([](int id) { std::cout << "[Host] Pair connecte : " << id << "\n"; });
    host.onReceive([](int id, const std::vector<uint8_t>& data) {
        std::string msg(data.begin(), data.end());
        std::cout << "[Host] Recu de " << id << " : " << msg << "\n";
    });
    host.host(54321);

    win::Network::PeerToPeerLocal client;
    client.setSessionSecret("MON_CODE_LAN");
    client.join("127.0.0.1", 54321);

    for (int i = 0; i < 10; ++i) {
        host.update();
        client.update();
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }

    client.sendChat("Salut depuis le client !");
    for (int i = 0; i < 10; ++i) {
        host.update();
        client.update();
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }

    client.stop();
    host.stop();
    return 0;
}
```

---

## 10. Utils — `SaveManager` protégé (AES + HMAC) & `ObjectPool` stable (`std::deque`)

```cpp
// main_utils_exemple.cpp
#include "win/Utils/SaveManager.hpp"
#include "win/Utils/ObjectPool.hpp"
#include <iostream>
#include <vector>

struct Balle {
    int id = 0;
    float x = 0.f, y = 0.f;
};

int main() {
    // 1) Sauvegarde protégée avec clés explicites
    win::SaveManager save;
    save.enableProtection(true);
    save.setProtectionKeys("MaCleAES_32_Caracteres_Secret!!", "MaCleHMAC_Secrete!");
    save.setInt("score", 9500);
    save.setString("pseudo", "WinHero");
    save.saveSlot(0, "Partie 1");

    win::SaveManager load;
    load.enableProtection(true);
    load.setProtectionKeys("MaCleAES_32_Caracteres_Secret!!", "MaCleHMAC_Secrete!");
    if (load.loadSlot(0)) {
        std::cout << "Charge : " << load.getString("pseudo") << " (" << load.getInt("score") << " pts)\n";
    }
    save.deleteSlot(0);

    // 2) ObjectPool : pointeurs stables même après agrandissement
    win::ObjectPool<Balle> pool(4);
    std::vector<Balle*> balles;
    for (int i = 0; i < 4; ++i) {
        Balle* b = pool.acquire();
        b->id = 100 + i;
        balles.push_back(b);
    }
    for (int i = 0; i < 40; ++i) (void)pool.acquire(); // force plusieurs grow()
    std::cout << "Premier pointeur intact : id=" << balles[0]->id
              << " | capacite=" << pool.getCapacity() << "\n";
    return 0;
}
```


---

## 11. Audio & Resources — `AudioManager` & `RessourceManager`

```cpp
// main_audio_resources_exemple.cpp
#include "win/Resources/RessourceManager.hpp"
#include "win/Audio/AudioManager.hpp"
#include <iostream>

int main() {
    win::RessourceManager resources;
    win::AudioManager audio;

    // 1) Chargement des ressources (remplacer les chemins par vos vrais fichiers)
    bool hasTex = resources.loadTexture("hero", "assets/hero.png");
    bool hasFont = resources.loadFont("main", "assets/font.ttf");
    std::cout << "Texture chargee : " << (hasTex ? "oui" : "non")
              << " | Police chargee : " << (hasFont ? "oui" : "non") << "\n";

    // 2) Audio : sons courts & musique de fond
    // audio.loadSound("hit", "assets/hit.wav");
    // audio.playSound("hit");
    // audio.playMusic("assets/theme.ogg", true); // true = boucle
    audio.setMasterVolume(0.8f);
    std::cout << "AudioManager pret (volume master = 0.8).\n";
    return 0;
}
```

---

## 12. Graphics — `Camera2D`, `MapLoader`, `SpriteBatch` & `FrustumCulling`

```cpp
// main_graphics_exemple.cpp
#include "win/Core/Window.hpp"
#include "win/Core/Scene.hpp"
#include "win/Graphics/Camera2D.hpp"
#include "win/Graphics/SpriteBatch.hpp"
#include "win/Graphics/FrustumCulling.hpp"
#include <SFML/Graphics.hpp>

class GraphicsScene : public win::Scene {
private:
    win::Camera2D m_camera;
    sf::RectangleShape m_tile{{64.f, 64.f}};
    sf::Vector2f m_target{640.f, 360.f};

public:
    GraphicsScene(win::SceneManager& sm, win::InputManager& input,
                  win::DebugOverlay& debug, win::RenderWindow& window)
        : win::Scene(sm, input, debug, window) {}

    void onEnter() override {
        m_window.setClearColor(sf::Color(16, 20, 28));
        m_tile.setOrigin({32.f, 32.f});
        m_tile.setFillColor(sf::Color(70, 130, 200));
        m_camera.setCenter(m_target);
        m_camera.setSize({1280.f, 720.f});
    }

    void onExit() override {}
    void handleEvents(const sf::Event&) override {}

    void update(float& dt) override {
        const float speed = 260.f;
        if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::D)) m_target.x += speed * dt;
        if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::A)) m_target.x -= speed * dt;
        if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::W)) m_target.y -= speed * dt;
        if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::S)) m_target.y += speed * dt;

        m_camera.setCenter(m_target);
        m_camera.update(dt);
        m_tile.setPosition(m_target);
    }

    void render(sf::RenderWindow& rw) override {
        rw.setView(m_camera.getView());
        // Grille de référence + cible
        for (int gx = 0; gx < 12; ++gx) {
            for (int gy = 0; gy < 8; ++gy) {
                sf::RectangleShape cell{{56.f, 56.f}};
                cell.setPosition({gx * 120.f, gy * 120.f});
                cell.setFillColor(sf::Color(35, 42, 58));
                rw.draw(cell);
            }
        }
        rw.draw(m_tile);
        rw.setView(rw.getDefaultView());
    }
};

int main() {
    win::RenderWindow window("WinEngine - Graphics (Camera2D)",
                             sf::VideoMode({1280u, 720u}), sf::State::Windowed);
    GraphicsScene scene(window.getScene(), window.getInput(), window.getDebug(), window);
    window.getScene().registerScene("gfx", scene);
    window.getScene().setScene("gfx");
    window.engineRun();
    return 0;
}
```

---

## 13. Physic — `CollisionSystem` & `WorldPhysics` (Box2D v3)

```cpp
// main_physic_exemple.cpp
#include "win/Physic/CollisionSystem.hpp"
#include "win/Physic/WorldPhysics.hpp"
#include <iostream>

int main() {
    // 1) Collisions 2D rapides (AABB / cercles)
    sf::FloatRect a{{10.f, 10.f}, {50.f, 50.f}};
    sf::FloatRect b{{40.f, 40.f}, {50.f, 50.f}};
    bool overlap = a.findIntersection(b).has_value();
    std::cout << "Collision AABB detectee : " << (overlap ? "oui" : "non") << "\n";

    // 2) Monde physique Box2D v3 (gravité terrestre)
    win::WorldPhysics world;
    // Dans votre boucle update(float dt) :
    //   world.step(dt);
    // Reportez-vous au Tome I (section Physic) pour creer des corps dynamiques/statiques
    // et des joints selon vos besoins exacts.
    std::cout << "WorldPhysics pret.\n";
    return 0;
}
```

---

## 14. Effects — `ParticleSystem`, `LightSystem`, `Weather` & `Transition`

```cpp
// main_effects_exemple.cpp
#include "win/Core/Window.hpp"
#include "win/Core/Scene.hpp"
#include "win/Effects/ParticleSystem.hpp"
#include "win/Effects/LightSystem.hpp"
#include "win/Effects/Weather.hpp"
#include "win/Effects/Transition.hpp"

class EffectsScene : public win::Scene {
private:
    win::Effects::ParticleSystem m_particles;
    win::Effects::LightSystem m_lights;
    win::Effects::Transition m_transition;

public:
    EffectsScene(win::SceneManager& sm, win::InputManager& input,
                 win::DebugOverlay& debug, win::RenderWindow& window)
        : win::Scene(sm, input, debug, window) {}

    void onEnter() override {
        m_window.setClearColor(sf::Color(14, 16, 24));
        m_transition.init(1280, 720);
        // Reliez facilement GameClock::normalizedTime() à m_lights.setDayNightTime(...)
        m_lights.setDayNightTime(0.85f); // ambiance nocturne
    }

    void onExit() override {}
    void handleEvents(const sf::Event&) override {}

    void update(float& dt) override {
        m_particles.update(dt);
        m_transition.update(dt);
    }

    void render(sf::RenderWindow& rw) override {
        m_particles.render(rw);
        m_transition.render(rw);
    }
};

int main() {
    win::RenderWindow window("WinEngine - Effects",
                             sf::VideoMode({1280u, 720u}), sf::State::Windowed);
    EffectsScene scene(window.getScene(), window.getInput(), window.getDebug(), window);
    window.getScene().registerScene("fx", scene);
    window.getScene().setScene("fx");
    window.engineRun();
    return 0;
}
```

---

## 15. AI — `AIManager`, `Pathfinder`, `FSM`, `BehaviorTree`, `FormationSystem`, `SensorySystem`

```cpp
// main_ai_exemple.cpp
#include "win/AI/AIManager.hpp"
#include "win/AI/Pathfinder.hpp"
#include "win/AI/FSM.hpp"
#include "win/AI/BehaviorTree.hpp"
#include "win/AI/FormationSystem.hpp"
#include "win/AI/SensorySystem.hpp"
#include <iostream>

int main() {
    // 1) Gestionnaire global d'IA
    win::AI::AIManager ai;
    std::cout << "AIManager pret.\n";

    // 2) Machine à états finis (FSM) pour un garde
    win::AI::FSM<std::string> fsm;
    fsm.addState("Patrol",
        []() { std::cout << "[FSM] Debut patrouille\n"; },
        [](float) {},
        []() { std::cout << "[FSM] Fin patrouille\n"; });
    fsm.addState("Chase",
        []() { std::cout << "[FSM] Poursuite du joueur !\n"; },
        [](float) {},
        []() {});
    fsm.setState("Patrol");
    fsm.setState("Chase");

    // 3) Mise à jour chaque frame dans un jeu :
    //    ai.update(dt);
    //    fsm.update(dt);
    // Combinez avec win::Dungeon::Level pour fournir la grille de marche au Pathfinder !
    return 0;
}
```

---

## 16. Gameplay — `QuestSystem`, `AchievementSystem` & `SkillTree`

```cpp
// main_quests_achievements_skills_exemple.cpp
#include "win/Gameplay/QuestSystem.hpp"
#include "win/Gameplay/AchievementSystem.hpp"
#include "win/Gameplay/SkillTree.hpp"
#include <iostream>

int main() {
    // 1) Quêtes
    win::Quest::QuestManager quests;
    win::Quest::Quest q("q_gobelins", "Chasse aux gobelins");
    q.setDescription("Eliminer 3 gobelins pres du village.");
    quests.addQuest(q);
    quests.startQuest("q_gobelins");
    std::cout << "Quetes actives : " << quests.getActiveQuests().size() << "\n";

    // 2) Succès
    win::Achievement::AchievementManager achievements;
    win::Achievement::Achievement ach("first_blood", "Premier sang");
    ach.setDescription("Vaincre votre premier ennemi.");
    achievements.addAchievement(ach);
    achievements.unlock("first_blood");
    std::cout << "Succes 'first_blood' debloque : "
              << (achievements.isUnlocked("first_blood") ? "oui" : "non") << "\n";

    // 3) Arbre de compétences (branchable sur RPG::AbilityUser::setSkillCheck !)
    win::SkillTree tree;
    // Ajoutez vos nœuds avec tree.addSkill(...), débloquez avec tree.unlockSkill(id)
    // Puis dans AbilityUser :
    //   heroAbilities.setSkillCheck([&](const std::string& id) {
    //       auto* s = tree.getSkill(id);
    //       return s && s->isUnlocked();
    //   });
    std::cout << "QuestManager, AchievementManager et SkillTree prets.\n";
    return 0;
}
```

---

## 17. Gameplay — `DialogueSystem` & `FightingSystem`

```cpp
// main_dialogue_fighting_exemple.cpp
#include "win/Gameplay/DialogueSystem.hpp"
#include "win/Gameplay/FightingSystem.hpp"
#include <iostream>

int main() {
    // 1) Dialogue à embranchements (variables + builder)
    win::Dialogue::DialogueVariables vars;
    vars.setBool("a_cle", true);
    win::Dialogue::DialogueManager dialogue;
    std::cout << "DialogueManager pret (variable a_cle = "
              << (vars.getBool("a_cle") ? "true" : "false") << ").\n";

    // 2) Combat / détection de quarts de cercle (FightingSystem)
    win::Fighting::FightingGameManager fight;
    win::Fighting::InputMotionDetector motion;
    std::cout << "FightingGameManager & InputMotionDetector prets.\n";
    return 0;
}
```

---

## 18. UI, Editor & Utils — `HUD`, `DebugOverlay`, `LevelEditor`, `EventBus`, `Logger`

```cpp
// main_ui_eventbus_exemple.cpp
#include "win/Core/Window.hpp"
#include "win/Core/Scene.hpp"
#include "win/Utils/EventBus.hpp"
#include "win/Utils/Logger.hpp"
#include <iostream>

struct EnemyKilledEvent {
    std::string enemyName;
    int xpGain = 0;
};

class UiBusScene : public win::Scene {
private:
    win::EventBus m_bus;
    int m_kills = 0;
    int m_xp = 0;
    bool m_styleInit = false;

public:
    UiBusScene(win::SceneManager& sm, win::InputManager& input,
               win::DebugOverlay& debug, win::RenderWindow& window)
        : win::Scene(sm, input, debug, window) {}

    void onEnter() override {
        m_window.setClearColor(sf::Color(18, 21, 30));

        // Abonnement typé via EventBus
        m_bus.subscribe<EnemyKilledEvent>([this](const EnemyKilledEvent& ev) {
            ++m_kills;
            m_xp += ev.xpGain;
            WIN_LOG_INFO("Ennemi vaincu : " + ev.enemyName + " (+" + std::to_string(ev.xpGain) + " XP)");
        });
    }

    void onExit() override {}
    void handleEvents(const sf::Event&) override {}
    void update(float&) override {}

    void render(sf::RenderWindow&) override {
        if (!m_styleInit) {
            ImGui::StyleColorsDark();
            m_styleInit = true;
        }
        ImGui::SetNextWindowPos(ImVec2(24, 24), ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowSize(ImVec2(380, 160), ImGuiCond_FirstUseEver);
        ImGui::Begin("EventBus & Logger en direct");
        ImGui::Text("Ennemis vaincus : %d  |  XP : %d", m_kills, m_xp);
        if (ImGui::Button("Simuler mort d'un Gobelin (+25 XP)")) {
            m_bus.publish(EnemyKilledEvent{"Gobelin", 25});
        }
        ImGui::End();
    }
};

int main() {
    win::RenderWindow window("WinEngine - UI & EventBus",
                             sf::VideoMode({1024u, 600u}), sf::State::Windowed);
    UiBusScene scene(window.getScene(), window.getInput(), window.getDebug(), window);
    window.getScene().registerScene("uibus", scene);
    window.getScene().setScene("uibus");
    window.engineRun();
    return 0;
}
```


---

## 17. Journal des correctifs et APIs ajoutees (25 decembre 2026)

Cette section recapitule les correctifs appliques aux modules `Gameplay` et `Audio`, ainsi que l'etat des tests et les points restant a regler.

### 17.1 `LightNovelSystem` (`include/win/Gameplay/LightNovelSystem.hpp`, `src/win/Gameplay/LightNovelSystem.cpp`)
- **Validation suite de tests** : `test_dialogue_ln_quest.cpp` -> **33 OK, 0 FAIL** (`QuestSystem`, `DialogueSystem`, `LightNovelSystem`).
- **Garde de duree de vie (`m_alive`)** : `std::shared_ptr<bool> m_alive` passe a `false` dans `~LightNovelSystem()` et verifie dans les lambdas de timer pour eviter tout use-after-free.
- **Changement d'expression sans clignement** : `setCharacterExpression()` ne reinitialise pas l'affichage si le personnage est deja visible.
- **Sauvegarde du backlog** : `backlogSize` serialise et restaure dans `saveState()` / `loadState()`.

### 17.2 `AchievementSystem` (`include/win/Gameplay/AchievementSystem.hpp`, `src/win/Gameplay/Achievementsystem.cpp`)
- **Attention a la casse** : le fichier source s'appelle `Achievementsystem.cpp` (`s` minuscule).
- **Sections appliquees** : **3a-3f** dans le header et **4A-4G** dans le `.cpp` (`#include <algorithm>` ajoute, fins de ligne d'origine preservees).
- **Verification** : equilibre lexical `{}` / `()` / `[]` OK.

### 17.3 `SkillTree` (`include/win/Gameplay/SkillTree.hpp`, `src/win/Gameplay/SkillTree.cpp`)
- **Sections appliquees** : **1a-1h** dans le header et **2A-2H** dans le `.cpp`.
- **Nouvelles APIs publiques sur `SkillTree`** :
  - `setInventory(win::Inventory::Inventory& inv)` : verification et consommation des couts en objets.
  - `setConditionHandler(std::function<bool(const SkillCondition&)> h)` : evaluation des types de conditions custom/inconnus (reputation, flags...).
  - `checkCondition(const SkillCondition& cond) const` : support complet de `level`, `points`, `gold`, `skill`, `skillLevel`, `quest`, `kill`, `time`, `class`, `race`, `faction`, `stat`, `custom`.
  - `computeStat(const std::string& target, float base) const` : `(base + FlatBonus) * (1 + PercentBonus / 100) * Multiplier`.
  - `saveProgress()` / `loadProgress(const nlohmann::json& j)` : sauvegarde/restauration des niveaux et stats sans ecraser les definitions et callbacks definis en code.
- **Autres correctifs** :
  - `Skill::Type` passe en `public`.
  - `SkillEffect::getEffectiveValue()` et `SkillCondition::checkCustom()` ajoutes.
  - `Skill::setLevelUnchecked(int level, bool active)` ajoute.
  - `Skill::learn()` refuse un niveau > 0 (evite la remise a niveau 1) et ne double-appelle plus `effect.apply()`.
  - `Skill::activate()` teste `Type::Toggle` avant le cooldown.
  - `PlayerSkillStats::fromJson()` vide les maps avant rechargement.
  - `SkillTree::loadFromJson()` protege par `try/catch` et borne `currentLevel` a `maxLevel`.
  - `SkillTree::getEffectValue()` multiplie les `Multiplier` avec `std::pow(v, lvl)` au lieu de les additionner.
  - `SkillTreeView::learnOrUpgradeSelected()` ajoute et branche sur le clic du bouton dans `handleEvent()`.
- **Verification** : equilibre lexical `{}` / `()` / `[]` OK.

### 17.4 `VoiceSystem` (`include/win/Audio/VoiceSystem.hpp`, `src/win/Audio/VoiceSystem.cpp`, `test_voicesystem_gui.cpp`)
- **eSpeak NG** : initialise une seule fois par processus (`espeak_Terminate()` retire de `shutdown()` pour eviter le crash au changement de modele/langue).
- **Chant / cri expressif** : ajout de `SustainNote` et `synthesizeMelody()` (portamento/glissando, vibrato, ADSR).
- **Kokoro (`kokoro-int8-multi-lang-v1_0`)** :
  - Verification d'existence des fichiers (`model`, `tokens`, `voices.bin`, `dataDir`) avant `SherpaOnnxCreateOfflineTts()`.
  - Auto-detection `lexicon*.txt` restreinte lorsque `lang` est defini a une autre langue que `en`/`en-us`/`en-gb`/`zh`.
  - **Limitation constatee dans `sherpa-onnx`** : `kokoro-multi-lang-v1_0` est classe **Chinois + Anglais** dans le catalogue officiel `sherpa-onnx`. Avec `lang = "ja"`, eSpeak NG emet les diacritiques `\U+031e` et `\U+0308` ignores par `piper-phonemize-lexicon.cc:234` (`Skip unknown phonemes`).
- **Logs de diagnostic ajoutes** : affichage de `lang`, `lexicon`, `dataDir`, nombre de locuteurs, frequence et resultat de synthese (`Synthese OK` / `Synthese VIDE`).
- **Integration Supertonic 3 (`sherpa-onnx v1.13.8`)** :
  - Ne **pas** passer a `sherpa-onnx v2.0.x` car `espeak-ng` y a ete retire (casserait Piper FR `siwis` et EN `lessac`). La version **`v1.13.8`** conserve Piper/eSpeak NG **et** ajoute Supertonic 3.
  - `PiperConfig` : ajout de `supertonicDir` et `supertonicNumSteps = 8`.
  - `VoiceSystem` : ajout de `m_isSupertonic`, `m_supertonicLang`, `m_supertonicNumSteps`, chargement verifie des 7 fichiers (`duration_predictor.int8.onnx`, `text_encoder.int8.onnx`, `vector_estimator.int8.onnx`, `vocoder.int8.onnx`, `tts.json`, `unicode_indexer.bin`, `voice.bin`).
  - Synthese via `SherpaOnnxOfflineTtsGenerateWithConfig()` avec `SherpaOnnxGenerationConfig` (`silence_scale`, `speed`, `sid`, `num_steps`, `extra = "{\"lang\":\"ja\"}"`).
  - `test_voicesystem_gui.cpp` : branche `JP` configuree sur `assets/voices/sherpa-onnx-supertonic-3-tts-int8-2026-05-11` (`lang = "ja"`, `supertonicNumSteps = 8`).
- **Point ouvert (en pause)** :
  - Au lancement apres passage a `sherpa-onnx v1.13.8`, le binaire de test retourne **`-1073741511` (`0xC0000139`, `STATUS_ENTRYPOINT_NOT_FOUND`)**, ce qui indique typiquement une DLL runtime (`sherpa-onnx-c-api.dll` ou `onnxruntime.dll`) non alignee avec la version linkee (`v1.13.8`). A verifier et resoudre plus tard.

### 17.5 `FightingSystem` (`include/win/Gameplay/FightingSystem.hpp`, `src/win/Gameplay/FightingSystem.cpp`) — 26 decembre 2026

Refonte complete et verification ASan/UBSan (**53/53** combat & manager, **10/10** logique des motions).

#### Resume des correctifs majeurs
- **Propriete des fighters** : `FightingGameManager::createFighter()` stocke desormais les instances dans `m_owned` (`std::vector<std::unique_ptr<FighterComponent>>`) au lieu de retourner un pointeur pendouillant.
- **Resolution des coups** : `checkHit()` detecte sans modifier l'etat (une hitbox ne touche qu'une fois par coup) ; `applyHit()` applique degats, stun, recul, jauges, combo et callbacks ; `attack()` enchaine les deux.
- **Horloge interne 60 Hz** : accumulateur `kFrameTime = 1/60s` dans `FighterComponent::update(dt, paused)` pour que frames, stuns et combos tournent a vitesse constante quel que soit le framerate.
- **Unites et orientation** : stats en `px/frame` converties en `px/s` via `m_unitScale = 60.f` ; `m_integratePosition = false` par defaut (laisse `Entity` integrer la vitesse) ; `m_facingLocked = true` quand le fighter est gere par `FightingGameManager`.
- **Rounds et fins de match** : comptage des manches, detection du K.O. et du double K.O., gestion de l'egalite au temps ecoule (`endRoundDraw()`), delai d'intermission avant le round suivant ou `onGameEnd`.
- **InputMotionDetector** : support reel du neutre (`5`), des boutons, des charges (`chargeTime` conserve au relachement), des holds, des doubles-taps (`6-5-6`), fenetre de purge dynamique `m_window`, et retournement automatique selon `setFacingRight()`.
- **FightingHUD** : `setPosition()` repositionne reellement tous les elements ; `updateHealth()` / `updateMeter()` calculent la taille depuis `m_barWidth` (plus de retrecissement cumulatif).
- **JSON** : ajout de `meterLossOnHit`, `damageMultiplier`, `defenseMultiplier`, `stunResistance` (`FighterStats`) et `canSuperCancel`, `healthCost`, `nextMoveId`, `cancelMoveId`, `superCancelMoveId` (`MoveData`).

---

#### Reference complete des fonctions & emplois minimaux (`namespace win::Fighting`)

##### A. Operateurs de flags (`MoveProperty`)
| Fonction | Role | Emploi minimal |
|---|---|---|
| `operator|(MoveProperty a, MoveProperty b)` | Combine deux proprietes de coup (bitmask). | `auto p = MoveProperty::Low \| MoveProperty::Cancelable;` |
| `operator&(MoveProperty a, MoveProperty b)` | Teste si une propriete est presente dans le masque. | `if (p & MoveProperty::Low) { /* coup bas */ }` |

##### B. Serialisation des structures (`FighterCollider`, `MoveData`, `FighterStats`, `MotionInput`, `CharacterData`)
| Fonction | Role | Emploi minimal |
|---|---|---|
| `FighterCollider::toJson()` / `fromJson(j)` | Serialise / deserialise une hitbox, hurtbox ou pushbox. | `auto j = box.toJson(); auto b2 = FighterCollider::fromJson(j);` |
| `MoveData::toJson()` / `fromJson(j)` | Serialise / deserialise un coup (inclut `canSuperCancel`, `healthCost`, `nextMoveId`, `cancelMoveId`, `superCancelMoveId`). | `auto j = move.toJson(); auto m2 = MoveData::fromJson(j);` |
| `MoveData::setOnStart(cb)` | Definit le callback appele au demarrage du coup (`void(Entity&)`). | `move.setOnStart([](win::Entity& self){});` |
| `MoveData::setOnHit(cb)` | Definit le callback appele quand le coup touche (`void(Entity&, Entity&, const HitResult&)`). | `move.setOnHit([](win::Entity&, win::Entity&, const HitResult& r){});` |
| `MoveData::setOnBlock(cb)` | Definit le callback appele quand le coup est pare (`void(Entity&, Entity&)`). | `move.setOnBlock([](win::Entity&, win::Entity&){});` |
| `MoveData::setOnWhiff(cb)` | Definit le callback appele en fin de coup si rien n'a touche (`void(Entity&)`). | `move.setOnWhiff([](win::Entity&){});` |
| `MoveData::setOnEnd(cb)` | Definit le callback appele a la fin du coup (`void(Entity&)`). | `move.setOnEnd([](win::Entity&){});` |
| `MoveData::setOnUpdate(cb)` | Definit le callback appele a chaque frame logique du coup (`progress` de 0 a 1). | `move.setOnUpdate([](win::Entity&, float p){});` |
| `FighterStats::toJson()` / `fromJson(j)` | Serialise / deserialise les stats (inclut `meterLossOnHit`, `damageMultiplier`, `defenseMultiplier`, `stunResistance`). | `auto j = stats.toJson(); auto s2 = FighterStats::fromJson(j);` |
| `MotionInput::toJson()` / `fromJson(j)` | Serialise / deserialise une commande de coup special. | `auto j = mi.toJson(); auto mi2 = MotionInput::fromJson(j);` |
| `CharacterData::toJson()` / `fromJson(j)` | Serialise / deserialise la fiche complete du personnage. | `auto j = data.toJson(); auto d2 = CharacterData::fromJson(j);` |
| `CharacterData::saveToFile(path)` | Sauvegarde la fiche personnage au format JSON sur disque. | `data.saveToFile("assets/fighters/ryu.json");` |
| `CharacterData::loadFromFile(path)` | Charge la fiche personnage depuis un fichier JSON. | `CharacterData data; data.loadFromFile("assets/fighters/ryu.json");` |

##### C. `FighterComponent` — Chargement & liaisons moteur
| Fonction | Role | Emploi minimal |
|---|---|---|
| `FighterComponent()` | Constructeur par defaut avec `FighterStats` initialises. | `FighterComponent f;` |
| `loadCharacter(filePath)` | Charge un fichier JSON de personnage et applique stats et coups. | `f.loadCharacter("assets/fighters/ryu.json");` |
| `loadCharacterFromData(data)` | Recharge stats et coups depuis `CharacterData` en reinitialisant proprement `m_currentMove`. | `f.loadCharacterFromData(data);` |
| `getCharacterData()` | Retourne la reference constante vers les donnees du personnage. | `std::string nom = f.getCharacterData().displayName;` |
| `setEntity(entity)` / `getEntity()` | Associe / recupere l'`Entity` portant le combattant. | `f.setEntity(ent); auto* e = f.getEntity();` |
| `setAnimationSystem(anim)` | Branche l'`AnimationSystem` pour jouer les animations des coups. | `f.setAnimationSystem(animSys);` |
| `setParticleSystem(ps)` | Branche le systeme de particules pour les sparks et effets. | `f.setParticleSystem(particles);` |
| `setAudioManager(audio)` | Branche l'`AudioManager` pour les sons de demarrage/impact/garde. | `f.setAudioManager(audio);` |
| `setTimerManager(timer)` | Branche le `TimerManager`. | `f.setTimerManager(timers);` |
| `setEventBus(bus)` | Branche l'`EventBus`. | `f.setEventBus(bus);` |

##### D. `FighterComponent` — Coups, combat & jauges
| Fonction | Role | Emploi minimal |
|---|---|---|
| `addMove(move)` | Ajoute ou remplace un coup dans la table des coups. | `f.addMove(jab);` |
| `hasMove(id)` | Indique si le coup `id` existe. | `if (f.hasMove("hadoken")) { /* OK */ }` |
| `getMove(id)` | Retourne un pointeur vers le `MoveData` ou `nullptr`. | `if (auto* m = f.getMove("jab")) m->damage = 60;` |
| `executeMove(moveId)` | Lance un coup si l'etat, l'air/sol, les jauges et les regles de cancel le permettent. | `f.executeMove("hadoken");` |
| `cancelMove(moveId)` | Annule le coup courant pour enchainer `moveId` si `canCancel` est vrai. | `f.cancelMove("shoryuken");` |
| `canCancelTo(moveId)` | Verifie si le coup en cours peut etre annule vers `moveId` (`cancelMoveId` ou `superCancelMoveId`). | `if (f.canCancelTo("super")) f.executeMove("super");` |
| `checkHit(target)` | Detecte une collision hitbox/hurtbox et consomme la hitbox (sans appliquer les degats). | `HitResult r = p1->checkHit(*p2);` |
| `applyHit(target, result)` | Applique degats, stun, garde, recul, jauges, combo et callbacks d'un `HitResult`. | `if (r.hit) p1->applyHit(*p2, r);` |
| `attack(target)` | Raccourci combinant `checkHit(target)` puis `applyHit(target, r)`. | `HitResult r = p1->attack(*p2);` |
| `applyPushback(pushback)` | Deplace l'entite du vecteur de recul donne. | `f.applyPushback({-12.f, 0.f});` |
| `takeDamage(dmg, stun, vel, props)` | Inflige des degats directs (gere defense, armure, lancement en l'air et mort). | `f.takeDamage(80, 15, {3.f, 0.f});` |
| `blockDamage(dmg, blockStun)` | Inflige des degats de grattage (chip damage) et place en `Blockstun`. | `f.blockDamage(10, 8);` |
| `addMeter(n)` / `spendMeter(n)` | Ajoute / depense de la jauge principale (bornee entre `0` et `maxMeter`). | `f.addMeter(25); f.spendMeter(100);` |
| `addSecondaryMeter(n)` / `spendSecondaryMeter(n)` | Ajoute / depense de la jauge secondaire. | `f.addSecondaryMeter(10);` |
| `resetCombo()` | Vide la liste de combo, remet `comboCount` et le timer a 0. | `f.resetCombo();` |
| `addComboHit(entry)` | Enregistre un coup dans le combo et recharge le timer de reset. | `f.addComboHit({50, "jab", 10, false});` |
| `getScaledDamage(base)` | Calcule les degats apres `damageMultiplier` et decay de combo (minimum 1 si `base > 0`). | `int d = f.getScaledDamage(100);` |

##### E. `FighterComponent` — Etats, deplacements & boites
| Fonction | Role | Emploi minimal |
|---|---|---|
| `setState(s)` / `getState()` | Change / lit l'etat courant (`Idle`, `Attacking`, `Hitstun`, etc.) avec callback `onStateChanged`. | `f.setState(FighterState::Idle);` |
| `setFacing(dir)` / `getFacing()` | Definit `"left"` ou `"right"` (applique aussi `flipX` sur l'entite). | `f.setFacing("left");` |
| `setGroundY(y)` / `getGroundY()` | Definit / lit l'altitude du sol pour les sauts et atterrissages. | `f.setGroundY(500.f);` |
| `setInvincible(frames)` | Rend invincible pendant `frames` frames logiques. | `f.setInvincible(12);` |
| `setArmor(frames)` | Donne de la super-armure (demi-degats, sans stun) pendant `frames` frames. | `f.setArmor(20);` |
| `setSuperFreeze(frames)` | Declenche un gel de super pendant `frames` frames. | `f.setSuperFreeze(30);` |
| `stopMoving()` | Stoppe la vitesse horizontale au sol et repasse en `Idle`. | `f.stopMoving();` |
| `moveLeft()` / `moveRight()` | Marche vers la gauche ou la droite (utilise `backWalkSpeed` si recul). | `f.moveRight();` |
| `dashForward()` / `dashBackward()` | Dash au sol ou air-dash (consomme `airDashesLeft` en l'air). | `f.dashForward();` |
| `jump()` / `superJump()` | Declenche un saut (ou double saut en l'air) / super saut depuis le sol. | `f.jump();` |
| `crouch()` / `stand()` | Accroupit / releve le combattant (reduit la hauteur de la hurtbox par defaut). | `f.crouch(); f.stand();` |
| `block(enable)` | Active ou desactive la posture de garde (effective si l'etat le permet). | `f.block(true);` |
| `getActiveHitboxes()` / `getActiveHurtboxes()` | Retourne les hitboxes / hurtboxes actives en coordonnees monde pour la frame courante. | `auto hb = f.getActiveHitboxes();` |
| `getPushbox()` | Retourne le rectangle de collision corps-a-corps en coordonnees monde. | `sf::FloatRect pb = f.getPushbox();` |

##### F. `FighterComponent` — Accesseurs, rounds, config & update
| Fonction | Role | Emploi minimal |
|---|---|---|
| `getHealth()` / `getMaxHealth()` / `getHealthPercent()` | Retourne vie courante, max et ratio `[0, 1]`. | `float pct = f.getHealthPercent();` |
| `getMeter()` / `getMeterPercent()` / `getSecondaryMeter()` | Retourne jauge principale, ratio et jauge secondaire. | `int m = f.getMeter();` |
| `getComboCount()` | Retourne le nombre de coups dans le combo en cours. | `hud.showCombo(f.getComboCount());` |
| `isInHitstun()` / `isInBlockstun()` / `isInvincible()` / `hasArmor()` | Verifie les statuts de combat temporaires. | `if (f.isInHitstun()) return;` |
| `isAttacking()` / `isInSuperFreeze()` / `isDead()` / `isAirborne()` | Verifie les etats d'action et de vie du combattant. | `if (!f.isDead() && !f.isAirborne()) f.jump();` |
| `getWins()` / `addWin()` / `resetWins()` | Lit, incremente ou remet a zero les manches gagnees. | `f.addWin(); int w = f.getWins();` |
| `resetForRound(spawn)` | Reinitialise vie, statuts, timers, combo, et teleporte au point `spawn` si fourni. | `sf::Vector2f s{400.f, 500.f}; f.resetForRound(&s);` |
| `setUnitScale(scale)` | Facteur de conversion `px/frame` -> `px/s` (defaut `60.f`). | `f.setUnitScale(60.f);` |
| `setIntegratePosition(enable)` | Si `true`, `FighterComponent` integre lui-meme la vitesse en l'air. | `f.setIntegratePosition(false);` |
| `setFacingLocked(locked)` / `isFacingLocked()` | Verrouille l'orientation (active automatiquement par `FightingGameManager`). | `f.setFacingLocked(true);` |
| `getCustomStat(k)` / `setCustomStat(k, v)` | Lit / ecrit une stat entiere personnalisee. | `f.setCustomStat("rage", 3);` |
| `getCustomFloat(k)` / `setCustomFloat(k, v)` | Lit / ecrit une stat flottante personnalisee. | `f.setCustomFloat("buff", 1.25f);` |
| `setOnHitDealt(cb)` / `setOnHitReceived(cb)` | Callbacks quand le fighter touche / recoit un coup. | `f.setOnHitDealt([](FighterComponent&, const HitResult&){});` |
| `setOnDeath(cb)` | Callback declenche une seule fois quand la vie tombe a 0. | `f.setOnDeath([](FighterComponent& dead){});` |
| `setOnMeterChanged(cb)` | Callback declenche quand la jauge principale change. | `f.setOnMeterChanged([](FighterComponent&, int val){});` |
| `setOnStateChanged(cb)` | Callback declenche a chaque changement d'etat. | `f.setOnStateChanged([](FighterComponent&, FighterState a, FighterState b){});` |
| `update(dt, paused)` | Avance les frames a 60 Hz, les timers et la physique ; gelee si `paused == true`. | `f.update(dt);` |

##### G. `FightingGameManager`
| Fonction | Role | Emploi minimal |
|---|---|---|
| `FightingGameManager()` | Initialise le gestionnaire de combat. | `FightingGameManager fm;` |
| `setEventBus(bus)` / `setAudioManager(audio)` | Branche les systemes transversaux (propagés aux fighters crees). | `fm.setAudioManager(audio);` |
| `setRoundEndDelay(s)` | Definit la pause apres un K.O. / temps ecoule avant le round suivant. | `fm.setRoundEndDelay(2.0f);` |
| `setStageBounds(left, right)` | Definit les murs gauche et droit de l'arene (clamp + pushback coin). | `fm.setStageBounds(0.f, 1280.f);` |
| `setSpawnPoints(p1, p2)` | Definit les positions de depart des joueurs 1 et 2. | `fm.setSpawnPoints({400.f, 500.f}, {880.f, 500.f});` |
| `getGameWinner()` | Retourne le vainqueur du match une fois termine (ou `nullptr`). | `if (auto* w = fm.getGameWinner()) {}` |
| `getFighters()` | Retourne la liste constante des combattants actifs. | `for (auto* f : fm.getFighters()) {}` |
| `registerCharacter(id, filePath)` / `registerCharacter(data)` | Enregistre un personnage depuis un fichier JSON ou en memoire. | `fm.registerCharacter(dataP1);` |
| `getCharacter(id)` | Recupere la fiche `CharacterData*` enregistree. | `auto* d = fm.getCharacter("ryu");` |
| `createFighter(characterId, entity)` | Cree un `FighterComponent` possede par le manager et l'ajoute au match. | `auto* p1 = fm.createFighter("ryu", entity1);` |
| `addFighter(fighter)` / `removeFighter(fighter)` | Ajoute un fighter externe / retire (et libere s'il est possede) un fighter. | `fm.addFighter(&customF);` |
| `startGame(maxRounds, roundTime)` | Demarre un match (`roundTime <= 0` = temps infini). | `fm.startGame(3, 99.f);` |
| `endGame()` | Arrete immediatement le match et le round. | `fm.endGame();` |
| `startRound()` / `resetRound()` | Demarre / reinitialise le round aux spawns avec orientation automatique. | `fm.startRound();` |
| `endRound(winner)` / `endRoundDraw()` | Termine manuellement le round avec un vainqueur ou une egalite. | `fm.endRound(*p1);` |
| `update(dt)` | Met a jour fighters, super freeze, orientation, hits, separation, chrono et fins de round. | `fm.update(dt);` |
| `getCurrentRound()` / `getRoundTime()` / `isGameActive()` / `isRoundActive()` | Accesseurs d'etat du match. | `if (fm.isRoundActive()) hud.updateTimer(fm.getRoundTime());` |
| `setOnRoundStart(cb)` / `setOnRoundEnd(cb)` / `setOnGameEnd(cb)` / `setOnTimerUpdate(cb)` | Callbacks d'evenements de match et de chrono. | `fm.setOnGameEnd([](FighterComponent& w){});` |

##### H. `InputMotionDetector`
| Fonction | Role | Emploi minimal |
|---|---|---|
| `InputMotionDetector()` | Initialise les tampons de directions et boutons. | `InputMotionDetector det;` |
| `setInputManager(input)` | Branche l'`InputManager` a interroger. | `det.setInputManager(input);` |
| `addMotion(motion)` | Ajoute une motion et trie par priorite decroissante. | `det.addMotion(hadoken);` |
| `removeMotion(moveId)` / `clearMotions()` | Supprime les motions associees a `moveId` / vide tout. | `det.removeMotion("hadoken");` |
| `setBufferTime(seconds)` | Definit la duree minimale de conservation des entrees. | `det.setBufferTime(0.35f);` |
| `setFacingRight(right)` | Indique l'orientation du joueur pour inverser 4/6 automatiquement. | `det.setFacingRight(p1->getFacing() == "right");` |
| `setDirectionActions(l, r, u, d)` | Associe les actions clavier/manette aux 4 directions. | `det.setDirectionActions("left", "right", "up", "down");` |
| `setButtonActions(actions)` | Associe les actions aux numeros de bouton (index 0 -> bouton 1). | `det.setButtonActions({"punch", "kick"});` |
| `detectMotion(dt)` | Met a jour les buffers et retourne l'`id` du coup detecte (ou `""`), en consommant le buffer. | `std::string mv = det.detectMotion(dt);` |
| `reset()` | Vide les buffers, charges et etats de maintien. | `det.reset();` |

##### I. `FightingHUD`
| Fonction | Role | Emploi minimal |
|---|---|---|
| `FightingHUD()` | Construit les barres et textes du HUD de combat. | `FightingHUD hud;` |
| `setFont(font)` | Definit la police SFML utilisee par tous les textes du HUD. | `hud.setFont(font);` |
| `setPosition(pos)` / `setSize(size)` | Place et dimensionne le HUD (recalcule aussitot la mise en page). | `hud.setPosition({0.f, 0.f}); hud.setSize({1280.f, 720.f});` |
| `updateHealth(p1, p2)` | Met a jour les barres de vie (P1 ancre a droite), noms et couleurs. | `hud.updateHealth(*p1, *p2);` |
| `updateMeter(p1, p2)` | Met a jour les barres de jauge speciale depuis `m_barWidth`. | `hud.updateMeter(*p1, *p2);` |
| `updateTimer(time)` | Met a jour l'affichage du chrono (secondes.dixiemes). | `hud.updateTimer(fm.getRoundTime());` |
| `updateRound(round, maxRounds)` | Met a jour l'indicateur de manche. | `hud.updateRound(fm.getCurrentRound(), 3);` |
| `showCombo(count)` | Affiche un compteur de combo temporaire. | `hud.showCombo(p1->getComboCount());` |
| `showHitEffect(effect, color)` | Affiche un texte d'impact temporaire (`COUNTER`, `GUARD CRUSH`, etc.). | `hud.showHitEffect("COUNTER!", sf::Color::Red);` |
| `update(dt)` / `render(window)` | Decremente les timers d'affichage / dessine le HUD sur la fenetre SFML. | `hud.update(dt); hud.render(window);` |

#### Exemple minimal complet (boucle de combat)
```cpp
using namespace win::Fighting;

FightingGameManager fm;
fm.registerCharacter(dataP1);
fm.registerCharacter(dataP2);

auto* p1 = fm.createFighter("ryu", entity1);
auto* p2 = fm.createFighter("ken", entity2);
fm.setStageBounds(0.f, 1280.f);
fm.setSpawnPoints({400.f, 500.f}, {880.f, 500.f});
fm.startGame(3, 99.f);

InputMotionDetector detector;
detector.setInputManager(input);
detector.setDirectionActions("left", "right", "up", "down");
detector.setButtonActions({"punch", "kick"});

MotionInput hadoken;
hadoken.type = InputMotionType::DirectionSequence;
hadoken.directions = {2, 3, 6};
hadoken.buttons = {1};
hadoken.maxTime = 0.35f;
hadoken.resultMoveId = "hadoken";
detector.addMotion(hadoken);

// Chaque frame :
fm.update(dt);
detector.setFacingRight(p1->getFacing() == "right");
if (std::string mv = detector.detectMotion(dt); !mv.empty()) {
    p1->executeMove(mv);
}
hud.updateHealth(*p1, *p2);
hud.updateMeter(*p1, *p2);
hud.updateTimer(fm.getRoundTime());
hud.update(dt);
hud.render(window);
```

### 17.6 Commande de recompilation WinEngine
```cmd
cmake --build build --target WinEngineFull -j && copy /Y build\lib\*.a dist\WinEngine\bin\ && xcopy /Y /I /E include\win dist\WinEngine\include\win\
```

### 17.7 Mise a jour complete depuis `WinEngine.zip` (28–29 decembre 2026)

- **Archive source** : nouveau `WinEngine.zip` (234 entrees, **81 headers dans `include/win/`**, **17 modules**).
- **Changements majeurs integres dans la doc** :
  - Renommage `Physic/` -> **`Physics/`** + ajout de `PhysicsBackend.hpp`.
  - Ajout du module **`Tools/WinToolsAssets.{hpp,cpp}`** et du format **`Animation/AnimFormat.{hpp,cpp}`**.
  - Eclatement de `FightingSystem` dans **`Gameplay/Fighting/`** (`FighterComponent.hpp`, `Fighting.hpp`, `FightingGameManager.hpp`, `FightingHUD.hpp`, `InputMotionDetector.hpp`, `Types.hpp` + facade `FightingSystem.hpp`).
  - Integration directe de **`Audio/VoiceSystem.hpp`** et de la documentation complete de **`WinTools/`** (6 ateliers, `GGPOHarness`, tests d'integration).
  - Nettoyage des noms confirme (`DebugOverlay.cpp`, `NavigationSystem.cpp`, `AchievementSystem.cpp`, `ResourceManager.hpp`, `Utilities.hpp`, `GameExtras.hpp`).
- **Mise a jour systemes generiques (29 decembre 2026)** :
  - `Utils/VariableStore.hpp` (header-only, variables partagees `bool`/`int`/`float`/`string`, `assign()` anti-callbacks redondants, `number()` cross-type, JSON/INI).
  - `DialogueSystem.{hpp,cpp}` : `DialogueVariables` s'appuie desormais sur `VariableStore`.
  - `RPGCore.{hpp,cpp}` : `StatSheet::ResourceRule` (`When { Always, Below, Above }`, `watched`, `ratio`, `condition` libre) pour la survie/ressources dynamiques.
  - `InventorySystem.{hpp,cpp}` : monnaies multiples (`m_currencies` en `long long`, `spendCurrency`, `getGold`/`addGold` conserves), transferts, categories/slots/proprietes custom.
  - `GameFlow.{hpp,cpp}` : ajout de `WorldState`, `RelationshipGraph`, `Schedule` (serialisable `toJson`/`fromJson`) et `EventDirector` (rythme par `GameClock`).
  - `Gameplay/QuestBoard.{hpp,cpp}` + `QuestSystem.{hpp,cpp}` : modeles de quetes (`{target}`, `{count}`, `{giver}`, `{recipient}`), `RewardTemplate::perUnit`, `TurnIn`, `offerHours`, `deadlineHours`, renouvellement automatique selon l'heure du jeu.
- **Reste a faire verifie (backlog moteur)** :
  1. `src/win/Audio/AudioManager.cpp` (L1792) : `saveRecording()` est encore un stub `printf`.
  2. `src/win/Utils/SaveManager.cpp` (L1167, L1171) : `cloudUpload` / `cloudDownload` non implementes (lib externe type cURL requise).
  3. `VoiceSystem` (fige au 25 dec. 2026) : verifier l'alignement DLL `sherpa-onnx v1.13.8` (`0xC0000139`, `STATUS_ENTRYPOINT_NOT_FOUND`).
  4. `EOSManager` (avril 2026, `WINENGINE_ENABLE_EOS=OFF`) et `WINENGINE_ENABLE_SPINE=OFF`.
  5. Fichiers legers / anciens : `src/win/Core/Timer.cpp` (vide), `include/win/Animation/Animation.hpp` (13 octets), et modules restes aux dates mars–juillet 2026 (`Camera2D`, `CameraManager`, `FrustumCulling`, `SpriteBatch`, `ImageManager`, `LocalizationManager`, `Logger`, `FormationSystem`).
  6. `CMakeLists.txt` : `WINENGINE_MINGW_ROOT` cable en dur sur `C:/msys64/ucrt64` (pas encore de presets Linux/macOS ni de pipeline CPack d'export jeu final).
