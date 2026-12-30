// win/UI/HUD.cpp
#include "win/UI/HUD.hpp"
#include "win/Utils/Logger.hpp"
#include <algorithm>
#include <memory>

namespace win {

HUD::HUD() {}

void HUD::init(sf::RenderWindow& window, InputManager& input) {
    m_window = &window;
    m_input = &input;
    m_gui.setWindow(*m_window);
    m_screenSize = window.getSize();
    updateVirtualLayout();
    WIN_LOG_INFO("HUD initialized");
}

void HUD::setAudioCallbacks(std::function<void(const std::string&)> play,
                             std::function<void(const std::string&)> stop) {
    m_audioCallbacks.playSound = std::move(play);
    m_audioCallbacks.stopSound = std::move(stop);
    m_audioEnabled = true;
}

// Taille virtuelle : les widgets sont places dans un repere fixe (ex. 1920x1080) et la GUI est mise a l'echelle
// pour remplir la fenetre en gardant le rapport largeur/hauteur (bandes noires si besoin).
// Avant, cette valeur etait simplement stockee et n'avait aucun effet. Taille nulle = retour au mode normal.
void HUD::setVirtualSize(const sf::Vector2f& size) {
    m_virtualSize = size;
    m_useVirtualSize = size.x > 0.f && size.y > 0.f;
    if (m_useVirtualSize) {
        updateVirtualLayout();
    } else {
        m_gui.setRelativeViewport(tgui::FloatRect{0.f, 0.f, 1.f, 1.f});
        m_gui.setRelativeView(tgui::FloatRect{0.f, 0.f, 1.f, 1.f});
    }
}

void HUD::updateVirtualLayout() {
    if (!m_useVirtualSize) return;
    sf::Vector2f win = m_window ? sf::Vector2f(m_window->getSize()) : sf::Vector2f(m_screenSize);
    if (win.x <= 0.f || win.y <= 0.f) return;

    const float scale = std::min(win.x / m_virtualSize.x, win.y / m_virtualSize.y);
    const float w = m_virtualSize.x * scale / win.x;   // taille du viewport en fraction de la fenetre
    const float h = m_virtualSize.y * scale / win.y;
    m_gui.setRelativeViewport(tgui::FloatRect{(1.f - w) / 2.f, (1.f - h) / 2.f, w, h});
    m_gui.setAbsoluteView(tgui::FloatRect{0.f, 0.f, m_virtualSize.x, m_virtualSize.y});
}

void HUD::setView(const sf::View& view) {
    m_useVirtualSize = false;   // une vue explicite remplace la mise a l'echelle virtuelle
    sf::Vector2f size = view.getSize();
    sf::FloatRect viewport = view.getViewport();

    m_gui.setAbsoluteView(tgui::FloatRect{-size.x / 2.f, -size.y / 2.f, size.x, size.y});

    m_gui.setRelativeViewport(tgui::FloatRect{viewport.position.x, viewport.position.y, viewport.size.x, viewport.size.y});
}
void HUD::setScreenSize(const sf::Vector2u& size) { m_screenSize = size; updateVirtualLayout(); }
void HUD::onResize(const sf::Vector2u& newSize) { m_screenSize = newSize; updateVirtualLayout(); }

void HUD::setHUDType(HUDType type) {
    if (m_currentHUDType == type) return;
    for (auto& widget : m_hudLayers[m_currentHUDType]) {
        if (widget) widget->setVisible(false);
    }
    m_currentHUDType = type;
    for (auto& widget : m_hudLayers[type]) {
        if (widget) widget->setVisible(true);
    }
    if (m_onHUDChange) m_onHUDChange(type);
}

void HUD::addWidgetToLayer(tgui::Widget::Ptr widget, HUDType type) {
    m_hudLayers[type].push_back(widget);
    widget->setVisible(m_currentHUDType == type);
}

tgui::Texture HUD::sfmlToTGUITexture(const sf::Texture& texture) {
    tgui::Texture tguiTex;
    auto size = texture.getSize();
    tguiTex.loadFromPixelData(size, texture.copyToImage().getPixelsPtr());
    return tguiTex;
}

// ---------------------------------------------------------
// STYLE (HUDStyle) : avant, les couleurs et themePath n'etaient appliques a aucun widget
// ---------------------------------------------------------
void HUD::styleWidget(const tgui::Widget::Ptr& widget) {
    if (!widget || !m_styleCustom) return;

    // 1) Theme TGUI (fichier) : remplace le rendu du widget selon son type
    if (!m_style.themePath.empty()) {
        if (m_themeLoadedPath != m_style.themePath) {
            m_themeLoadedPath = m_style.themePath;   // memorise aussi un echec : pas de nouvel essai a chaque widget
            m_theme.reset();
            try {
                m_theme = tgui::Theme::create(m_style.themePath);
            } catch (const std::exception& e) {
                WIN_LOG_WARNING(std::string("HUD: theme introuvable '") + m_style.themePath + "' : " + e.what());
            }
        }
        if (m_theme) {
            auto data = m_theme->getRendererNoThrow(widget->getWidgetType());
            if (data) { widget->setRenderer(data); return; }
        }
    }

    // 2) Couleurs du style
    const sf::Color text = m_style.textColor, normal = m_style.buttonNormal, hover = m_style.buttonHover,
                    down = m_style.buttonPressed, accent = m_style.accentColor, bg = m_style.backgroundColor;
    const std::string type = widget->getWidgetType().toStdString();

    if (type == "Button") {
        auto r = std::static_pointer_cast<tgui::Button>(widget)->getRenderer();
        r->setBackgroundColor(normal); r->setBackgroundColorHover(hover); r->setBackgroundColorDown(down);
        r->setTextColor(text); r->setTextColorHover(text); r->setTextColorDown(text);
    } else if (type == "Label") {
        std::static_pointer_cast<tgui::Label>(widget)->getRenderer()->setTextColor(text);
    } else if (type == "ProgressBar") {
        auto r = std::static_pointer_cast<tgui::ProgressBar>(widget)->getRenderer();
        r->setBackgroundColor(normal); r->setFillColor(accent); r->setTextColor(text);
    } else if (type == "Slider") {
        auto r = std::static_pointer_cast<tgui::Slider>(widget)->getRenderer();
        r->setTrackColor(normal); r->setTrackColorHover(hover);
        r->setThumbColor(accent); r->setThumbColorHover(accent);
    } else if (type == "CheckBox") {
        auto r = std::static_pointer_cast<tgui::CheckBox>(widget)->getRenderer();
        r->setBackgroundColor(normal); r->setBackgroundColorHover(hover);
        r->setTextColor(text); r->setCheckColor(accent);
    } else if (type == "RadioButton") {
        auto r = std::static_pointer_cast<tgui::RadioButton>(widget)->getRenderer();
        r->setBackgroundColor(normal); r->setBackgroundColorHover(hover);
        r->setTextColor(text); r->setCheckColor(accent);
    } else if (type == "ComboBox") {
        auto r = std::static_pointer_cast<tgui::ComboBox>(widget)->getRenderer();
        r->setBackgroundColor(normal); r->setTextColor(text);
    } else if (type == "EditBox") {
        auto r = std::static_pointer_cast<tgui::EditBox>(widget)->getRenderer();
        r->setBackgroundColor(normal); r->setTextColor(text); r->setCaretColor(accent);
    } else if (type == "Panel") {
        std::static_pointer_cast<tgui::Panel>(widget)->getRenderer()->setBackgroundColor(bg);
    } else if (type == "ScrollablePanel") {
        std::static_pointer_cast<tgui::ScrollablePanel>(widget)->getRenderer()->setBackgroundColor(bg);
    } else if (type == "MenuBar") {
        auto r = std::static_pointer_cast<tgui::MenuBar>(widget)->getRenderer();
        r->setBackgroundColor(normal); r->setTextColor(text);
        r->setSelectedBackgroundColor(hover); r->setSelectedTextColor(text);
    }
}

void HUD::restyleContainer(const tgui::Container::Ptr& container) {
    for (const auto& w : container->getWidgets()) {
        const std::string name = w->getWidgetName().toStdString();
        // Les widgets "image" gardent leurs textures : un theme/une couleur les ecraserait
        bool isImage = m_imageButtons.count(name) || m_imageCheckBoxes.count(name) ||
                       m_imageSliders.count(name) || m_imageRadios.count(name);
        if (!isImage) styleWidget(w);
        if (w->isContainer()) restyleContainer(std::static_pointer_cast<tgui::Container>(w));
    }
}

void HUD::setStyle(const HUDStyle& style) {
    m_style = style;
    m_styleCustom = true;
    applyStyle();
}

void HUD::applyStyle() {
    m_styleCustom = true;
    m_themeLoadedPath.clear();   // permet de recharger le theme si le chemin a change
    for (const auto& w : m_gui.getWidgets()) {
        const std::string name = w->getWidgetName().toStdString();
        bool isImage = m_imageButtons.count(name) || m_imageCheckBoxes.count(name) ||
                       m_imageSliders.count(name) || m_imageRadios.count(name);
        if (!isImage) styleWidget(w);
        if (w->isContainer()) restyleContainer(std::static_pointer_cast<tgui::Container>(w));
    }
}

void HUD::bindWidgetSounds(tgui::Widget::Ptr widget) {
    if (!widget) return;

    // Toujours branché : l'état du son est lu AU MOMENT de l'évènement. Avant, un widget créé AVANT
    // setAudioCallbacks() n'avait jamais de son, et HUDStyle::enableSounds était ignoré.
    widget->onMouseEnter([this]() {
        if (m_style.enableSounds && m_audioCallbacks.playSound && !m_style.hoverSound.empty()) {
            m_audioCallbacks.playSound(m_style.hoverSound);
        }
    });

    widget->getSignal("LeftMousePressed").connect([this]() {
        if (m_style.enableSounds && m_audioCallbacks.playSound && !m_style.clickSound.empty()) {
            m_audioCallbacks.playSound(m_style.clickSound);
        }
    });
}

std::string HUD::getKeyName(int key) const {
    return "Key_" + std::to_string(key);
}

// =========================================================
// STANDARD FACTORY METHODS
// =========================================================

tgui::Button::Ptr HUD::addButton(const std::string& id, const std::string& text,
                                   const sf::Vector2f& pos, const sf::Vector2f& size) {
    auto btn = tgui::Button::create(text);
    btn->setPosition(pos.x, pos.y);
    btn->setSize(size.x, size.y);
    bindWidgetSounds(btn);
    styleWidget(btn);
    m_gui.add(btn, id);
    return btn;
}

tgui::Picture::Ptr HUD::addImage(const std::string& id, const sf::Texture& texture,
                                   const sf::Vector2f& pos) {
    tgui::Texture tguiTex = sfmlToTGUITexture(texture);
    auto pic = tgui::Picture::create(tguiTex);
    pic->setPosition(pos.x, pos.y);
    m_gui.add(pic, id);
    return pic;
}

tgui::Label::Ptr HUD::addLabel(const std::string& id, const std::string& text,
                                 const sf::Vector2f& pos, unsigned int fontSize) {
    auto lbl = tgui::Label::create(text);
    lbl->setPosition(pos.x, pos.y);
    lbl->setTextSize(fontSize);
    styleWidget(lbl);
    m_gui.add(lbl, id);
    return lbl;
}

tgui::ProgressBar::Ptr HUD::addProgressBar(const std::string& id, const sf::Vector2f& pos,
                                             const sf::Vector2f& size, float min, float max, float value) {
    auto pbar = tgui::ProgressBar::create();
    pbar->setPosition(pos.x, pos.y);
    pbar->setSize(size.x, size.y);
    pbar->setMinimum(min);
    pbar->setMaximum(max);
    pbar->setValue(value);
    bindWidgetSounds(pbar);
    styleWidget(pbar);
    m_gui.add(pbar, id);
    return pbar;
}

tgui::Slider::Ptr HUD::addSlider(const std::string& id, const sf::Vector2f& pos,
                                   const sf::Vector2f& size, float min, float max, float value) {
    auto slider = tgui::Slider::create();
    slider->setPosition(pos.x, pos.y);
    slider->setSize(size.x, size.y);
    slider->setMinimum(min);
    slider->setMaximum(max);
    slider->setValue(value);
    bindWidgetSounds(slider);
    styleWidget(slider);
    m_gui.add(slider, id);
    return slider;
}

tgui::Knob::Ptr HUD::addKnob(const std::string& id, const sf::Vector2f& pos,
                               const sf::Vector2f& size, float min, float max, float value) {
    auto knob = tgui::Knob::create();
    knob->setPosition(pos.x, pos.y);
    knob->setSize(size.x, size.y);
    knob->setMinimum(min);
    knob->setMaximum(max);
    knob->setValue(value);
    bindWidgetSounds(knob);
    styleWidget(knob);
    m_gui.add(knob, id);
    return knob;
}

tgui::CheckBox::Ptr HUD::addCheckBox(const std::string& id, const std::string& text,
                                       const sf::Vector2f& pos, bool checked) {
    auto cb = tgui::CheckBox::create(text);
    cb->setPosition(pos.x, pos.y);
    cb->setChecked(checked);
    bindWidgetSounds(cb);
    styleWidget(cb);
    m_gui.add(cb, id);
    return cb;
}

tgui::RadioButton::Ptr HUD::addRadioButton(const std::string& id, const std::string& text,
                                             const sf::Vector2f& pos, bool checked) {
    auto rb = tgui::RadioButton::create();
    rb->setText(text);
    rb->setPosition(pos.x, pos.y);
    rb->setChecked(checked);
    bindWidgetSounds(rb);
    styleWidget(rb);
    m_gui.add(rb, id);
    return rb;
}

tgui::ComboBox::Ptr HUD::addComboBox(const std::string& id, const sf::Vector2f& pos,
                                       const sf::Vector2f& size) {
    auto combo = tgui::ComboBox::create();
    combo->setPosition(pos.x, pos.y);
    combo->setSize(size.x, size.y);
    bindWidgetSounds(combo);
    styleWidget(combo);
    m_gui.add(combo, id);
    return combo;
}

tgui::EditBox::Ptr HUD::addInputText(const std::string& id, const sf::Vector2f& pos,
                                       const sf::Vector2f& size) {
    auto edit = tgui::EditBox::create();
    edit->setPosition(pos.x, pos.y);
    edit->setSize(size.x, size.y);
    bindWidgetSounds(edit);
    styleWidget(edit);
    m_gui.add(edit, id);
    return edit;
}

tgui::ScrollablePanel::Ptr HUD::addScrollView(const std::string& id, const sf::Vector2f& pos,
                                                const sf::Vector2f& size) {
    auto panel = tgui::ScrollablePanel::create();
    panel->setPosition(pos.x, pos.y);
    panel->setSize(size.x, size.y);
    styleWidget(panel);
    m_gui.add(panel, id);
    return panel;
}

tgui::Panel::Ptr HUD::addPanel(const std::string& id, const sf::Vector2f& pos,
                                 const sf::Vector2f& size) {
    auto panel = tgui::Panel::create();
    panel->setPosition(pos.x, pos.y);
    panel->setSize(size.x, size.y);
    styleWidget(panel);
    m_gui.add(panel, id);
    return panel;
}

tgui::MenuBar::Ptr HUD::addMenuBar(const std::string& id, const sf::Vector2f& size) {
    auto menu = tgui::MenuBar::create();
    menu->setSize(size.x, size.y);
    styleWidget(menu);
    m_gui.add(menu, id);
    return menu;
}

// =========================================================
// IMAGE-BASED WIDGETS
// =========================================================

tgui::Button::Ptr HUD::addImageButton(const std::string& id,
                                        const sf::Texture& normalTexture,
                                        const sf::Vector2f& pos,
                                        const sf::Vector2f& size,
                                        const sf::Texture* hoverTexture,
                                        const sf::Texture* pressedTexture) {
    auto btn = tgui::Button::create("");
    btn->setPosition(pos.x, pos.y);
    btn->setSize(size.x, size.y);

    btn->getRenderer()->setTexture(sfmlToTGUITexture(normalTexture));

    if (hoverTexture) {
        btn->getRenderer()->setTextureHover(sfmlToTGUITexture(*hoverTexture));
    }
    if (pressedTexture) {
        btn->getRenderer()->setTextureDown(sfmlToTGUITexture(*pressedTexture));
    }

    bindWidgetSounds(btn);
    m_gui.add(btn, id);

    ImageButtonData data;
    data.button = btn;
    m_imageButtons[id] = data;

    return btn;
}

tgui::CheckBox::Ptr HUD::addImageCheckBox(const std::string& id,
                                            const sf::Vector2f& pos,
                                            bool checked,
                                            const sf::Texture& uncheckedTexture,
                                            const sf::Texture& checkedTexture) {
    auto cb = tgui::CheckBox::create("");
    cb->setPosition(pos.x, pos.y);
    cb->setChecked(checked);

    auto renderer = cb->getRenderer();
    renderer->setTextureUnchecked(sfmlToTGUITexture(uncheckedTexture));
    renderer->setTextureChecked(sfmlToTGUITexture(checkedTexture));

    bindWidgetSounds(cb);
    m_gui.add(cb, id);

    ImageCheckBoxData data;
    data.checkBox = cb;
    m_imageCheckBoxes[id] = data;

    return cb;
}

tgui::Slider::Ptr HUD::addImageSlider(const std::string& id,
                                        const sf::Vector2f& pos,
                                        const sf::Vector2f& size,
                                        float min, float max, float value,
                                        const sf::Texture& trackTexture,
                                        const sf::Texture& thumbTexture) {
    auto slider = tgui::Slider::create();
    slider->setPosition(pos.x, pos.y);
    slider->setSize(size.x, size.y);
    slider->setMinimum(min);
    slider->setMaximum(max);
    slider->setValue(value);

    auto renderer = slider->getRenderer();
    renderer->setTextureTrack(sfmlToTGUITexture(trackTexture));
    renderer->setTextureThumb(sfmlToTGUITexture(thumbTexture));

    bindWidgetSounds(slider);
    m_gui.add(slider, id);

    ImageSliderData data;
    data.slider = slider;
    m_imageSliders[id] = data;

    return slider;
}

tgui::RadioButton::Ptr HUD::addImageRadioButton(const std::string& id,
                                                  const sf::Vector2f& pos,
                                                  bool checked,
                                                  const sf::Texture& uncheckedTexture,
                                                  const sf::Texture& checkedTexture) {
    auto rb = tgui::RadioButton::create();
    rb->setPosition(pos.x, pos.y);
    rb->setChecked(checked);

    auto renderer = rb->getRenderer();
    renderer->setTextureUnchecked(sfmlToTGUITexture(uncheckedTexture));
    renderer->setTextureChecked(sfmlToTGUITexture(checkedTexture));

    bindWidgetSounds(rb);
    m_gui.add(rb, id);

    ImageRadioData data;
    data.radio = rb;
    m_imageRadios[id] = data;

    return rb;
}

tgui::Panel::Ptr HUD::addImagePanel(const std::string& id,
                                      const sf::Vector2f& pos,
                                      const sf::Vector2f& size,
                                      const sf::Texture& backgroundTexture) {
    auto panel = tgui::Panel::create();
    panel->setPosition(pos.x, pos.y);
    panel->setSize(size.x, size.y);
    m_gui.add(panel, id);

    auto bgImage = tgui::Picture::create(sfmlToTGUITexture(backgroundTexture));
    bgImage->setSize(size.x, size.y);
    bgImage->setPosition({0, 0});
    panel->add(bgImage);

    return panel;
}

tgui::ProgressBar::Ptr HUD::addImageProgressBar(const std::string& id,
                                                  const sf::Vector2f& pos,
                                                  const sf::Vector2f& size,
                                                  float min, float max, float value,
                                                  const sf::Texture& backgroundTexture,
                                                  const sf::Texture& fillTexture) {
    auto pbar = tgui::ProgressBar::create();
    pbar->setPosition(pos.x, pos.y);
    pbar->setSize(size.x, size.y);
    pbar->setMinimum(min);
    pbar->setMaximum(max);
    pbar->setValue(value);

    auto renderer = pbar->getRenderer();
    renderer->setTextureBackground(sfmlToTGUITexture(backgroundTexture));
    renderer->setTextureFill(sfmlToTGUITexture(fillTexture));

    bindWidgetSounds(pbar);
    m_gui.add(pbar, id);

    return pbar;
}

// =========================================================
// MISE À JOUR
// =========================================================

void HUD::updateImageButtonTexture(const std::string& id, const sf::Texture& texture, const std::string& state) {
    auto btn = m_gui.get<tgui::Button>(id);
    if (!btn) return;

    if (state == "normal") {
        btn->getRenderer()->setTexture(sfmlToTGUITexture(texture));
    } else if (state == "hover") {
        btn->getRenderer()->setTextureHover(sfmlToTGUITexture(texture));
    } else if (state == "pressed") {
        btn->getRenderer()->setTextureDown(sfmlToTGUITexture(texture));
    }
}

void HUD::updateImageCheckBox(const std::string& id, bool checked) {
    auto it = m_imageCheckBoxes.find(id);
    if (it != m_imageCheckBoxes.end() && it->second.checkBox) {
        it->second.checkBox->setChecked(checked);
    }
}

void HUD::updateImageRadio(const std::string& id, bool checked) {
    auto it = m_imageRadios.find(id);
    if (it != m_imageRadios.end() && it->second.radio) {
        it->second.radio->setChecked(checked);
    }
}

// =========================================================
// UTILITAIRES
// =========================================================

tgui::Widget::Ptr HUD::getWidget(const std::string& id) {
    return m_gui.get(id);
}

void HUD::removeWidget(const std::string& id) {
    auto w = m_gui.get(id);
    if (w) {
        m_gui.remove(w);
        // Aussi retiré des couches : sinon setHUDType() continuait à afficher/cacher un widget supprimé.
        for (auto& layer : m_hudLayers) {
            auto& widgets = layer.second;
            widgets.erase(std::remove(widgets.begin(), widgets.end(), w), widgets.end());
        }
    }
    m_imageButtons.erase(id);
    m_imageCheckBoxes.erase(id);
    m_imageSliders.erase(id);
    m_imageRadios.erase(id);
}

void HUD::clear() {
    m_gui.removeAllWidgets();
    m_hudLayers.clear();
    m_imageButtons.clear();
    m_imageCheckBoxes.clear();
    m_imageSliders.clear();
    m_imageRadios.clear();
}

void HUD::show(const std::string& id) {
    auto w = m_gui.get(id);
    if (w) w->setVisible(true);
}

void HUD::hide(const std::string& id) {
    auto w = m_gui.get(id);
    if (w) w->setVisible(false);
}

void HUD::handleEvent(const sf::Event& event) {
    bool isTouchEvent = event.is<sf::Event::TouchBegan>() ||
                        event.is<sf::Event::TouchMoved>() ||
                        event.is<sf::Event::TouchEnded>();
    if (isTouchEvent) return;

    m_gui.handleEvent(event);

    if (const auto* resized = event.getIf<sf::Event::Resized>()) {
        m_screenSize = resized->size;
        updateVirtualLayout();   // garde le rapport largeur/hauteur apres un redimensionnement
    }
}

void HUD::update(float dt) {
    m_gui.updateTime(sf::seconds(dt));
}

void HUD::render(sf::RenderWindow& window) {
    // Avant, le parametre etait ignore. Si on dessine sur une autre fenetre que celle de init(), la GUI y est rattachee.
    if (&window != m_window) {
        m_window = &window;
        m_gui.setWindow(window);
        m_screenSize = window.getSize();
        updateVirtualLayout();
    }
    m_gui.draw();
}

void HUD::render() {
    if (m_window) render(*m_window);
}

// =========================================================
// MENU MANAGER
// =========================================================

void HUD::MenuManager::registerMenu(const std::string& name, std::function<void()> opener, std::function<void()> closer) {
    m_openers[name] = std::move(opener);
    m_closers[name] = std::move(closer);
}

void HUD::MenuManager::openMenu(const std::string& name) {
    // Menu inconnu ou déjà ouvert : on ne touche à rien. Avant, ouvrir un menu inconnu FERMAIT le menu
    // courant tout en le gardant "ouvert" dans l'état, et rouvrir le même menu rappelait son opener.
    auto opener = m_openers.find(name);
    if (opener == m_openers.end()) return;
    if (m_currentOpenMenu == name) return;

    // Fonctions copiées : un opener/closer peut enregistrer d'autres menus (la table peut être réallouée).
    std::function<void()> open = opener->second;

    if (!m_currentOpenMenu.empty()) {
        std::string previous = m_currentOpenMenu;
        m_currentOpenMenu.clear();   // AVANT le closer : s'il rappelle closeCurrentMenu(), plus de récursion infinie
        auto closer = m_closers.find(previous);
        if (closer != m_closers.end() && closer->second) {
            std::function<void()> close = closer->second;
            close();
        }
    }

    m_currentOpenMenu = name;
    if (open) open();
    if (m_onMenuChanged) m_onMenuChanged(name);
}

void HUD::MenuManager::closeCurrentMenu() {
    if (m_currentOpenMenu.empty()) return;

    std::string name = m_currentOpenMenu;
    m_currentOpenMenu.clear();       // AVANT le closer (voir openMenu)
    auto closer = m_closers.find(name);
    if (closer != m_closers.end() && closer->second) {
        std::function<void()> close = closer->second;
        close();
    }
    if (m_onMenuChanged) m_onMenuChanged("");
    if (m_onAnyMenuClosed) m_onAnyMenuClosed();
}

void HUD::MenuManager::toggleMenu(const std::string& name) {
    if (m_currentOpenMenu == name) closeCurrentMenu();
    else openMenu(name);
}

bool HUD::MenuManager::isMenuOpen(const std::string& name) const {
    return m_currentOpenMenu == name;
}

const std::string& HUD::MenuManager::getCurrentMenu() const {
    return m_currentOpenMenu;
}

bool HUD::MenuManager::hasOpenMenu() const {
    return !m_currentOpenMenu.empty();
}

void HUD::MenuManager::closeAllMenus() {
    // Même comportement que closeCurrentMenu : avant, onAnyMenuClosed n'était pas appelé ici.
    closeCurrentMenu();
}

} // namespace win
