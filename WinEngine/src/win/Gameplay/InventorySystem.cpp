// win/Gameplay/InventorySystem.cpp
#include "win/Gameplay/InventorySystem.hpp"
#include "win/Resources/ResourceManager.hpp"
#include "win/Audio/AudioManager.hpp"
#include <fstream>
#include <algorithm>
#include <optional>
#include <limits>
#include <filesystem>
#include <iostream>

namespace win {
namespace Inventory {

// =========================================================
// Item
// =========================================================
nlohmann::json Item::toJson() const {
    nlohmann::json j;
    j["id"] = id;
    j["name"] = name;
    j["description"] = description;
    j["type"] = static_cast<int>(type);
    j["rarity"] = static_cast<int>(rarity);
    j["quantity"] = quantity;
    j["maxStack"] = maxStack;
    j["value"] = value;
    j["tradable"] = tradable;
    j["droppable"] = droppable;
    j["usable"] = usable;
    j["equippable"] = equippable;
    j["slot"] = static_cast<int>(slot);
    j["textureId"] = textureId;
    if (!category.empty()) j["category"] = category;
    if (!customSlot.empty()) j["customSlot"] = customSlot;
    if (!properties.empty()) j["properties"] = properties;
    for (const auto& [key, val] : attributes) j["attributes"][key] = val;
    return j;
}

Item Item::fromJson(const nlohmann::json& j) {
    Item item;
    item.id = j.value("id", "");
    item.name = j.value("name", "");
    item.description = j.value("description", "");
    item.type = static_cast<ItemType>(j.value("type", 0));
    item.rarity = static_cast<ItemRarity>(j.value("rarity", 0));
    item.quantity = j.value("quantity", 1);
    item.maxStack = j.value("maxStack", 99);
    item.value = j.value("value", 0);
    item.tradable = j.value("tradable", true);
    item.droppable = j.value("droppable", true);
    item.usable = j.value("usable", false);
    item.equippable = j.value("equippable", false);
    item.slot = static_cast<EquipmentSlot>(j.value("slot", 0));
    item.textureId = j.value("textureId", "");
    item.category = j.value("category", "");
    item.customSlot = j.value("customSlot", "");
    if (j.contains("properties") && j["properties"].is_object()) item.properties = j["properties"];
    if (j.contains("attributes")) {
        for (auto& [key, val] : j["attributes"].items()) item.attributes[key] = val.get<float>();
    }
    return item;
}

// =========================================================
// Inventory
// =========================================================
Inventory::Inventory(int capacity) : m_capacity(capacity), m_gold(0) {}

bool Inventory::addItem(const Item& item) {
    if (item.quantity <= 0 || item.maxStack <= 0) return false;

    // Verifier d'abord que tout tient (ajout atomique)
    int space = 0;
    for (const auto& slotItem : m_items) {
        if (slotItem.stacksWith(item) && slotItem.quantity < slotItem.maxStack) {
            space += (slotItem.maxStack - slotItem.quantity);
        }
    }
    int freeSlots = std::max(0, m_capacity - static_cast<int>(m_items.size()));
    space += freeSlots * item.maxStack;
    if (space < item.quantity) return false;

    Item itemToAdd = item;
    for (auto& slotItem : m_items) {
        if (slotItem.stacksWith(itemToAdd) && slotItem.quantity < slotItem.maxStack) {
            int available = slotItem.maxStack - slotItem.quantity;
            if (itemToAdd.quantity <= available) {
                slotItem.quantity += itemToAdd.quantity;
                return true;
            } else {
                slotItem.quantity = slotItem.maxStack;
                itemToAdd.quantity -= available;
            }
        }
    }
    while (itemToAdd.quantity > 0) {
        if ((int)m_items.size() >= m_capacity) return false;
        Item newStack = itemToAdd;
        if (itemToAdd.quantity > itemToAdd.maxStack) {
            newStack.quantity = itemToAdd.maxStack;
            itemToAdd.quantity -= itemToAdd.maxStack;
        } else {
            newStack.quantity = itemToAdd.quantity;
            itemToAdd.quantity = 0;
        }
        m_items.push_back(newStack);
    }
    return true;
}

namespace {
Inventory::ItemFactory& itemFactory() { static Inventory::ItemFactory f; return f; }
}
void Inventory::setItemFactory(ItemFactory factory) { itemFactory() = std::move(factory); }

Item Inventory::makeItem(const std::string& id, int quantity) {
    Item item;
    if (itemFactory() && itemFactory()(id, quantity, item)) { item.quantity = quantity; return item; }
    item = Item();
    item.id = id; item.name = id; item.quantity = quantity; item.maxStack = 999;
    return item;
}

bool Inventory::addItem(const std::string& itemId, int quantity) {
    return addItem(makeItem(itemId, quantity));
}

bool Inventory::removeItem(const std::string& itemId, int quantity) {
    if (quantity <= 0 || !hasItem(itemId, quantity)) return false;
    int remaining = quantity;
    for (auto it = m_items.begin(); it != m_items.end(); ) {
        if (it->id == itemId) {
            if (it->quantity > remaining) {
                it->quantity -= remaining;
                return true;
            } else {
                remaining -= it->quantity;
                it = m_items.erase(it);
                if (remaining <= 0) return true;
                continue;
            }
        }
        ++it;
    }
    return remaining <= 0;
}

bool Inventory::removeItem(int index, int quantity) {
    if (index < 0 || index >= (int)m_items.size() || quantity <= 0) return false;
    if (m_items[index].quantity < quantity) return false;
    if (m_items[index].quantity > quantity) {
        m_items[index].quantity -= quantity;
    } else {
        m_items.erase(m_items.begin() + index);
    }
    return true;
}

bool Inventory::hasItem(const std::string& itemId, int quantity) const {
    int count = 0;
    for (const auto& item : m_items) {
        if (item.id == itemId) {
            count += item.quantity;
            if (count >= quantity) return true;
        }
    }
    return count >= quantity;
}

int Inventory::getItemCount(const std::string& itemId) const {
    int count = 0;
    for (const auto& item : m_items) {
        if (item.id == itemId) count += item.quantity;
    }
    return count;
}

Item* Inventory::getItemAt(int index) {
    return (index >= 0 && index < (int)m_items.size()) ? &m_items[index] : nullptr;
}

const Item* Inventory::getItemAt(int index) const {
    return (index >= 0 && index < (int)m_items.size()) ? &m_items[index] : nullptr;
}

void Inventory::clear() { m_items.clear(); }

void Inventory::sort(SortType type) {
    if (type == SortType::None) return;
    std::sort(m_items.begin(), m_items.end(), [type](const Item& a, const Item& b) {
        switch (type) {
            case SortType::Name:     return a.name < b.name;
            case SortType::Value:    return a.value > b.value;
            case SortType::Quantity: return a.quantity > b.quantity;
            case SortType::Rarity:   return (int)a.rarity > (int)b.rarity;
            case SortType::Type:     return (int)a.type < (int)b.type;
            default: return false;
        }
    });
}

long long Inventory::getCurrency(const std::string& currency) const {
    if (currency == "gold") return m_gold;
    auto it = m_currencies.find(currency);
    return it == m_currencies.end() ? 0 : it->second;
}

void Inventory::addCurrency(const std::string& currency, long long amount) {
    if (amount <= 0 || currency.empty()) return;
    if (currency == "gold") {
        const long long total = static_cast<long long>(m_gold) + amount;
        m_gold = static_cast<int>(std::min<long long>(total, std::numeric_limits<int>::max()));
    } else {
        m_currencies[currency] += amount;
    }
}

bool Inventory::spendCurrency(const std::string& currency, long long amount) {
    if (amount < 0 || getCurrency(currency) < amount) return false;
    if (amount == 0) return true;
    if (currency == "gold") m_gold -= static_cast<int>(amount);
    else m_currencies[currency] -= amount;
    return true;
}

bool Inventory::transferCurrency(Inventory& to, const std::string& currency, long long amount) {
    if (&to == this || amount <= 0) return false;
    if (currency == "gold" && amount > std::numeric_limits<int>::max() - static_cast<long long>(to.m_gold)) return false;
    if (!spendCurrency(currency, amount)) return false;
    to.addCurrency(currency, amount);
    return true;
}

bool Inventory::transferTo(Inventory& to, const std::string& itemId, int quantity) {
    if (&to == this || quantity <= 0 || !hasItem(itemId, quantity)) return false;
    Inventory source = *this, target = to;      // on travaille sur des copies, puis on valide
    int remaining = quantity;
    for (int i = 0; i < static_cast<int>(source.m_items.size()) && remaining > 0;) {
        if (source.m_items[i].id != itemId) { ++i; continue; }
        Item part = source.m_items[i];
        part.quantity = std::min(part.quantity, remaining);
        if (!target.addItem(part)) return false;
        remaining -= part.quantity;
        const bool emptied = part.quantity == source.m_items[i].quantity;
        source.removeItem(i, part.quantity);
        if (!emptied) ++i;
    }
    *this = std::move(source);
    to = std::move(target);
    return true;
}

bool Inventory::transferSlot(Inventory& to, int index, int quantity) {
    const Item* item = getItemAt(index);
    if (&to == this || !item || quantity <= 0 || item->quantity < quantity) return false;
    Item part = *item;
    part.quantity = quantity;
    if (!to.addItem(part)) return false;
    return removeItem(index, quantity);
}

std::vector<const Item*> Inventory::getItemsByCategory(const std::string& category) const {
    std::vector<const Item*> out;
    for (const auto& item : m_items)
        if (item.category == category) out.push_back(&item);
    return out;
}

bool Inventory::useItem(int index) {
    Item* item = getItemAt(index);
    if (!item || !item->usable) return false;
    return removeItem(index, 1);
}

bool Inventory::saveToFile(const std::string& filePath) const {
    try {
        nlohmann::json j;
        j["capacity"] = m_capacity;
        j["gold"] = m_gold;
        if (!m_currencies.empty()) j["currencies"] = m_currencies;
        nlohmann::json itemsArr = nlohmann::json::array();
        for (const auto& item : m_items) itemsArr.push_back(item.toJson());
        j["items"] = itemsArr;
        std::ofstream file(filePath);
        if (!file.is_open()) return false;
        file << j.dump(4);
        return true;
    } catch (...) { return false; }
}

bool Inventory::loadFromFile(const std::string& filePath) {
    if (!std::filesystem::exists(filePath)) return false;
    try {
        std::ifstream file(filePath);
        if (!file.is_open()) return false;
        nlohmann::json j;
        file >> j;
        // Tout lire d'abord : un fichier abime ne doit pas vider l'inventaire.
        const int capacity = j.value("capacity", 20);
        const int gold = j.value("gold", 0);
        std::map<std::string, long long> currencies;
        if (j.contains("currencies")) currencies = j["currencies"].get<std::map<std::string, long long>>();
        std::vector<Item> items;
        if (j.contains("items") && j["items"].is_array()) {
            for (const auto& itemJson : j["items"]) {
                items.push_back(Item::fromJson(itemJson));
            }
        }
        m_capacity = capacity;
        m_gold = gold;
        m_currencies = std::move(currencies);
        m_items = std::move(items);
        return true;
    } catch (...) { return false; }
}

// =========================================================
// EquipmentSystem
// =========================================================
EquipmentSystem::EquipmentSystem() {
    m_slots[EquipmentSlot::Head] = nullptr;
    m_slots[EquipmentSlot::Chest] = nullptr;
    m_slots[EquipmentSlot::Legs] = nullptr;
    m_slots[EquipmentSlot::Feet] = nullptr;
    m_slots[EquipmentSlot::Weapon] = nullptr;
    m_slots[EquipmentSlot::Shield] = nullptr;
    m_slots[EquipmentSlot::Accessory] = nullptr;
    m_slots[EquipmentSlot::Ring] = nullptr;
    m_slots[EquipmentSlot::Necklace] = nullptr;
}

bool EquipmentSystem::equip(const Item& item, Item* replaced) {
    if (!item.equippable) return false;
    std::unique_ptr<Item>* target = nullptr;
    if (!item.customSlot.empty()) {
        auto it = m_customSlots.find(item.customSlot);
        if (it == m_customSlots.end()) return false;
        target = &it->second;
    } else {
        if (item.slot == EquipmentSlot::None) return false;
        target = &m_slots[item.slot];
    }
    if (replaced && *target) *replaced = **target;   // avant : l'ancien objet disparaissait
    auto newItem = std::make_unique<Item>(item);
    newItem->quantity = 1;
    *target = std::move(newItem);
    return true;
}

bool EquipmentSystem::equipFromInventory(Inventory& inventory, int index) {
    const Item* p = inventory.getItemAt(index);
    if (!p || !p->equippable) return false;
    if (p->customSlot.empty() ? p->slot == EquipmentSlot::None : !hasSlot(p->customSlot)) return false;
    Item wanted = *p; wanted.quantity = 1;
    std::optional<Item> old;
    const Item* cur = wanted.customSlot.empty() ? getEquippedItem(wanted.slot) : getEquippedItem(wanted.customSlot);
    if (cur) old = *cur;
    if (!inventory.removeItem(index, 1)) return false;
    if (old && !inventory.addItem(*old)) { inventory.addItem(wanted); return false; }
    return equip(wanted);
}

bool EquipmentSystem::unequipToInventory(Inventory& inventory, EquipmentSlot slot) {
    const Item* cur = getEquippedItem(slot);
    if (!cur) return false;
    if (!inventory.addItem(*cur)) return false;
    return unequip(slot);
}

bool EquipmentSystem::unequip(EquipmentSlot slot) {
    auto it = m_slots.find(slot);
    if (it != m_slots.end() && it->second != nullptr) {
        it->second.reset();
        return true;
    }
    return false;
}

void EquipmentSystem::defineSlot(const std::string& name) {
    if (!name.empty()) m_customSlots.try_emplace(name);
}

Item* EquipmentSystem::getEquippedItem(const std::string& slot) {
    auto it = m_customSlots.find(slot);
    return it != m_customSlots.end() ? it->second.get() : nullptr;
}

bool EquipmentSystem::unequip(const std::string& slot) {
    auto it = m_customSlots.find(slot);
    if (it == m_customSlots.end() || !it->second) return false;
    it->second.reset();
    return true;
}

bool EquipmentSystem::unequipToInventory(Inventory& inventory, const std::string& slot) {
    const Item* cur = getEquippedItem(slot);
    if (!cur || !inventory.addItem(*cur)) return false;
    return unequip(slot);
}

void EquipmentSystem::forEachEquipped(const std::function<void(const std::string&, const Item&)>& fn) const {
    for (int s = static_cast<int>(EquipmentSlot::Head); s <= static_cast<int>(EquipmentSlot::Necklace); ++s) {
        auto it = m_slots.find(static_cast<EquipmentSlot>(s));
        if (it != m_slots.end() && it->second) fn(std::to_string(s), *it->second);
    }
    for (const auto& [name, item] : m_customSlots)
        if (item) fn(name, *item);
}

Item* EquipmentSystem::getEquippedItem(EquipmentSlot slot) {
    auto it = m_slots.find(slot);
    return (it != m_slots.end()) ? it->second.get() : nullptr;
}

bool EquipmentSystem::isEquipped(EquipmentSlot slot) const {
    auto it = m_slots.find(slot);
    return (it != m_slots.end() && it->second != nullptr);
}

nlohmann::json EquipmentSystem::toJson() const {
    nlohmann::json j = nlohmann::json::object();
    for (const auto& [slot, itemPtr] : m_slots) {
        if (itemPtr) {
            j[std::to_string(static_cast<int>(slot))] = itemPtr->toJson();
        }
    }
    for (const auto& [name, itemPtr] : m_customSlots)
        if (itemPtr) j["c:" + name] = itemPtr->toJson();
    return j;
}

void EquipmentSystem::fromJson(const nlohmann::json& j) {
    if (!j.is_object()) return;
    std::vector<std::pair<EquipmentSlot, Item>> loadedItems;
    std::vector<std::pair<std::string, Item>> loadedCustom;
    for (auto& [slotStr, itemJson] : j.items()) {
        if (slotStr.rfind("c:", 0) == 0) {
            Item loaded = Item::fromJson(itemJson);
            loaded.quantity = 1;
            loadedCustom.emplace_back(slotStr.substr(2), std::move(loaded));
            continue;
        }
        int slotInt = std::stoi(slotStr);
        auto slot = static_cast<EquipmentSlot>(slotInt);
        if (m_slots.find(slot) != m_slots.end()) {
            Item loaded = Item::fromJson(itemJson);
            loaded.quantity = 1;
            loadedItems.emplace_back(slot, std::move(loaded));
        }
    }
    // Rien n'a ete touche si une lecture a echoue.
    for (auto& [slot, itemPtr] : m_slots) itemPtr.reset();
    for (auto& [name, itemPtr] : m_customSlots) itemPtr.reset();
    for (auto& [name, item] : loadedCustom) m_customSlots[name] = std::make_unique<Item>(std::move(item));
    for (auto& [slot, item] : loadedItems) m_slots[slot] = std::make_unique<Item>(std::move(item));
}

bool EquipmentSystem::saveToFile(const std::string& filePath) const {
    try {
        std::ofstream file(filePath);
        if (!file.is_open()) return false;
        file << toJson().dump(4);
        return true;
    } catch (...) { return false; }
}

bool EquipmentSystem::loadFromFile(const std::string& filePath) {
    if (!std::filesystem::exists(filePath)) return false;
    try {
        std::ifstream file(filePath);
        if (!file.is_open()) return false;
        nlohmann::json j;
        file >> j;
        fromJson(j);
        return true;
    } catch (...) { return false; }
}

// =========================================================
// CraftSystem
// =========================================================
void CraftSystem::addRecipe(const Recipe& recipe) {
    m_recipes[recipe.id] = recipe;
}

const Recipe* CraftSystem::getRecipe(const std::string& recipeId) const {
    auto it = m_recipes.find(recipeId);
    return (it != m_recipes.end()) ? &it->second : nullptr;
}

bool CraftSystem::canCraft(const std::string& recipeId, const Inventory& inventory, int playerLevel) const {
    const Recipe* recipe = getRecipe(recipeId);
    if (!recipe) return false;
    if (playerLevel < recipe->requiredLevel) return false;
    if (recipe->resultId.empty() || recipe->resultCount <= 0) return false;
    for (const auto& [reqId, reqQty] : recipe->requirements) {
        if (reqId.empty() || reqQty <= 0 || !inventory.hasItem(reqId, reqQty)) return false;
    }
    return true;
}

bool CraftSystem::craft(const std::string& recipeId, Inventory& inventory, int playerLevel) {
    const Recipe* recipe = getRecipe(recipeId);
    if (!recipe || !canCraft(recipeId, inventory, playerLevel)) return false;

    for (const auto& [reqId, reqQty] : recipe->requirements) {
        inventory.removeItem(reqId, reqQty);
    }

    Item resultItem = Inventory::makeItem(recipe->resultId, recipe->resultCount);
    if (resultItem.name == resultItem.id && !recipe->name.empty()) resultItem.name = recipe->name;
    if (!inventory.addItem(resultItem)) {
        // Inventaire plein : rembourser les ingredients consommes
        for (const auto& [reqId, reqQty] : recipe->requirements) {
            inventory.addItem(reqId, reqQty);
        }
        return false;
    }
    return true;
}

void CraftSystem::createRecipe(const std::string& id, const std::string& name, const std::string& resultId, int resultCount) {
    Recipe recipe;
    recipe.id = id;
    recipe.name = name;
    recipe.resultId = resultId;
    recipe.resultCount = resultCount;
    addRecipe(recipe);
}

void CraftSystem::addRecipeRequirement(const std::string& recipeId, const std::string& itemId, int quantity) {
    Recipe* recipe = const_cast<Recipe*>(getRecipe(recipeId));
    if (recipe) recipe->requirements[itemId] = quantity;
}

void CraftSystem::setRecipeCraftTime(const std::string& recipeId, float seconds) {
    Recipe* recipe = const_cast<Recipe*>(getRecipe(recipeId));
    if (recipe) recipe->craftTime = seconds;
}

void CraftSystem::setRecipeRequiredLevel(const std::string& recipeId, int level) {
    Recipe* recipe = const_cast<Recipe*>(getRecipe(recipeId));
    if (recipe) recipe->requiredLevel = level;
}

void CraftSystem::setRecipeCategory(const std::string& recipeId, const std::string& category) {
    Recipe* recipe = const_cast<Recipe*>(getRecipe(recipeId));
    if (recipe) recipe->category = category;
}

void CraftSystem::setRecipeCraftSound(const std::string& recipeId, const std::string& soundId) {
    Recipe* recipe = const_cast<Recipe*>(getRecipe(recipeId));
    if (recipe) recipe->craftSound = soundId;
}

nlohmann::json Recipe::toJson() const {
    nlohmann::json j;
    j["id"] = id;
    j["name"] = name;
    j["resultId"] = resultId;
    j["resultCount"] = resultCount;
    j["requirements"] = requirements;
    j["craftTime"] = craftTime;
    j["requiredLevel"] = requiredLevel;
    j["category"] = category;
    j["craftSound"] = craftSound;
    return j;
}

Recipe Recipe::fromJson(const nlohmann::json& j) {
    Recipe r;
    r.id = j.value("id", "");
    r.name = j.value("name", "");
    r.resultId = j.value("resultId", "");
    r.resultCount = j.value("resultCount", 1);
    if (j.contains("requirements") && j["requirements"].is_object()) {
        for (auto& [k, v] : j["requirements"].items()) {
            r.requirements[k] = v.get<int>();
        }
    }
    r.craftTime = j.value("craftTime", 0.f);
    r.requiredLevel = j.value("requiredLevel", 0);
    r.category = j.value("category", "");
    r.craftSound = j.value("craftSound", "");
    return r;
}

nlohmann::json CraftSystem::toJson() const {
    nlohmann::json arr = nlohmann::json::array();
    for (const auto& [id, recipe] : m_recipes) {
        arr.push_back(recipe.toJson());
    }
    return arr;
}

void CraftSystem::fromJson(const nlohmann::json& j) {
    if (!j.is_array()) return;
    std::unordered_map<std::string, Recipe> recipes;
    for (const auto& rj : j) {
        Recipe r = Recipe::fromJson(rj);
        if (!r.id.empty()) recipes[r.id] = std::move(r);
    }
    m_recipes = std::move(recipes);
}

bool CraftSystem::saveToFile(const std::string& filePath) const {
    try {
        std::ofstream file(filePath);
        if (!file.is_open()) return false;
        file << toJson().dump(4);
        return true;
    } catch (...) { return false; }
}

bool CraftSystem::loadFromFile(const std::string& filePath) {
    if (!std::filesystem::exists(filePath)) return false;
    try {
        std::ifstream file(filePath);
        if (!file.is_open()) return false;
        nlohmann::json j;
        file >> j;
        fromJson(j);
        return true;
    } catch (...) { return false; }
}

// =========================================================
// InventoryView
// =========================================================
static sf::Font& getDummyFont() {
    static sf::Font font;
    return font;
}

static sf::Texture& getDummyTexture() {
    static sf::Texture texture;
    static bool init = false;
    if (!init) {
        (void)texture.resize({1, 1});
        init = true;
    }
    return texture;
}

InventoryView::InventoryView() {
    m_mainPanel = tgui::Panel::create();
    m_slotsPanel = tgui::Panel::create();
    m_detailPanel = tgui::Panel::create();

    m_titleLabel = tgui::Label::create("INVENTAIRE");
    m_goldLabel = tgui::Label::create("Or: 0");
    m_itemNameLabel = tgui::Label::create();
    m_itemDescLabel = tgui::Label::create();
    m_itemStatsLabel = tgui::Label::create();

    m_mainPanel->setVisible(false);
}

void InventoryView::initTguiSubWidgets(tgui::Container::Ptr targetContainer) {
    if (!targetContainer) return;
    targetContainer->add(m_mainPanel);
    m_mainPanel->add(m_slotsPanel);
    m_mainPanel->add(m_detailPanel);
    m_mainPanel->add(m_titleLabel);
    m_mainPanel->add(m_goldLabel);
    m_detailPanel->add(m_itemNameLabel);
    m_detailPanel->add(m_itemDescLabel);
    m_detailPanel->add(m_itemStatsLabel);
    updateLayout();
}

void InventoryView::setPosition(const sf::Vector2f& pos) {
    m_position = pos;
    if (m_mainPanel) m_mainPanel->setPosition({pos.x, pos.y});
}

void InventoryView::setSize(const sf::Vector2f& size) {
    m_size = size;
    if (m_mainPanel) {
        m_mainPanel->setSize({size.x, size.y});
        updateLayout();
    }
}

void InventoryView::updateLayout() {
    if (!m_mainPanel) return;
    m_mainPanel->setSize({m_size.x, m_size.y});
    m_mainPanel->getRenderer()->setBackgroundColor({30, 30, 45, 240});

    m_titleLabel->setPosition(20, 20);
    m_titleLabel->setTextSize(24);
    m_titleLabel->getRenderer()->setTextColor(tgui::Color::White);

    m_goldLabel->setPosition(m_size.x - 150, 25);
    m_goldLabel->setTextSize(18);
    m_goldLabel->getRenderer()->setTextColor(tgui::Color::Yellow);

    float slotsWidth = m_showDetails ? m_size.x * 0.6f : m_size.x - 40.f;
    m_slotsPanel->setPosition(20, 70);
    m_slotsPanel->setSize({slotsWidth, m_size.y - 90.f});
    m_slotsPanel->getRenderer()->setBackgroundColor({20, 20, 30, 150});

    if (m_showDetails) {
        m_detailPanel->setVisible(true);
        m_detailPanel->setPosition(m_size.x * 0.62f, 70);
        m_detailPanel->setSize({m_size.x * 0.35f, m_size.y - 90.f});
        m_detailPanel->getRenderer()->setBackgroundColor({40, 40, 55, 180});
        m_itemNameLabel->setPosition(15, 15);
        m_itemNameLabel->setTextSize(20);
        m_itemDescLabel->setPosition(15, 55);
        m_itemDescLabel->setTextSize(14);
        m_itemDescLabel->setSize({m_size.x * 0.32f, 100});
        m_itemStatsLabel->setPosition(15, 170);
        m_itemStatsLabel->setTextSize(14);
    } else {
        m_detailPanel->setVisible(false);
    }
}

void InventoryView::show() {
    m_visible = true;
    if (m_mainPanel) m_mainPanel->setVisible(true);
    refresh();
}

void InventoryView::hide() {
    m_visible = false;
    if (m_mainPanel) m_mainPanel->setVisible(false);
}

void InventoryView::toggle() {
    if (m_visible) hide();
    else show();
}

void InventoryView::refresh() {
    if (!m_inventory || !m_slotsPanel) return;
    m_goldLabel->setText("Or: " + std::to_string(m_inventory->getGold()));

    for (auto& btn : m_slotButtons) m_slotsPanel->remove(btn);
    m_slotButtons.clear();

    size_t count = m_inventory->size();
    for (size_t i = 0; i < count; ++i) {
        Item* item = m_inventory->getItemAt(i);
        if (!item) continue;
        auto btn = tgui::Button::create();
        btn->setSize(m_slotSize, m_slotSize);
        int row = (int)i / m_slotsPerRow;
        int col = (int)i % m_slotsPerRow;
        btn->setPosition(col * (m_slotSize + m_slotSpacing) + m_slotSpacing,
                         row * (m_slotSize + m_slotSpacing) + m_slotSpacing);
        if (item->quantity > 1) {
            btn->setText(std::to_string(item->quantity));
            btn->setTextSize(12);
        }
        sf::Texture* tex = getItemTexture(*item);
        if (tex && tex->getSize().x > 1) {
            const sf::Image image = tex->copyToImage();
            tgui::Texture itemTexture;
            itemTexture.loadFromPixelData(tex->getSize(), image.getPixelsPtr());
            btn->getRenderer()->setTexture(itemTexture);
        }
        sf::Color border = getRarityColor(item->rarity);
        btn->getRenderer()->setBorderColor({border.r, border.g, border.b, border.a});
        btn->getRenderer()->setBorders(2);
        int index = (int)i;
        btn->onClick([this, index]() { selectIndex(index); });
        m_slotsPanel->add(btn);
        m_slotButtons.push_back(btn);
    }

    if (m_selectedIndex >= 0 && m_selectedIndex < (int)count) {
        if (auto* sel = m_inventory->getItemAt(m_selectedIndex))
            updateItemDetails(*sel);
    } else {
        m_itemNameLabel->setText("Aucun objet sélectionné");
        m_itemDescLabel->setText("");
        m_itemStatsLabel->setText("");
    }
}

void InventoryView::selectIndex(int index) {
    if (!m_inventory || index < 0 || index >= (int)m_inventory->size()) return;
    m_selectedIndex = index;
    if (index < (int)m_slotButtons.size() && m_slotButtons[index])
        m_slotButtons[index]->setFocused(true);

    Item* item = m_inventory->getItemAt(m_selectedIndex);
    if (item) {
        updateItemDetails(*item);
        if (m_onItemSelected) m_onItemSelected(*item);
    }
}

void InventoryView::selectNext() {
    if (!m_inventory || m_inventory->size() == 0) return;
    int next = (m_selectedIndex + 1 < (int)m_inventory->size()) ? m_selectedIndex + 1 : 0;
    selectIndex(next);
}

void InventoryView::selectPrevious() {
    if (!m_inventory || m_inventory->size() == 0) return;
    int prev = (m_selectedIndex - 1 >= 0) ? m_selectedIndex - 1 : (int)m_inventory->size() - 1;
    selectIndex(prev);
}

void InventoryView::updateItemDetails(const Item& item) {
    m_itemNameLabel->setText(item.name);
    sf::Color c = getRarityColor(item.rarity);
    m_itemNameLabel->getRenderer()->setTextColor({c.r, c.g, c.b, c.a});
    m_itemDescLabel->setText(item.description);
    std::string stats = "Type: " + getRarityName(item.rarity) + "\nValeur: " + std::to_string(item.value) + " Or";
    m_itemStatsLabel->setText(stats);
}

void InventoryView::useSelected() {
    if (!m_inventory || m_selectedIndex < 0) return;
    Item* item = m_inventory->getItemAt(m_selectedIndex);
    if (item && item->usable) {
        Item usedCopy = *item;
        if (m_inventory->useItem(m_selectedIndex)) {
            if (m_onItemUsed) m_onItemUsed(usedCopy);
            playSound("use_item");
            refresh();
            if (m_inventory->size() == 0) {
                m_selectedIndex = -1;
            } else if (m_selectedIndex >= (int)m_inventory->size()) {
                m_selectedIndex = (int)m_inventory->size() - 1;
                selectIndex(m_selectedIndex);
            } else {
                selectIndex(m_selectedIndex);
            }
        }
    }
}

void InventoryView::equipSelected() {
    if (!m_inventory || !m_equipment || m_selectedIndex < 0) return;
    Item* item = m_inventory->getItemAt(m_selectedIndex);
    if (!item) return;
    Item copy = *item;
    copy.quantity = 1;
    if (m_equipment->equipFromInventory(*m_inventory, m_selectedIndex)) {
        if (m_onItemEquipped) m_onItemEquipped(copy);
        playSound("equip_item");
        if (m_selectedIndex >= static_cast<int>(m_inventory->size())) {
            m_selectedIndex = static_cast<int>(m_inventory->size()) - 1;
        }
        refresh();
    }
}

void InventoryView::dropSelected(int quantity) {
    if (!m_inventory || m_selectedIndex < 0) return;
    Item* item = m_inventory->getItemAt(m_selectedIndex);
    if (!item || !item->droppable) return;
    if (m_inventory->removeItem(m_selectedIndex, quantity)) {
        playSound("drop_item");
        if (m_selectedIndex >= (int)m_inventory->size()) {
            m_selectedIndex = static_cast<int>(m_inventory->size()) - 1;
        }
        refresh();
    }
}

void InventoryView::update(float dt) {
    // TGUI gère tout
}

sf::Color InventoryView::getRarityColor(ItemRarity rarity) const {
    switch (rarity) {
        case ItemRarity::Common:    return sf::Color(200,200,200);
        case ItemRarity::Uncommon:  return sf::Color(30,255,0);
        case ItemRarity::Rare:      return sf::Color(0,112,221);
        case ItemRarity::Epic:      return sf::Color(163,53,238);
        case ItemRarity::Legendary: return sf::Color(255,128,0);
        case ItemRarity::Mythic:    return sf::Color(230,204,128);
        default: return sf::Color::White;
    }
}

std::string InventoryView::getRarityName(ItemRarity rarity) const {
    switch (rarity) {
        case ItemRarity::Common:    return "Commun";
        case ItemRarity::Uncommon:  return "Peu Commun";
        case ItemRarity::Rare:      return "Rare";
        case ItemRarity::Epic:      return "Épique";
        case ItemRarity::Legendary: return "Légendaire";
        case ItemRarity::Mythic:    return "Mythique";
        default: return "Inconnu";
    }
}

sf::Texture* InventoryView::getItemTexture(const Item& item) {
    if (!m_resourceManager || item.textureId.empty()) return &getDummyTexture();
    if (!m_resourceManager->hasTexture(item.textureId)) return &getDummyTexture();
    return &m_resourceManager->getTexture(item.textureId);
}

void InventoryView::playSound(const std::string& soundId, float volume) {
    if (m_audio && !soundId.empty()) m_audio->playSFX(soundId, volume);
}

} // namespace Inventory
} // namespace win