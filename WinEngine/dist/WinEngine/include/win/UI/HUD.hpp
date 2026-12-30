// win/UI/HUD.hpp
#pragma once

#include <SFML/Graphics.hpp>
#include <TGUI/TGUI.hpp>
#include <TGUI/Backend/SFML-Graphics.hpp>
#include <string>
#include <functional>
#include <unordered_map>
#include <vector>

#include "win/Input/InputManager.hpp"

namespace win {

enum class HUDType { Game, Menu, Pause, Inventory, Settings, SkillTree };

struct AudioCallbacks {
    std::function<void(const std::string&)> playSound;
    std::function<void(const std::string&)> stopSound;
};

struct HUDStyle {
    std::string themePath = "";
    sf::Color backgroundColor = sf::Color(0, 0, 0, 0);
    sf::Color textColor = sf::Color::White;
    sf::Color buttonNormal = sf::Color(70, 70, 90);
    sf::Color buttonHover = sf::Color(100, 100, 130);
    sf::Color buttonPressed = sf::Color(50, 50, 70);
    sf::Color accentColor = sf::Color(0, 150, 200);
    bool enableSounds = true;
    std::string hoverSound = "hover";
    std::string clickSound = "click";
    std::string skillLearnSound = "skill_learn";
    std::string skillUpgradeSound = "skill_upgrade";
};

struct MenuItemData {
    std::string id;
    std::string label;
    std::string icon;
    std::function<void()> action;
    std::vector<MenuItemData> subItems;
    bool enabled = true;
    bool visible = true;
    int shortcutKey = -1;
};

struct ImageButtonData {
    tgui::Button::Ptr button;
    std::string normalTextureId;
    std::string hoverTextureId;
    std::string pressedTextureId;
};

struct ImageCheckBoxData {
    tgui::CheckBox::Ptr checkBox;
    std::string uncheckedTextureId;
    std::string checkedTextureId;
};

struct ImageSliderData {
    tgui::Slider::Ptr slider;
    std::string trackTextureId;
    std::string thumbTextureId;
};

struct ImageRadioData {
    tgui::RadioButton::Ptr radio;
    std::string uncheckedTextureId;
    std::string checkedTextureId;
};

class HUD {
public:
    class MenuManager {
    private:
        std::unordered_map<std::string, std::function<void()>> m_openers;
        std::unordered_map<std::string, std::function<void()>> m_closers;
        std::string m_currentOpenMenu;
        std::function<void(const std::string&)> m_onMenuChanged;
        std::function<void()> m_onAnyMenuClosed;
    public:
        void registerMenu(const std::string& name, std::function<void()> opener, std::function<void()> closer);
        void openMenu(const std::string& name);
        void closeCurrentMenu();
        void toggleMenu(const std::string& name);
        bool isMenuOpen(const std::string& name) const;
        const std::string& getCurrentMenu() const;
        bool hasOpenMenu() const;
        void closeAllMenus();
        void setOnMenuChanged(std::function<void(const std::string&)> cb) { m_onMenuChanged = std::move(cb); }
        void setOnAnyMenuClosed(std::function<void()> cb) { m_onAnyMenuClosed = std::move(cb); }
    };

private:
    tgui::Gui m_gui;
    sf::RenderWindow* m_window = nullptr;
    InputManager* m_input = nullptr;

    sf::Vector2f m_virtualSize = {1920.f, 1080.f};
    sf::Vector2u m_screenSize = {1920, 1080};

    AudioCallbacks m_audioCallbacks;
    bool m_audioEnabled = false;
    HUDStyle m_style;
    bool m_styleCustom = false;
    tgui::Theme::Ptr m_theme;
    std::string m_themeLoadedPath;       // theme actuellement charge (ou dont le chargement a echoue)
    bool m_useVirtualSize = false;       // true apres setVirtualSize() : la GUI est mise a l'echelle

    HUDType m_currentHUDType = HUDType::Menu;
    std::unordered_map<HUDType, std::vector<tgui::Widget::Ptr>> m_hudLayers;

    std::function<void(HUDType)> m_onHUDChange;
    std::function<void(const std::string&)> m_onMenuAction;

    std::unordered_map<std::string, ImageButtonData> m_imageButtons;
    std::unordered_map<std::string, ImageCheckBoxData> m_imageCheckBoxes;
    std::unordered_map<std::string, ImageSliderData> m_imageSliders;
    std::unordered_map<std::string, ImageRadioData> m_imageRadios;

    void bindWidgetSounds(tgui::Widget::Ptr widget);
    void styleWidget(const tgui::Widget::Ptr& widget);
    void restyleContainer(const tgui::Container::Ptr& container);
    void updateVirtualLayout();
    std::string getKeyName(int key) const;

    tgui::Texture sfmlToTGUITexture(const sf::Texture& texture);

public:
    MenuManager m_menuManager;

    HUD();
    ~HUD() = default;

    void init(sf::RenderWindow& window, InputManager& input);

    void setAudioCallbacks(std::function<void(const std::string&)> play, std::function<void(const std::string&)> stop);
    // Applique le style (couleurs / theme) aux widgets crees ensuite ET a ceux deja crees.
    // Tant que setStyle() / getStyle() n'ont jamais ete appeles, l'apparence TGUI par defaut est conservee.
    void setStyle(const HUDStyle& style);
    HUDStyle& getStyle() { m_styleCustom = true; return m_style; }   // apres modification : appeler applyStyle()
    void applyStyle();

    void setVirtualSize(const sf::Vector2f& size);
    sf::Vector2f getVirtualSize() const { return m_virtualSize; }
    void setScreenSize(const sf::Vector2u& size);
    void onResize(const sf::Vector2u& newSize);

    // Met à jour l'orientation et le viewport TGUI
    void setView(const sf::View& view);

    void setHUDType(HUDType type);
    HUDType getHUDType() const { return m_currentHUDType; }
    void addWidgetToLayer(tgui::Widget::Ptr widget, HUDType type);
    void setOnHUDChange(std::function<void(HUDType)> callback) { m_onHUDChange = std::move(callback); }
    void setOnMenuAction(std::function<void(const std::string&)> callback) { m_onMenuAction = std::move(callback); }

    // =========================================================
    // STANDARD FACTORY METHODS
    // =========================================================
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

    // =========================================================
    // IMAGE-BASED WIDGETS
    // =========================================================
    tgui::Button::Ptr addImageButton(const std::string& id, const sf::Texture& normalTexture, const sf::Vector2f& pos, const sf::Vector2f& size, const sf::Texture* hoverTexture = nullptr, const sf::Texture* pressedTexture = nullptr);
    tgui::CheckBox::Ptr addImageCheckBox(const std::string& id, const sf::Vector2f& pos, bool checked, const sf::Texture& uncheckedTexture, const sf::Texture& checkedTexture);
    tgui::Slider::Ptr addImageSlider(const std::string& id, const sf::Vector2f& pos, const sf::Vector2f& size, float min, float max, float value, const sf::Texture& trackTexture, const sf::Texture& thumbTexture);
    tgui::RadioButton::Ptr addImageRadioButton(const std::string& id, const sf::Vector2f& pos, bool checked, const sf::Texture& uncheckedTexture, const sf::Texture& checkedTexture);
    tgui::Panel::Ptr addImagePanel(const std::string& id, const sf::Vector2f& pos, const sf::Vector2f& size, const sf::Texture& backgroundTexture);
    tgui::ProgressBar::Ptr addImageProgressBar(const std::string& id, const sf::Vector2f& pos, const sf::Vector2f& size, float min, float max, float value, const sf::Texture& backgroundTexture, const sf::Texture& fillTexture);

    // =========================================================
    // MISE À JOUR
    // =========================================================
    void updateImageButtonTexture(const std::string& id, const sf::Texture& texture, const std::string& state = "normal");
    void updateImageCheckBox(const std::string& id, bool checked);
    void updateImageRadio(const std::string& id, bool checked);

    // =========================================================
    // ACCÈS AUX WIDGETS
    // =========================================================
    tgui::Gui& getGui() { return m_gui; }
    tgui::Widget::Ptr getWidget(const std::string& id);
    template<typename T> typename T::Ptr getWidgetAs(const std::string& id) { return m_gui.get<T>(id); }

    void removeWidget(const std::string& id);
    void clear();
    void show(const std::string& id);
    void hide(const std::string& id);

    void handleEvent(const sf::Event& event);
    void update(float dt);
    void render(sf::RenderWindow& window);
    void render();
};

} // namespace win
