// win/Gameplay/InventorySystem.hpp
#pragma once
#include <SFML/Graphics.hpp>
#include <TGUI/TGUI.hpp>
#include <string>
#include <vector>
#include <unordered_map>
#include <map>
#include <memory>
#include <functional>
#include <nlohmann/json.hpp>
#include <SimpleIni.h>

namespace win {
    class ResourceManager;
    class AudioManager;
}

namespace win {
namespace Inventory {

// =========================================================
// Énumérations
// =========================================================
enum class ItemType { Consumable, Equipment, Quest, Material, Currency, Misc };
enum class ItemRarity { Common, Uncommon, Rare, Epic, Legendary, Mythic };
enum class EquipmentSlot { None, Head, Chest, Legs, Feet, Weapon, Shield, Accessory, Ring, Necklace };
enum class SortType { None, Name, Value, Quantity, Rarity, Type };

// =========================================================
// Item
// =========================================================
struct Item {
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
    std::string category;                  // categorie libre ("plat", "colis", "trophee"...)
    std::string customSlot;                // emplacement libre ; prioritaire sur "slot" si non vide
    nlohmann::json properties = nlohmann::json::object();   // donnees libres (fraicheur, destinataire...)

    // Deux piles ne fusionnent que si elles sont identiques sur ces points.
    bool stacksWith(const Item& other) const {
        return id == other.id && category == other.category && customSlot == other.customSlot &&
               properties == other.properties;
    }

    nlohmann::json toJson() const;
    static Item fromJson(const nlohmann::json& j);
};

// =========================================================
// Inventory
// =========================================================
class Inventory {
private:
    std::vector<Item> m_items;
    int m_capacity;
    int m_gold;
    std::map<std::string, long long> m_currencies;   // hors "gold"

public:
    Inventory(int capacity = 20);
    bool addItem(const Item& item);
    bool addItem(const std::string& itemId, int quantity);  // surcharge pratique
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
    int getGold() const { return m_gold; }
    void addGold(int amount) { m_gold += amount; }
    void removeGold(int amount) { m_gold = std::max(0, m_gold - amount); }
    // Monnaies libres. "gold" designe l'or historique (getGold/addGold).
    long long getCurrency(const std::string& currency) const;
    void addCurrency(const std::string& currency, long long amount);      // montant <= 0 ignore
    bool spendCurrency(const std::string& currency, long long amount);    // false si insuffisant
    bool transferCurrency(Inventory& to, const std::string& currency, long long amount);

    // Transferts atomiques : en cas d'echec, les deux inventaires restent intacts.
    bool transferTo(Inventory& to, const std::string& itemId, int quantity);
    bool transferSlot(Inventory& to, int index, int quantity);
    std::vector<const Item*> getItemsByCategory(const std::string& category) const;

    size_t size() const { return m_items.size(); }
    bool saveToFile(const std::string& filePath) const;
    bool loadFromFile(const std::string& filePath);
};

// =========================================================
// EquipmentSystem
// =========================================================
class EquipmentSystem {
private:
    std::unordered_map<EquipmentSlot, std::unique_ptr<Item>> m_slots;
    std::map<std::string, std::unique_ptr<Item>> m_customSlots;
public:
    EquipmentSystem();
    bool equip(const Item& item, Item* replaced = nullptr);
    bool equipFromInventory(Inventory& inventory, int index);
    bool unequipToInventory(Inventory& inventory, EquipmentSlot slot);
    bool unequip(EquipmentSlot slot);
    Item* getEquippedItem(EquipmentSlot slot);
    bool isEquipped(EquipmentSlot slot) const;

    // Emplacements personnalises ("sac_thermique", "ustensile"...). A definir avant d'equiper.
    void defineSlot(const std::string& name);
    bool hasSlot(const std::string& name) const { return m_customSlots.count(name) > 0; }
    Item* getEquippedItem(const std::string& slot);
    bool unequip(const std::string& slot);
    bool unequipToInventory(Inventory& inventory, const std::string& slot);
    // Parcourt tous les objets equipes (cle : "1".."9" ou nom de l'emplacement).
    void forEachEquipped(const std::function<void(const std::string&, const Item&)>& fn) const;
    nlohmann::json toJson() const;
    void fromJson(const nlohmann::json& j);
    bool saveToFile(const std::string& filePath) const;
    bool loadFromFile(const std::string& filePath);
};

// =========================================================
// Recipe
// =========================================================
struct Recipe {
    std::string id;
    std::string name;
    std::string resultId;
    int resultCount = 1;
    std::unordered_map<std::string, int> requirements;
    float craftTime = 0.f;
    int requiredLevel = 0;
    std::string category;
    std::string craftSound;

    nlohmann::json toJson() const;
    static Recipe fromJson(const nlohmann::json& j);
};

// =========================================================
// CraftSystem
// =========================================================
class CraftSystem {
private:
    std::unordered_map<std::string, Recipe> m_recipes;
public:
    void addRecipe(const Recipe& recipe);
    const Recipe* getRecipe(const std::string& recipeId) const;  // const correct
    bool canCraft(const std::string& recipeId, const Inventory& inventory, int playerLevel = 1000000) const;
    bool craft(const std::string& recipeId, Inventory& inventory, int playerLevel = 1000000);
    void createRecipe(const std::string& id, const std::string& name, const std::string& resultId, int resultCount);
    void addRecipeRequirement(const std::string& recipeId, const std::string& itemId, int quantity);
    void setRecipeCraftTime(const std::string& recipeId, float seconds);
    void setRecipeRequiredLevel(const std::string& recipeId, int level);
    void setRecipeCategory(const std::string& recipeId, const std::string& category);
    void setRecipeCraftSound(const std::string& recipeId, const std::string& soundId);
    size_t getRecipeCount() const { return m_recipes.size(); }
    nlohmann::json toJson() const;
    void fromJson(const nlohmann::json& j);
    bool saveToFile(const std::string& filePath) const;
    bool loadFromFile(const std::string& filePath);
};

// =========================================================
// InventoryView (TGUI)
// =========================================================
class InventoryView {
private:
    Inventory* m_inventory = nullptr;
    EquipmentSystem* m_equipment = nullptr;
    win::ResourceManager* m_resourceManager = nullptr;
    win::AudioManager* m_audio = nullptr;

    tgui::Panel::Ptr m_mainPanel;
    tgui::Panel::Ptr m_slotsPanel;
    tgui::Panel::Ptr m_detailPanel;
    tgui::Label::Ptr m_titleLabel;
    tgui::Label::Ptr m_goldLabel;
    tgui::Label::Ptr m_itemNameLabel;
    tgui::Label::Ptr m_itemDescLabel;
    tgui::Label::Ptr m_itemStatsLabel;
    std::vector<tgui::Button::Ptr> m_slotButtons;

    int m_selectedIndex = -1;
    int m_slotsPerRow = 5;
    int m_slotSize = 64;
    int m_slotSpacing = 8;
    bool m_visible = false;
    bool m_showDetails = true;
    sf::Vector2f m_position = {100, 100};
    sf::Vector2f m_size = {800, 600};

    std::function<void(const Item&)> m_onItemSelected;
    std::function<void(const Item&)> m_onItemUsed;
    std::function<void(const Item&)> m_onItemEquipped;

    void updateLayout();
    void updateItemDetails(const Item& item);
    sf::Color getRarityColor(ItemRarity rarity) const;
    std::string getRarityName(ItemRarity rarity) const;
    sf::Texture* getItemTexture(const Item& item);
    void playSound(const std::string& soundId, float volume = 0.5f);

public:
    InventoryView();
    void initTguiSubWidgets(tgui::Container::Ptr targetContainer);
    void setInventory(Inventory& inv) { m_inventory = &inv; refresh(); }
    void setEquipment(EquipmentSystem& eq) { m_equipment = &eq; }
    void setResourceManager(win::ResourceManager& rm) { m_resourceManager = &rm; }
    void setAudioManager(win::AudioManager& audio) { m_audio = &audio; }
    void setPosition(const sf::Vector2f& pos);
    void setSize(const sf::Vector2f& size);
    void setSlotSize(int size) { m_slotSize = size; updateLayout(); }
    void setShowDetails(bool show) { m_showDetails = show; updateLayout(); }
    void show();
    void hide();
    void toggle();
    bool isVisible() const { return m_visible; }
    void refresh();
    void selectNext();
    void selectPrevious();
    void selectIndex(int index);
    void scrollUp() { refresh(); }
    void scrollDown() { refresh(); }
    void useSelected();
    void equipSelected();
    void dropSelected(int quantity = 1);
    Inventory* getInventory() { return m_inventory; }
    const Inventory* getInventory() const { return m_inventory; }
    int getSelectedIndex() const { return m_selectedIndex; }
    int getSlotSize() const { return m_slotSize; }
    int getSlotsPerRow() const { return m_slotsPerRow; }
    int getSlotSpacing() const { return m_slotSpacing; }
    void setOnItemSelected(std::function<void(const Item&)> cb) { m_onItemSelected = cb; }
    void setOnItemUsed(std::function<void(const Item&)> cb) { m_onItemUsed = cb; }
    void setOnItemEquipped(std::function<void(const Item&)> cb) { m_onItemEquipped = cb; }
    void handleEvent(const sf::Event&, const sf::Vector2f&) {}
    void update(float dt);
    void render(sf::RenderWindow& window);
};

} // namespace Inventory
} // namespace win