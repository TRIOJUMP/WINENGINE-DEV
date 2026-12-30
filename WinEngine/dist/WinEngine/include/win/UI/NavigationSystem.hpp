#pragma once
#include <win/Input/InputManager.hpp>
#include <SFML/Graphics.hpp>
#include <TGUI/TGUI.hpp>
#include <functional>
#include <vector>
#include <string>
#include <unordered_map>

namespace win {

namespace Quest { class QuestViewer; }
namespace Inventory { class InventoryView; }

enum class InputDevice { Keyboard, Mouse, Gamepad, Touch, Unknown };

enum class NavigationAction {
    Up, Down, Left, Right,
    Select, Back, Menu, Start,
    Next, Previous, PageUp, PageDown,
    Tab, ShiftTab, Custom
};

struct NavigationEvent {
    NavigationAction action;
    InputDevice device;
    int gamepadId = 0;
    sf::Vector2f mousePos;
    bool consumed = false;
};

class Focusable {
public:
    virtual ~Focusable() = default;
    virtual void onFocusGained() = 0;
    virtual void onFocusLost() = 0;
    virtual bool canFocus() const = 0;
    virtual std::string getFocusId() const = 0;
    virtual void onAction(NavigationAction action) = 0;
    // Vrai si l'element gere lui-meme les fleches (liste, grille) : FocusManager::handleNavigation lui envoie
    // alors Haut/Bas/Gauche/Droite au lieu de deplacer le focus. Tab / Maj+Tab deplacent toujours le focus.
    virtual bool capturesDirections() const { return false; }
};

class NavigationManager {
private:
    InputManager* m_input = nullptr;
    std::unordered_map<NavigationAction, sf::Keyboard::Key> m_keyboardBindings;
    std::unordered_map<NavigationAction, unsigned int> m_gamepadBindings;
    InputDevice m_lastDevice = InputDevice::Keyboard;
    float m_gamepadDeadzone = 20.f;
    float m_keyRepeatDelay = 0.3f;
    float m_keyRepeatInterval = 0.05f;
    struct RepeatState {
        bool down = false;     // l'action est-elle maintenue ?
        float timer = 0.f;     // temps avant la prochaine répétition
    };
    std::unordered_map<NavigationAction, RepeatState> m_repeatStates;
    std::function<void(const NavigationEvent&)> m_onNavigation;
    std::function<void(InputDevice)> m_onDeviceChanged;

    void initDefaultBindings();
    bool isActionDown(NavigationAction action, int gamepadId = 0);   // maintenue (1re frame comprise)
    InputDevice detectCurrentDevice();

public:
    NavigationManager();
    void setInputManager(InputManager& input) { m_input = &input; }
    void bindKeyboard(NavigationAction action, sf::Keyboard::Key key);
    void bindGamepad(NavigationAction action, unsigned int button);
    void setGamepadDeadzone(float deadzone) { m_gamepadDeadzone = deadzone; }
    void setKeyRepeat(float delay, float interval);
    void update(float dt);
    void handleEvent(const sf::Event& event);
    void setOnNavigation(std::function<void(const NavigationEvent&)> cb) { m_onNavigation = cb; }
    void setOnDeviceChanged(std::function<void(InputDevice)> cb) { m_onDeviceChanged = cb; }
    InputDevice getLastDevice() const { return m_lastDevice; }
};

class FocusManager {
private:
    std::vector<Focusable*> m_focusables;
    std::unordered_map<std::string, Focusable*> m_focusableMap;
    Focusable* m_currentFocus = nullptr;
    int m_currentIndex = -1;
    std::unordered_map<std::string, std::vector<std::string>> m_focusGroups;
    std::string m_currentGroup;
    bool m_cyclicNavigation = true;
    bool m_rememberLastFocus = true;
    std::unordered_map<std::string, std::string> m_lastFocusInGroup;

    // Éléments parmi lesquels on navigue : ceux du groupe courant s'il y en a un, sinon tous.
    std::vector<Focusable*> getCandidates() const;
    void moveFocus(int direction);   // +1 suivant, -1 précédent

public:
    void registerFocusable(Focusable* focusable);
    void unregisterFocusable(Focusable* focusable);
    void setFocus(Focusable* focusable);
    void setFocus(const std::string& id);
    void setFocusNext();
    void setFocusPrevious();
    void clearFocus();
    void setGroupNavigation(const std::string& group, const std::vector<std::string>& focusIds);
    void setCurrentGroup(const std::string& group);
    Focusable* getCurrentFocus() const { return m_currentFocus; }
    bool hasFocus() const { return m_currentFocus != nullptr; }
    void setCyclicNavigation(bool cyclic) { m_cyclicNavigation = cyclic; }
    void setRememberLastFocus(bool remember) { m_rememberLastFocus = remember; }
    void handleNavigation(NavigationAction action);
};

class TGUIWidgetFocusAdapter : public Focusable {
private:
    tgui::Widget::Ptr m_widget = nullptr;
    std::string m_id;

public:
    TGUIWidgetFocusAdapter(tgui::Widget::Ptr widget, const std::string& id);
    void onFocusGained() override;
    void onFocusLost() override;
    bool canFocus() const override;
    std::string getFocusId() const override;
    void onAction(NavigationAction action) override;
    tgui::Widget::Ptr getWidget() const { return m_widget; }
};

class QuestViewerFocusAdapter : public Focusable {
private:
    Quest::QuestViewer* m_viewer = nullptr;
public:
    QuestViewerFocusAdapter(Quest::QuestViewer* viewer);
    void onFocusGained() override;
    void onFocusLost() override;
    bool canFocus() const override;
    std::string getFocusId() const override;
    void onAction(NavigationAction action) override;
    bool capturesDirections() const override { return true; }
};

class InventoryViewFocusAdapter : public Focusable {
private:
    Inventory::InventoryView* m_viewer = nullptr;
public:
    InventoryViewFocusAdapter(Inventory::InventoryView* viewer);
    void onFocusGained() override;
    void onFocusLost() override;
    bool canFocus() const override;
    std::string getFocusId() const override;
    void onAction(NavigationAction action) override;
    bool capturesDirections() const override { return true; }
};

} // namespace win
