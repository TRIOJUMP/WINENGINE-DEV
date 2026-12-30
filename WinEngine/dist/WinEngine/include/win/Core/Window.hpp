// win/Core/Window.hpp
#pragma once

#include <SFML/Graphics.hpp>
#include <SFML/Window.hpp>
#include <imgui.h>
#include <imgui-SFML.h>
#include <optional>
#include <string>
#include <functional>

#ifdef _WIN32
    #define WIN32_LEAN_AND_MEAN
    #include <windows.h>
#endif

// Forward declarations
namespace win {
    class SceneManager;
    class InputManager;
    class DebugOverlay;
    class HUD;
    class MapLoader;
    class EntityManager;
    class TimerManager;

    namespace Effects {
        class LightSystem;
        class ParticleSystem;
    }

    namespace Editor {
        class LevelEditor;
    }
}

#include "win/Input/InputManager.hpp"
#include "win/UI/DebugOverlay.hpp"
#include "win/UI/HUD.hpp"
#include "win/Editor/LevelEditor.hpp"
#include "win/Core/SceneManager.hpp"

namespace win {

enum class AspectRatio {
    Free,
    Ratio16_9,
    Ratio16_10,
    Ratio4_3,
    Ratio21_9,
    Custom
};

enum class ResolutionPolicy {
    FIXED,
    STRETCH,
    SHOW_ALL,
    NO_BORDER,
    EXPAND,
    EXACT_FIT,
    CUSTOM
};

class RenderWindow {
private:
    sf::RenderWindow m_window;
    sf::Clock m_clock;
    SceneManager m_sceneManager;
    InputManager m_input;
    DebugOverlay m_debug;
    HUD m_hud;
    Editor::LevelEditor m_editor;
    sf::Color m_clearColor = sf::Color::Black;
    sf::View m_gameView;
    sf::View m_hudView;
    sf::Vector2f m_virtualSize = {1920.f, 1080.f};
    std::string m_windowTitle;

    bool m_imguiInitialized = false;
    bool m_isFullscreen     = false;
    bool m_vsyncEnabled     = true;
    unsigned int m_antialiasingLevel = 0;
    unsigned int m_frameLimit        = 0;
    float m_maxFrameTime             = 0.033f; // plafond du dt par frame (secondes)

    // Aspect ratio configuration
    AspectRatio m_aspectRatio  = AspectRatio::Ratio16_9;
    bool  m_keepAspectRatio    = true;
    float m_customRatio        = 16.f / 9.f;
    sf::Color m_letterboxColor = sf::Color::Black;
    bool  m_clipToViewport     = true;

    // Resolution Policy
    ResolutionPolicy m_resolutionPolicy = ResolutionPolicy::EXPAND;
    sf::Vector2f m_designSize           = {1920.f, 1080.f};
    sf::Vector2f m_currentViewSize      = {1920.f, 1080.f};
    sf::FloatRect m_currentViewport;

    // Résolution de sortie indépendante (utilisée en mode FIXED)
    sf::Vector2f m_outputResolution = {1920.f, 1080.f};

    std::function<sf::Vector2f(const sf::Vector2u& windowSize,
                                const sf::Vector2f& designSize)> m_customResolutionFunc;

    std::function<void(const sf::Vector2f& oldSize, const sf::Vector2f& newSize)> m_onResolutionChanged;

    void onResize(sf::Vector2u newSize);
    void updateViewport();
    void drawLetterboxBars();
    float getTargetRatio() const;

public:
    RenderWindow(const std::string& title, const sf::VideoMode& mode, const sf::State& state);
    ~RenderWindow();

    void handleEvents();
    void update(float dt);
    void render();
    void engineRun();
    bool isOpen() const;

    // Getters
    sf::RenderWindow& getRenderWindow();
    SceneManager& getScene();
    InputManager& getInput();
    DebugOverlay& getDebug();
    HUD& getHUD();
    Editor::LevelEditor& getEditor();
    sf::View& getView();

    // Virtual resolution
    void setVirtualSize(const sf::Vector2f& size);
    sf::Vector2f getVirtualSize() const { return m_virtualSize; }

    // Gestion de la résolution de sortie
    void setOutputResolution(const sf::Vector2f& resolution);
    sf::Vector2f getOutputResolution() const { return m_outputResolution; }

    // Aspect ratio & Letterbox configuration
    void setKeepAspectRatio(bool keep);
    bool getKeepAspectRatio() const;
    void setAspectRatio(AspectRatio ratio);
    AspectRatio getAspectRatio() const;
    void setCustomRatio(float ratio);
    void setLetterboxColor(const sf::Color& color);
    sf::Color getLetterboxColor() const;
    float getCurrentAspectRatio() const;

    // Vrai masquage letterbox (empêche tout rendu hors du viewport actif)
    void setClipToViewport(bool clip);
    bool isClipToViewport() const { return m_clipToViewport; }

    // Resolution Policy
    void setResolutionPolicy(ResolutionPolicy policy);
    ResolutionPolicy getResolutionPolicy() const { return m_resolutionPolicy; }

    void setDesignSize(const sf::Vector2f& size);
    sf::Vector2f getDesignSize() const { return m_designSize; }

    sf::Vector2f getCurrentViewSize() const { return m_currentViewSize; }
    sf::FloatRect getCurrentViewport() const { return m_currentViewport; }
    sf::IntRect getViewportPixelRect() const;
    bool isPointInViewport(const sf::Vector2i& screenPos) const;
    void applyViewport(sf::View& view) const;

    // Conversion coordonnées
    sf::Vector2f screenToWorld(const sf::Vector2i& screenPos) const;
    sf::Vector2f screenToWorld(const sf::Vector2f& screenPos) const;
    sf::Vector2i worldToScreen(const sf::Vector2f& worldPos) const;
    sf::FloatRect getVisibleArea() const;

    bool isLetterboxActive() const;
    sf::Vector2f getScaleFactor() const;

    void setCustomResolutionFunc(std::function<sf::Vector2f(const sf::Vector2u&,
                                                             const sf::Vector2f&)> func);

    void setOnResolutionChanged(std::function<void(const sf::Vector2f&, const sf::Vector2f&)> callback) {
        m_onResolutionChanged = callback;
    }

    // Window configuration
    void setClearColor(const sf::Color& color);
    sf::Color getClearColor() const { return m_clearColor; }
    void setView(const sf::View& view);

    void setFullscreen(bool enabled);
    void setWindowed(const sf::VideoMode& mode);

    void setVSync(bool enabled);
    bool getVSync() const { return m_vsyncEnabled; }

    void setFrameLimit(unsigned int limit);
    unsigned int getFrameLimit() const { return m_frameLimit; }

    // Plafond du dt passe a update() (defaut 0.033 s = comportement historique).
    // En dessous de 30 FPS le jeu tourne alors au ralenti ; monter a 0.1 s garde le temps reel
    // jusqu a 10 FPS tout en protegeant des gros pics (deplacement de fenetre, point d arret).
    void setMaxFrameTime(float seconds) { m_maxFrameTime = seconds < 0.001f ? 0.001f : seconds; }
    float getMaxFrameTime() const { return m_maxFrameTime; }

    void setAntialiasingLevel(unsigned int level);
    unsigned int getAntialiasingLevel() const { return m_antialiasingLevel; }

    void setTitle(const std::string& title);
    bool setIcon(const std::string& iconPath);

    // Editor
    void toggleEditor() { m_editor.toggle(); }
    bool isEditorVisible() const { return m_editor.isVisible(); }
    void initEditor(MapLoader& mapLoader, EntityManager& entityManager,
                    Effects::LightSystem& lightSystem,
                    Effects::ParticleSystem* particleSystem = nullptr,
                    TimerManager* timerManager = nullptr);
};

} // namespace win