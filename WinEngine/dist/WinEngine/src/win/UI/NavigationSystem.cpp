#include <win/UI/NavigationSystem.hpp>
#include <win/UI/HUD.hpp>
#include <win/Gameplay/QuestSystem.hpp>
#include <win/Gameplay/InventorySystem.hpp>
#include <win/Utils/Logger.hpp>
#include <algorithm>
#include <cmath>

namespace win {

NavigationManager::NavigationManager() { initDefaultBindings(); }

void NavigationManager::initDefaultBindings() {
    m_keyboardBindings[NavigationAction::Up] = sf::Keyboard::Key::Up;
    m_keyboardBindings[NavigationAction::Down] = sf::Keyboard::Key::Down;
    m_keyboardBindings[NavigationAction::Left] = sf::Keyboard::Key::Left;
    m_keyboardBindings[NavigationAction::Right] = sf::Keyboard::Key::Right;
    m_keyboardBindings[NavigationAction::Select] = sf::Keyboard::Key::Enter;
    m_keyboardBindings[NavigationAction::Back] = sf::Keyboard::Key::Escape;
    m_keyboardBindings[NavigationAction::Menu] = sf::Keyboard::Key::Escape;
    m_keyboardBindings[NavigationAction::PageUp] = sf::Keyboard::Key::PageUp;
    m_keyboardBindings[NavigationAction::PageDown] = sf::Keyboard::Key::PageDown;
    // Tab / Maj+Tab sont envoyés par handleEvent (actions Tab / ShiftTab).
    // Avant : Entrée était aussi liée à Start, donc Entrée envoyait Select ET Start.

    // Manette : les directions viennent de la croix (getDpadX/Y) et du stick gauche, PAS de boutons.
    // Avant : Haut/Bas/Gauche/Droite étaient liés aux boutons 0..3, c'est-à-dire A, B, X, Y :
    // appuyer sur A envoyait Haut ET Select, et sur B Bas ET Retour.
    m_gamepadBindings[NavigationAction::Select] = 0;
    m_gamepadBindings[NavigationAction::Back] = 1;
    m_gamepadBindings[NavigationAction::Start] = 7;
    m_gamepadBindings[NavigationAction::Menu] = 7;
    m_gamepadBindings[NavigationAction::Next] = 5;
    m_gamepadBindings[NavigationAction::Previous] = 4;
}

void NavigationManager::bindKeyboard(NavigationAction action, sf::Keyboard::Key key) { m_keyboardBindings[action] = key; }
void NavigationManager::bindGamepad(NavigationAction action, unsigned int button) { m_gamepadBindings[action] = button; }
void NavigationManager::setKeyRepeat(float delay, float interval) { m_keyRepeatDelay = delay; m_keyRepeatInterval = interval; }

InputDevice NavigationManager::detectCurrentDevice() {
    if (!m_input) return InputDevice::Unknown;
    for (const auto& [action, key] : m_keyboardBindings) { if (m_input->isKeyPressed(key)) return InputDevice::Keyboard; }
    if (m_input->isMousePressed(sf::Mouse::Button::Left) || m_input->isMousePressed(sf::Mouse::Button::Right)) return InputDevice::Mouse;
    for (int id = 0; id < 8; id++) {
        if (m_input->isGamepadConnected(id)) {
            for (const auto& [action, button] : m_gamepadBindings) { if (m_input->isButtonPressed(button, id)) return InputDevice::Gamepad; }
            if (std::abs(m_input->getLeftX(id)) > m_gamepadDeadzone || std::abs(m_input->getLeftY(id)) > m_gamepadDeadzone) return InputDevice::Gamepad;
            if (std::abs(m_input->getDpadX(id)) > m_gamepadDeadzone || std::abs(m_input->getDpadY(id)) > m_gamepadDeadzone) return InputDevice::Gamepad;
            if (m_input->getTriggerL(id) > 0.1f || m_input->getTriggerR(id) > 0.1f) return InputDevice::Gamepad;
        }
    }
    return m_lastDevice;
}

// Vrai tant que l'action est maintenue (1re frame comprise).
// Avant, on utilisait isKeyPressed (vrai UNE seule frame) : la répétition des flèches ne marchait jamais.
bool NavigationManager::isActionDown(NavigationAction action, int gamepadId) {
    if (!m_input) return false;

    auto kb = m_keyboardBindings.find(action);
    if (kb != m_keyboardBindings.end() && (m_input->isKeyPressed(kb->second) || m_input->isKeyHeld(kb->second))) return true;

    auto gp = m_gamepadBindings.find(action);
    if (gp != m_gamepadBindings.end() && m_input->isGamepadConnected(gamepadId) &&
        (m_input->isButtonPressed(gp->second, gamepadId) || m_input->isButtonHeld(gp->second, gamepadId))) return true;

    const float dz = m_gamepadDeadzone;
    if (action == NavigationAction::Up    && (m_input->getLeftY(gamepadId) < -dz || m_input->getDpadY(gamepadId) < -dz)) return true;
    if (action == NavigationAction::Down  && (m_input->getLeftY(gamepadId) >  dz || m_input->getDpadY(gamepadId) >  dz)) return true;
    if (action == NavigationAction::Left  && (m_input->getLeftX(gamepadId) < -dz || m_input->getDpadX(gamepadId) < -dz)) return true;
    if (action == NavigationAction::Right && (m_input->getLeftX(gamepadId) >  dz || m_input->getDpadX(gamepadId) >  dz)) return true;
    return false;
}

void NavigationManager::update(float dt) {
    if (!m_input) return;

    InputDevice newDevice = detectCurrentDevice();
    if (newDevice != m_lastDevice && newDevice != InputDevice::Unknown) {
        m_lastDevice = newDevice;
        if (m_onDeviceChanged) m_onDeviceChanged(m_lastDevice);
    }

    static const NavigationAction kPolled[] = {
        NavigationAction::Up, NavigationAction::Down, NavigationAction::Left, NavigationAction::Right,
        NavigationAction::Select, NavigationAction::Back, NavigationAction::Next, NavigationAction::Previous,
        NavigationAction::Start, NavigationAction::PageUp, NavigationAction::PageDown
    };

    for (NavigationAction action : kPolled) {
        const bool repeats = action == NavigationAction::Up || action == NavigationAction::Down ||
                             action == NavigationAction::Left || action == NavigationAction::Right ||
                             action == NavigationAction::PageUp || action == NavigationAction::PageDown;

        RepeatState& state = m_repeatStates[action];
        if (!isActionDown(action, 0)) { state = RepeatState(); continue; }

        bool send = false;
        if (!state.down) {                       // premier instant : envoi immédiat, puis attente du délai
            state.down = true;
            state.timer = m_keyRepeatDelay;
            send = true;
        } else if (repeats) {                    // maintenu : répétition après le délai, puis à intervalle régulier
            state.timer -= dt;
            if (state.timer <= 0.f) { state.timer = m_keyRepeatInterval; send = true; }
        }

        if (send) {
            NavigationEvent event;
            event.action = action; event.device = m_lastDevice; event.gamepadId = 0;
            sf::Vector2i mouseInt = m_input->getMousePosition();
            event.mousePos = sf::Vector2f((float)mouseInt.x, (float)mouseInt.y);
            event.consumed = false;
            if (m_onNavigation) m_onNavigation(event);
        }
    }
}

void NavigationManager::handleEvent(const sf::Event& event) {
    if (!m_input) return;
    if (const auto* mouse = event.getIf<sf::Event::MouseButtonPressed>()) {
        NavigationEvent navEvent; navEvent.device = InputDevice::Mouse; navEvent.mousePos = sf::Vector2f((float)mouse->position.x, (float)mouse->position.y); navEvent.consumed = false;
        if (mouse->button == sf::Mouse::Button::Left) navEvent.action = NavigationAction::Select;
        else if (mouse->button == sf::Mouse::Button::Right) navEvent.action = NavigationAction::Back;
        else if (mouse->button == sf::Mouse::Button::Middle) navEvent.action = NavigationAction::Menu;
        else return;
        if (m_onNavigation) m_onNavigation(navEvent);
    }
    if (const auto* key = event.getIf<sf::Event::KeyPressed>()) {
        if (key->code == sf::Keyboard::Key::Tab) {
            // Tab = suivant, Maj+Tab = précédent. L'évènement porte l'état de Maj (avant : seul Maj gauche
            // était lu, et Tab envoyait aussi "Next" en plus de "ShiftTab").
            NavigationEvent navEvent;
            navEvent.action = key->shift ? NavigationAction::ShiftTab : NavigationAction::Tab;
            navEvent.device = InputDevice::Keyboard; navEvent.consumed = false;
            if (m_onNavigation) m_onNavigation(navEvent);
        }
    }
}

// =========================================================
// FOCUS MANAGER
// =========================================================

void FocusManager::registerFocusable(Focusable* focusable) {
    if (!focusable) return;
    for (auto* f : m_focusables) { if (f == focusable) return; }
    m_focusables.push_back(focusable);
    m_focusableMap[focusable->getFocusId()] = focusable;
}

void FocusManager::unregisterFocusable(Focusable* focusable) {
    if (!focusable) return;
    auto it = std::find(m_focusables.begin(), m_focusables.end(), focusable);
    if (it == m_focusables.end()) return;

    if (m_currentFocus == focusable) { m_currentFocus->onFocusLost(); m_currentFocus = nullptr; }
    m_focusables.erase(it);

    auto mapIt = m_focusableMap.find(focusable->getFocusId());
    if (mapIt != m_focusableMap.end() && mapIt->second == focusable) m_focusableMap.erase(mapIt);

    // L'index doit être recalculé : retirer un élément AVANT le courant décalait tous les suivants.
    m_currentIndex = -1;
    for (size_t i = 0; i < m_focusables.size(); i++) {
        if (m_focusables[i] == m_currentFocus) { m_currentIndex = static_cast<int>(i); break; }
    }
}

void FocusManager::setFocus(Focusable* focusable) {
    if (!focusable || !focusable->canFocus()) return;
    if (m_currentFocus == focusable) return;
    if (m_currentFocus) m_currentFocus->onFocusLost();
    m_currentFocus = focusable;
    m_currentFocus->onFocusGained();
    m_currentIndex = -1;
    for (size_t i = 0; i < m_focusables.size(); i++) {
        if (m_focusables[i] == focusable) { m_currentIndex = static_cast<int>(i); break; }
    }
    if (m_rememberLastFocus && !m_currentGroup.empty()) m_lastFocusInGroup[m_currentGroup] = focusable->getFocusId();
}

void FocusManager::setFocus(const std::string& id) {
    auto it = m_focusableMap.find(id);
    if (it != m_focusableMap.end()) setFocus(it->second);
}

std::vector<Focusable*> FocusManager::getCandidates() const {
    if (!m_currentGroup.empty()) {
        auto group = m_focusGroups.find(m_currentGroup);
        if (group != m_focusGroups.end() && !group->second.empty()) {
            std::vector<Focusable*> result;
            for (const std::string& id : group->second) {
                auto it = m_focusableMap.find(id);
                if (it != m_focusableMap.end()) result.push_back(it->second);
            }
            return result;
        }
    }
    return m_focusables;
}

// Avant : setFocusNext/Previous bouclaient SANS FIN si aucun élément n'était focalisable (tous désactivés)
// et qu'aucun n'avait le focus ; setCyclicNavigation(false) ne retirait pas le retour au début ;
// et les groupes (setGroupNavigation) n'étaient jamais utilisés pour naviguer.
void FocusManager::moveFocus(int direction) {
    std::vector<Focusable*> list = getCandidates();
    const int n = static_cast<int>(list.size());
    if (n == 0) return;

    int current = -1;
    for (int i = 0; i < n; i++) { if (list[i] == m_currentFocus) { current = i; break; } }

    int index = current;
    if (current < 0) index = (direction > 0) ? -1 : n;   // pas de focus : on part d'avant le premier / après le dernier

    for (int step = 0; step < n; ++step) {
        int next = index + direction;
        if (next < 0 || next >= n) {
            if (!m_cyclicNavigation) return;              // pas de retour à l'autre bout
            next = (next + n) % n;
        }
        index = next;
        if (list[index]->canFocus()) { setFocus(list[index]); return; }
    }
}

void FocusManager::setFocusNext() { moveFocus(+1); }
void FocusManager::setFocusPrevious() { moveFocus(-1); }

void FocusManager::clearFocus() {
    if (m_currentFocus) { m_currentFocus->onFocusLost(); m_currentFocus = nullptr; m_currentIndex = -1; }
}

void FocusManager::setGroupNavigation(const std::string& group, const std::vector<std::string>& focusIds) { m_focusGroups[group] = focusIds; }

void FocusManager::setCurrentGroup(const std::string& group) {
    m_currentGroup = group;
    auto last = m_lastFocusInGroup.find(group);
    if (m_rememberLastFocus && last != m_lastFocusInGroup.end()) { setFocus(last->second); return; }
    auto it = m_focusGroups.find(group);
    if (it != m_focusGroups.end() && !it->second.empty()) setFocus(it->second[0]);
}

void FocusManager::handleNavigation(NavigationAction action) {
    if (!m_currentFocus) { setFocusNext(); return; }
    // Un element qui gere les fleches (liste de quetes, grille d'inventaire) les recoit directement.
    const bool directional = action == NavigationAction::Up || action == NavigationAction::Down ||
                             action == NavigationAction::Left || action == NavigationAction::Right;
    if (directional && m_currentFocus->capturesDirections()) { m_currentFocus->onAction(action); return; }

    switch (action) {
        case NavigationAction::Up:
        case NavigationAction::Left:
        case NavigationAction::ShiftTab: setFocusPrevious(); break;
        case NavigationAction::Down:
        case NavigationAction::Right:
        case NavigationAction::Tab: setFocusNext(); break;
        default: m_currentFocus->onAction(action); break;
    }
}

// =========================================================
// TGUI WIDGET FOCUS ADAPTER
// =========================================================

TGUIWidgetFocusAdapter::TGUIWidgetFocusAdapter(tgui::Widget::Ptr widget, const std::string& id)
    : m_widget(widget), m_id(id) {}

void TGUIWidgetFocusAdapter::onFocusGained() {
    if (m_widget) m_widget->setFocused(true);
}

void TGUIWidgetFocusAdapter::onFocusLost() {
    if (m_widget) m_widget->setFocused(false);
}

bool TGUIWidgetFocusAdapter::canFocus() const {
    return m_widget && m_widget->isVisible() && m_widget->isEnabled() && m_widget->canGainFocus();
}

std::string TGUIWidgetFocusAdapter::getFocusId() const {
    return m_id;
}

void TGUIWidgetFocusAdapter::onAction(NavigationAction action) {
    if (!m_widget) return;
    if (action == NavigationAction::Select) {
        // Les coordonnées attendues sont celles du PARENT (getPosition), pas absolues : avant, un widget
        // dans un panneau recevait un clic décalé. On clique au centre du widget.
        tgui::Vector2f pos = m_widget->getPosition() + m_widget->getSize() / 2.f;
        m_widget->leftMousePressed(pos);
        m_widget->leftMouseReleased(pos);
    }
}

// =========================================================
// ADAPTATEURS SPECIFIQUES
// =========================================================

// Journal de quetes : Haut/Bas (ou Gauche/Droite) changent la quete selectionnee, PageUp/PageDown sautent de 5.
QuestViewerFocusAdapter::QuestViewerFocusAdapter(Quest::QuestViewer* viewer) : m_viewer(viewer) {}
void QuestViewerFocusAdapter::onFocusGained() {}
void QuestViewerFocusAdapter::onFocusLost() {}
bool QuestViewerFocusAdapter::canFocus() const { return m_viewer != nullptr && m_viewer->isVisible(); }
std::string QuestViewerFocusAdapter::getFocusId() const { return "quest_viewer"; }
void QuestViewerFocusAdapter::onAction(NavigationAction action) {
    if (!m_viewer) return;
    switch (action) {
        case NavigationAction::Up:
        case NavigationAction::Left:     m_viewer->selectPrevious(); break;
        case NavigationAction::Down:
        case NavigationAction::Right:    m_viewer->selectNext(); break;
        case NavigationAction::PageUp:   for (int i = 0; i < 5; ++i) m_viewer->selectPrevious(); break;
        case NavigationAction::PageDown: for (int i = 0; i < 5; ++i) m_viewer->selectNext(); break;
        default: break;
    }
}

// Inventaire (grille) : Gauche/Droite = case precedente/suivante, Haut/Bas = ligne precedente/suivante,
// Entree/A = utiliser l'objet. PageUp/PageDown = defilement.
InventoryViewFocusAdapter::InventoryViewFocusAdapter(Inventory::InventoryView* viewer) : m_viewer(viewer) {}
void InventoryViewFocusAdapter::onFocusGained() {}
void InventoryViewFocusAdapter::onFocusLost() {}
bool InventoryViewFocusAdapter::canFocus() const { return m_viewer != nullptr && m_viewer->isVisible(); }
std::string InventoryViewFocusAdapter::getFocusId() const { return "inventory_viewer"; }
void InventoryViewFocusAdapter::onAction(NavigationAction action) {
    if (!m_viewer) return;
    const int perRow = std::max(1, m_viewer->getSlotsPerRow());
    const int current = m_viewer->getSelectedIndex();
    switch (action) {
        case NavigationAction::Left:     m_viewer->selectPrevious(); break;
        case NavigationAction::Right:    m_viewer->selectNext(); break;
        case NavigationAction::Up:       if (current < 0) m_viewer->selectIndex(0); else m_viewer->selectIndex(current - perRow); break;
        case NavigationAction::Down:     if (current < 0) m_viewer->selectIndex(0); else m_viewer->selectIndex(current + perRow); break;
        case NavigationAction::Select:   m_viewer->useSelected(); break;
        case NavigationAction::PageUp:   m_viewer->scrollUp(); break;
        case NavigationAction::PageDown: m_viewer->scrollDown(); break;
        default: break;
    }
}

} // namespace win
