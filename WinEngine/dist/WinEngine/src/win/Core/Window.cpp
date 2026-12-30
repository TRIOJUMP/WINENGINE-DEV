// win/Core/Window.cpp
#include "win/Core/Window.hpp"
#include "win/Utils/Logger.hpp"
#include "win/Graphics/MapLoader.hpp"
#include "win/Entity/EntityManager.hpp"
#include "win/Effects/LightSystem.hpp"
#include "win/Effects/ParticleSystem.hpp"
#include "win/Core/TimerManager.hpp"
#include <algorithm>
#include <cmath>
#include <iostream>

namespace win {

// =====================================================
// CONSTRUCTEUR
// =====================================================

RenderWindow::RenderWindow(const std::string& title, const sf::VideoMode& mode, const sf::State& state)
{
    m_windowTitle = title;
    m_designSize  = {1920.f, 1080.f};
    m_virtualSize = m_designSize;
    m_outputResolution = m_designSize;
    m_isFullscreen = (state == sf::State::Fullscreen);

    m_currentViewport = sf::FloatRect(sf::Vector2f(0.f, 0.f), sf::Vector2f(1.f, 1.f));

    sf::ContextSettings settings;
    settings.antiAliasingLevel = m_antialiasingLevel;

    m_window.create(mode, title, state, settings);

    sf::Image icon;
    if (icon.loadFromFile("assets/icon.png")) {
        m_window.setIcon(icon);
    } else {
        std::cerr << "Impossible de charger l'icone de la fenetre." << std::endl;
    }

#ifdef _WIN32
    HWND hwnd = m_window.getNativeHandle();
    UnregisterTouchWindow(hwnd);
#endif

    m_window.setVerticalSyncEnabled(m_vsyncEnabled);
    m_window.setFramerateLimit(m_frameLimit);
    m_window.setKeyRepeatEnabled(false);

    m_gameView = sf::View(sf::Vector2f(0.f, 0.f), m_virtualSize);
    m_hudView  = sf::View(sf::Vector2f(0.f, 0.f), m_virtualSize);

    updateViewport();

    m_hud.init(m_window, m_input);
    m_hud.setVirtualSize(m_virtualSize);
    m_hud.setScreenSize(m_window.getSize());

    m_clearColor = sf::Color::Black;

    m_imguiInitialized = false;
}

// =====================================================
// RATIO
// =====================================================
float RenderWindow::getTargetRatio() const {
    switch (m_aspectRatio) {
        case AspectRatio::Free:       return 0.f;
        case AspectRatio::Ratio16_9:  return 16.f / 9.f;
        case AspectRatio::Ratio16_10: return 16.f / 10.f;
        case AspectRatio::Ratio4_3:   return 4.f / 3.f;
        case AspectRatio::Ratio21_9:  return 21.f / 9.f;
        case AspectRatio::Custom:     return m_customRatio > 0.f ? m_customRatio : (16.f / 9.f);
        default: return 16.f / 9.f;
    }
}

// =====================================================
// RESOLUTION POLICY
// =====================================================
void RenderWindow::setResolutionPolicy(ResolutionPolicy policy) {
    if (m_resolutionPolicy == policy) return;

    m_resolutionPolicy = policy;
    updateViewport();

    WIN_LOG_INFO("Resolution policy changed to: " + std::to_string(static_cast<int>(policy)));
}

void RenderWindow::setDesignSize(const sf::Vector2f& size) {
    if (size.x <= 0.f || size.y <= 0.f) return;

    m_designSize  = size;
    m_virtualSize = size;

    updateViewport();

    WIN_LOG_INFO("Design size changed to: " + std::to_string(size.x) + "x" + std::to_string(size.y));
}

void RenderWindow::setOutputResolution(const sf::Vector2f& resolution) {
    if (resolution.x <= 0.f || resolution.y <= 0.f) return;
    m_outputResolution = resolution;
    updateViewport();
    WIN_LOG_INFO("Output resolution set to: " + std::to_string(resolution.x) + "x" + std::to_string(resolution.y));
}

void RenderWindow::setCustomResolutionFunc(
    std::function<sf::Vector2f(const sf::Vector2u&, const sf::Vector2f&)> func) {
    m_customResolutionFunc = func;
    setResolutionPolicy(ResolutionPolicy::CUSTOM);
}

sf::Vector2f RenderWindow::screenToWorld(const sf::Vector2i& screenPos) const {
    return m_window.mapPixelToCoords(screenPos, m_gameView);
}

sf::Vector2f RenderWindow::screenToWorld(const sf::Vector2f& screenPos) const {
    return m_window.mapPixelToCoords(
        sf::Vector2i(static_cast<int>(std::round(screenPos.x)),
                     static_cast<int>(std::round(screenPos.y))),
        m_gameView
    );
}

sf::Vector2i RenderWindow::worldToScreen(const sf::Vector2f& worldPos) const {
    return m_window.mapCoordsToPixel(worldPos, m_gameView);
}

sf::FloatRect RenderWindow::getVisibleArea() const {
    sf::Vector2f center = m_gameView.getCenter();
    sf::Vector2f size   = m_gameView.getSize();
    return sf::FloatRect(
        sf::Vector2f(center.x - size.x * 0.5f, center.y - size.y * 0.5f),
        size
    );
}

bool RenderWindow::isLetterboxActive() const {
    constexpr float eps = 0.0005f;
    return (m_currentViewport.position.x > eps ||
            m_currentViewport.position.y > eps ||
            m_currentViewport.size.x < 1.f - eps ||
            m_currentViewport.size.y < 1.f - eps);
}

sf::IntRect RenderWindow::getViewportPixelRect() const {
    sf::Vector2u winSize = m_window.getSize();
    int x = static_cast<int>(std::round(m_currentViewport.position.x * static_cast<float>(winSize.x)));
    int y = static_cast<int>(std::round(m_currentViewport.position.y * static_cast<float>(winSize.y)));
    int w = static_cast<int>(std::round(m_currentViewport.size.x * static_cast<float>(winSize.x)));
    int h = static_cast<int>(std::round(m_currentViewport.size.y * static_cast<float>(winSize.y)));
    return sf::IntRect({x, y}, {std::max(0, w), std::max(0, h)});
}

bool RenderWindow::isPointInViewport(const sf::Vector2i& screenPos) const {
    return getViewportPixelRect().contains(screenPos);
}

void RenderWindow::applyViewport(sf::View& view) const {
    view.setViewport(m_currentViewport);
}

sf::Vector2f RenderWindow::getScaleFactor() const {
    sf::IntRect vp = getViewportPixelRect();
    if (vp.size.x == 0 || vp.size.y == 0) return {1.f, 1.f};

    return {
        static_cast<float>(vp.size.x) / m_currentViewSize.x,
        static_cast<float>(vp.size.y) / m_currentViewSize.y
    };
}

// =====================================================
// VIEWPORT / LETTERBOX & EXPAND LOGIC
// =====================================================
void RenderWindow::updateViewport() {
    if (!m_window.isOpen())
        return;

    sf::Vector2u size = m_window.getSize();
    if (size.x == 0 || size.y == 0)
        return;

    float windowRatio = static_cast<float>(size.x) / static_cast<float>(size.y);
    float designRatio = m_designSize.x / m_designSize.y;
    if (m_keepAspectRatio && m_aspectRatio != AspectRatio::Free) {
        float targetRatio = getTargetRatio();
        if (targetRatio > 0.f) {
            designRatio = targetRatio;
        }
    }

    sf::FloatRect viewport(sf::Vector2f(0.f, 0.f), sf::Vector2f(1.f, 1.f));
    sf::Vector2f viewSize = m_designSize;

    switch (m_resolutionPolicy) {
        case ResolutionPolicy::FIXED:
        {
            viewSize = m_designSize;

            float vw = m_outputResolution.x / static_cast<float>(size.x);
            float vh = m_outputResolution.y / static_cast<float>(size.y);
            vw = std::min(vw, 1.f);
            vh = std::min(vh, 1.f);

            viewport = sf::FloatRect(
                sf::Vector2f((1.f - vw) * 0.5f, (1.f - vh) * 0.5f),
                sf::Vector2f(vw, vh)
            );
            break;
        }

        case ResolutionPolicy::STRETCH:
        {
            viewSize = m_designSize;
            viewport = sf::FloatRect(sf::Vector2f(0.f, 0.f), sf::Vector2f(1.f, 1.f));
            break;
        }

        case ResolutionPolicy::SHOW_ALL:
        {
            viewSize = m_designSize;
            if (!m_keepAspectRatio || m_aspectRatio == AspectRatio::Free) {
                viewport = sf::FloatRect(sf::Vector2f(0.f, 0.f), sf::Vector2f(1.f, 1.f));
            } else if (windowRatio > designRatio) {
                float width = designRatio / windowRatio;
                viewport = sf::FloatRect(
                    sf::Vector2f((1.f - width) * 0.5f, 0.f),
                    sf::Vector2f(width, 1.f)
                );
            } else if (windowRatio < designRatio) {
                float height = windowRatio / designRatio;
                viewport = sf::FloatRect(
                    sf::Vector2f(0.f, (1.f - height) * 0.5f),
                    sf::Vector2f(1.f, height)
                );
            }
            break;
        }

        case ResolutionPolicy::EXPAND:
        {
            viewport = sf::FloatRect(sf::Vector2f(0.f, 0.f), sf::Vector2f(1.f, 1.f));
            if (windowRatio > designRatio) {
                viewSize.x = m_designSize.y * windowRatio;
                viewSize.y = m_designSize.y;
            } else {
                viewSize.x = m_designSize.x;
                viewSize.y = m_designSize.x / windowRatio;
            }
            break;
        }

        case ResolutionPolicy::NO_BORDER:
        {
            if (windowRatio > designRatio) {
                viewSize.x = m_designSize.y * windowRatio;
                viewSize.y = m_designSize.y;
            } else {
                viewSize.x = m_designSize.x;
                viewSize.y = m_designSize.x / windowRatio;
            }
            viewport = sf::FloatRect(sf::Vector2f(0.f, 0.f), sf::Vector2f(1.f, 1.f));
            break;
        }

        case ResolutionPolicy::EXACT_FIT:
        {
            viewSize = sf::Vector2f((float)size.x, (float)size.y);
            viewport = sf::FloatRect(sf::Vector2f(0.f, 0.f), sf::Vector2f(1.f, 1.f));
            break;
        }

        case ResolutionPolicy::CUSTOM:
        {
            if (m_customResolutionFunc) {
                viewSize = m_customResolutionFunc(size, m_designSize);
            } else {
                viewSize = m_designSize;
                if (windowRatio > designRatio) {
                    viewSize.y = m_designSize.x / windowRatio;
                } else {
                    viewSize.x = m_designSize.y * windowRatio;
                }
            }
            viewport = sf::FloatRect(sf::Vector2f(0.f, 0.f), sf::Vector2f(1.f, 1.f));
            break;
        }
    }

    sf::Vector2f oldViewSize = m_currentViewSize;

    m_currentViewSize = viewSize;
    m_currentViewport = viewport;

    m_gameView.setSize(viewSize);
    m_gameView.setViewport(viewport);
    m_gameView.setCenter(sf::Vector2f(0.f, 0.f));

    m_hudView.setSize(viewSize);
    m_hudView.setViewport(viewport);
    m_hudView.setCenter(sf::Vector2f(0.f, 0.f));

    m_window.setView(m_gameView);
    m_hud.setView(m_hudView);

    if (m_onResolutionChanged &&
        (std::abs(oldViewSize.x - viewSize.x) > 0.01f ||
         std::abs(oldViewSize.y - viewSize.y) > 0.01f)) {
        m_onResolutionChanged(oldViewSize, viewSize);
    }
}

void RenderWindow::drawLetterboxBars() {
    sf::Vector2u winSize = m_window.getSize();
    if (winSize.x == 0 || winSize.y == 0) return;

    sf::IntRect vp = getViewportPixelRect();
    float winW = static_cast<float>(winSize.x);
    float winH = static_cast<float>(winSize.y);

    float left   = static_cast<float>(vp.position.x);
    float top    = static_cast<float>(vp.position.y);
    float right  = static_cast<float>(vp.position.x + vp.size.x);
    float bottom = static_cast<float>(vp.position.y + vp.size.y);

    sf::View screenView(sf::FloatRect({0.f, 0.f}, {winW, winH}));
    m_window.setView(screenView);

    sf::RectangleShape bar;
    bar.setFillColor(m_letterboxColor);

    if (left > 0.f) {
        bar.setPosition({0.f, 0.f});
        bar.setSize({left, winH});
        m_window.draw(bar);
    }
    if (right < winW) {
        bar.setPosition({right, 0.f});
        bar.setSize({winW - right, winH});
        m_window.draw(bar);
    }
    if (top > 0.f) {
        bar.setPosition({0.f, 0.f});
        bar.setSize({winW, top});
        m_window.draw(bar);
    }
    if (bottom < winH) {
        bar.setPosition({0.f, bottom});
        bar.setSize({winW, winH - bottom});
        m_window.draw(bar);
    }
}

// =====================================================
// DTOR
// =====================================================
RenderWindow::~RenderWindow() {
    if (m_imguiInitialized) {
        ImGui::SFML::Shutdown();
        m_imguiInitialized = false;
    }
}

// =====================================================
// GETTERS
// =====================================================
bool RenderWindow::isOpen() const {
    return m_window.isOpen();
}

sf::RenderWindow& RenderWindow::getRenderWindow() {
    return m_window;
}

SceneManager& RenderWindow::getScene() {
    return m_sceneManager;
}

InputManager& RenderWindow::getInput() {
    return m_input;
}

DebugOverlay& RenderWindow::getDebug() {
    return m_debug;
}

HUD& RenderWindow::getHUD() {
    return m_hud;
}

Editor::LevelEditor& RenderWindow::getEditor() {
    return m_editor;
}

sf::View& RenderWindow::getView() {
    return m_gameView;
}

// =====================================================
// CONFIG
// =====================================================
void RenderWindow::setClearColor(const sf::Color& color) {
    m_clearColor = color;
}

void RenderWindow::setView(const sf::View& view) {
    m_gameView = view;
    m_window.setView(m_gameView);
}

void RenderWindow::setVirtualSize(const sf::Vector2f& size) {
    m_virtualSize = size;
    m_designSize  = size;
    updateViewport();

    m_hud.setVirtualSize(size);
}

void RenderWindow::setKeepAspectRatio(bool keep) {
    m_keepAspectRatio = keep;
    updateViewport();
}

bool RenderWindow::getKeepAspectRatio() const {
    return m_keepAspectRatio;
}

void RenderWindow::setAspectRatio(AspectRatio ratio) {
    m_aspectRatio = ratio;
    updateViewport();
}

AspectRatio RenderWindow::getAspectRatio() const {
    return m_aspectRatio;
}

void RenderWindow::setCustomRatio(float ratio) {
    m_customRatio = ratio;
    if (m_aspectRatio == AspectRatio::Custom)
        updateViewport();
}

void RenderWindow::setLetterboxColor(const sf::Color& color) {
    m_letterboxColor = color;
}

sf::Color RenderWindow::getLetterboxColor() const {
    return m_letterboxColor;
}

void RenderWindow::setClipToViewport(bool clip) {
    m_clipToViewport = clip;
}

float RenderWindow::getCurrentAspectRatio() const {
    auto size = m_window.getSize();
    if (size.y == 0)
        return 0.f;
    return static_cast<float>(size.x) / static_cast<float>(size.y);
}

void RenderWindow::setVSync(bool enabled) {
    m_vsyncEnabled = enabled;
    m_window.setVerticalSyncEnabled(enabled);
}

void RenderWindow::setFrameLimit(unsigned int limit) {
    m_frameLimit = limit;
    m_window.setFramerateLimit(limit);
}

void RenderWindow::setAntialiasingLevel(unsigned int level) {
    if (m_antialiasingLevel == level) return;
    m_antialiasingLevel = level;

    if (m_window.isOpen()) {
        if (m_isFullscreen) {
            setFullscreen(true);
        } else {
            setWindowed(sf::VideoMode(m_window.getSize()));
        }
    }
}

void RenderWindow::setTitle(const std::string& title) {
    m_windowTitle = title;
    if (m_window.isOpen())
        m_window.setTitle(title);
}

bool RenderWindow::setIcon(const std::string& iconPath) {
    sf::Image icon;
    if (!icon.loadFromFile(iconPath)) {
        return false;
    }
    m_window.setIcon(icon);
    return true;
}

// =====================================================
// RESIZE
// =====================================================
void RenderWindow::onResize(sf::Vector2u newSize) {
    if (newSize.x == 0 || newSize.y == 0)
        return;

    updateViewport();

    m_hud.setScreenSize(newSize);
    m_hud.onResize(newSize);
}

// =====================================================
// SETWINDOWED - redimensionnement sans recréation
// =====================================================
void RenderWindow::setWindowed(const sf::VideoMode& mode) {
    if (!m_window.isOpen()) return;

    if (m_isFullscreen) {
#ifdef _WIN32
        HWND hwnd = m_window.getNativeHandle();
        SetWindowLongPtr(hwnd, GWL_STYLE,
            WS_OVERLAPPEDWINDOW | WS_VISIBLE);
        SetWindowPos(hwnd, HWND_NOTOPMOST, 0, 0, 0, 0,
            SWP_NOMOVE | SWP_NOSIZE | SWP_FRAMECHANGED);
#endif
        m_isFullscreen = false;
    }

    m_window.setSize(mode.size);

    sf::VideoMode desktop = sf::VideoMode::getDesktopMode();
    int x = (static_cast<int>(desktop.size.x) - static_cast<int>(mode.size.x)) / 2;
    int y = (static_cast<int>(desktop.size.y) - static_cast<int>(mode.size.y)) / 2;
    m_window.setPosition({x, y});

    m_window.setVerticalSyncEnabled(m_vsyncEnabled);
    m_window.setFramerateLimit(m_frameLimit);

    updateViewport();
    m_hud.setScreenSize(m_window.getSize());
}

// =====================================================
// SETFULLSCREEN - borderless windowed sans recréation
// =====================================================
void RenderWindow::setFullscreen(bool enabled) {
    if (!m_window.isOpen()) return;
    if (m_isFullscreen == enabled) return;

    m_isFullscreen = enabled;

#ifdef _WIN32
    HWND hwnd = m_window.getNativeHandle();

    if (enabled) {
        SetWindowLongPtr(hwnd, GWL_STYLE,
            WS_POPUP | WS_VISIBLE);

        HMONITOR monitor = MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST);
        MONITORINFO mi = {};
        mi.cbSize = sizeof(MONITORINFO);
        GetMonitorInfo(monitor, &mi);

        int w = mi.rcMonitor.right - mi.rcMonitor.left;
        int h = mi.rcMonitor.bottom - mi.rcMonitor.top;

        SetWindowPos(hwnd, HWND_TOP,
            mi.rcMonitor.left, mi.rcMonitor.top, w, h,
            SWP_FRAMECHANGED | SWP_NOOWNERZORDER);

        m_window.setSize({static_cast<unsigned>(w), static_cast<unsigned>(h)});
    } else {
        SetWindowLongPtr(hwnd, GWL_STYLE,
            WS_OVERLAPPEDWINDOW | WS_VISIBLE);
        SetWindowPos(hwnd, HWND_NOTOPMOST, 0, 0, 0, 0,
            SWP_NOMOVE | SWP_NOSIZE | SWP_FRAMECHANGED);

        sf::Vector2u size = m_window.getSize();
        sf::VideoMode desktop = sf::VideoMode::getDesktopMode();
        int x = (static_cast<int>(desktop.size.x) - static_cast<int>(size.x)) / 2;
        int y = (static_cast<int>(desktop.size.y) - static_cast<int>(size.y)) / 2;
        m_window.setPosition({x, y});
    }

    updateViewport();

#else
    bool imguiWasInit = m_imguiInitialized;
    if (imguiWasInit) {
        ImGui::SFML::Shutdown();
        m_imguiInitialized = false;
    }

    m_window.close();

    sf::ContextSettings settings;
    settings.antiAliasingLevel = m_antialiasingLevel;

    if (enabled) {
        sf::VideoMode desktop = sf::VideoMode::getDesktopMode();
        m_window.create(desktop, m_windowTitle, sf::State::Fullscreen, settings);
    } else {
        sf::Vector2u oldSize = m_window.getSize();
        if (oldSize.x == 0 || oldSize.y == 0) oldSize = {1280, 720};
        m_window.create(sf::VideoMode(oldSize), m_windowTitle, sf::State::Windowed, settings);
    }

    m_window.setVerticalSyncEnabled(m_vsyncEnabled);
    m_window.setFramerateLimit(m_frameLimit);
    m_window.setKeyRepeatEnabled(false);

    updateViewport();

    m_hud.init(m_window, m_input);
    m_hud.setVirtualSize(m_virtualSize);
    m_hud.setScreenSize(m_window.getSize());

    if (imguiWasInit) {
        (void)ImGui::SFML::Init(m_window);
        m_imguiInitialized = true;
    }
#endif

    m_window.setVerticalSyncEnabled(m_vsyncEnabled);
    m_window.setFramerateLimit(m_frameLimit);

    updateViewport();
    m_hud.setScreenSize(m_window.getSize());
}

// =====================================================
// EVENTS
// =====================================================
void RenderWindow::handleEvents() {
    while (std::optional event = m_window.pollEvent()) {

        if (event->is<sf::Event::Closed>()) {
            m_window.close();
            continue;
        }

        if (const auto* resized = event->getIf<sf::Event::Resized>()) {
            onResize(resized->size);
        }

        bool isTouchEvent = event->is<sf::Event::TouchBegan>() ||
                            event->is<sf::Event::TouchMoved>() ||
                            event->is<sf::Event::TouchEnded>();

        if (isTouchEvent) {
            continue;
        }

        if (m_imguiInitialized)
            ImGui::SFML::ProcessEvent(m_window, *event);

        m_sceneManager.handleEvents(*event);
        m_input.handleEvents(*event);
        m_hud.handleEvent(*event);
        m_editor.handleEvent(*event);
    }
}

// =====================================================
// UPDATE
// =====================================================
void RenderWindow::update(float dt) {
    if (m_imguiInitialized) {
        float safeDt = std::max(dt, 0.0001f);
        ImGui::SFML::Update(m_window, sf::seconds(safeDt));
    }

    m_debug.update(dt);
    m_sceneManager.update(dt, m_input);
    m_hud.update(dt);
    m_editor.update(dt);
}

// =====================================================
// RENDER
// =====================================================
void RenderWindow::render() {
    if (!m_window.isOpen())
        return;

    sf::Vector2u winSize = m_window.getSize();
    if (winSize.x == 0 || winSize.y == 0)
        return;

    m_window.clear(m_letterboxColor);

    // Fond de jeu strictement dans la zone du viewport actif
    if (m_clearColor != m_letterboxColor) {
        sf::View screenView(sf::FloatRect(
            {0.f, 0.f},
            {static_cast<float>(winSize.x), static_cast<float>(winSize.y)}
        ));
        m_window.setView(screenView);
        sf::IntRect vp = getViewportPixelRect();
        sf::RectangleShape bg({static_cast<float>(vp.size.x), static_cast<float>(vp.size.y)});
        bg.setPosition({static_cast<float>(vp.position.x), static_cast<float>(vp.position.y)});
        bg.setFillColor(m_clearColor);
        m_window.draw(bg);
    }

    m_window.setView(m_gameView);
    m_sceneManager.render(m_window);

    m_editor.renderDebug();

    m_window.setView(m_hudView);
    m_hud.render(m_window);
    m_debug.render();

    // Masquage réel des bandes letterbox / pillarbox après le rendu de la scène et du HUD
    if (m_clipToViewport && isLetterboxActive()) {
        drawLetterboxBars();
    }

    m_window.setView(m_hudView);
    m_editor.render();

    if (m_imguiInitialized) {
        ImGui::SFML::Render(m_window);
    }

    m_window.display();
}

// =====================================================
// MAIN LOOP
// =====================================================
void RenderWindow::engineRun() {

    if (!m_imguiInitialized) {
        (void)ImGui::SFML::Init(m_window);
        m_imguiInitialized = true;
        WIN_LOG_INFO("ImGui initialized");
    }

    m_clock.restart();

    while (isOpen()) {
        float dt = m_clock.restart().asSeconds();
        if (dt < 0.0001f)
            dt = 0.0001f;
        if (dt > m_maxFrameTime)
            dt = m_maxFrameTime;

        handleEvents();

        sf::Vector2u winSize = m_window.getSize();
        if (winSize.x == 0 || winSize.y == 0) {
            sf::sleep(sf::milliseconds(16));
            continue;
        }

        bool hasFocus = m_window.hasFocus();
        if (hasFocus) {
            m_input.update(dt);
        }

        update(dt);
        render();

        if (!hasFocus) {
            sf::sleep(sf::milliseconds(16));
        }
    }

    if (m_imguiInitialized) {
        ImGui::SFML::Shutdown();
        m_imguiInitialized = false;
    }
}

// =====================================================
// EDITOR
// =====================================================
void RenderWindow::initEditor(
    MapLoader& mapLoader,
    EntityManager& entityManager,
    Effects::LightSystem& lightSystem,
    Effects::ParticleSystem* particleSystem,
    TimerManager* timerManager)
{
    WIN_LOG_INFO("Initializing Level Editor...");

    m_editor.init(
        m_window,
        mapLoader,
        entityManager,
        lightSystem,
        particleSystem,
        timerManager,
        &m_input);

    WIN_LOG_INFO("Level Editor initialized successfully");
}

} // namespace win