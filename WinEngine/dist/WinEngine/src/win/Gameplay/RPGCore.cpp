// win/Gameplay/RPGCore.cpp
#include "win/Gameplay/RPGCore.hpp"
#include "win/Entity/Entity.hpp"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <limits>

namespace win {
namespace RPG {

namespace {
const char* const kHealth = "health";

float clampf(float v, float lo, float hi) { return std::max(lo, std::min(hi, v)); }

bool endsWith(const std::string& s, const std::string& suffix) {
    return s.size() >= suffix.size() && s.compare(s.size() - suffix.size(), suffix.size(), suffix) == 0;
}

bool readJsonFile(const std::string& path, nlohmann::json& out) {
    std::ifstream f(path);
    if (!f.is_open()) return false;
    try {
        f >> out;
    } catch (...) {
        return false;
    }
    return true;
}

const char* modTypeName(ModType t) {
    switch (t) {
        case ModType::Flat: return "flat";
        case ModType::PercentAdd: return "percentAdd";
        case ModType::PercentMult: return "percentMult";
        case ModType::Override: return "override";
    }
    return "flat";
}

ModType modTypeFromJson(const nlohmann::json& v) {
    if (v.is_number()) return static_cast<ModType>(std::clamp(v.get<int>(), 0, 3));
    std::string s = v.is_string() ? v.get<std::string>() : "flat";
    if (s == "percentAdd" || s == "percent") return ModType::PercentAdd;
    if (s == "percentMult" || s == "mult") return ModType::PercentMult;
    if (s == "override") return ModType::Override;
    return ModType::Flat;
}

// Accepte un tableau ou un objet {"<key>": [...]}
const nlohmann::json* arrayOf(const nlohmann::json& j, const char* key) {
    if (j.is_array()) return &j;
    if (j.is_object() && j.contains(key) && j[key].is_array()) return &j[key];
    return nullptr;
}
}  // namespace

// =========================================================
// Modifier / LevelCurve
// =========================================================
nlohmann::json Modifier::toJson() const {
    nlohmann::json j;
    j["id"] = id;
    j["stat"] = stat;
    j["type"] = modTypeName(type);
    j["value"] = value;
    j["source"] = source;
    j["duration"] = duration;
    j["remaining"] = remaining;
    j["priority"] = priority;
    return j;
}

Modifier Modifier::fromJson(const nlohmann::json& j) {
    Modifier m;
    m.id = j.value("id", "");
    m.stat = j.value("stat", "");
    if (j.contains("type")) m.type = modTypeFromJson(j["type"]);
    m.value = j.value("value", 0.f);
    m.source = j.value("source", "");
    m.duration = j.value("duration", -1.f);
    m.remaining = j.value("remaining", m.duration);
    m.priority = j.value("priority", 0);
    return m;
}

long long LevelCurve::xpForNext(int level) const {
    if (level < 1) level = 1;
    long long v = std::llround(baseXP * std::pow((double)level, (double)exponent));
    return std::max<long long>(1, v);
}

// =========================================================
// StatSheet
// =========================================================
float StatSheet::compute(const StatData& s, const std::string& name) const {
    float flat = 0.f, add = 0.f, mult = 1.f;
    bool hasOverride = false;
    int overridePrio = std::numeric_limits<int>::min();
    float overrideValue = 0.f;
    for (const auto& m : m_mods) {
        if (m.stat != name) continue;
        switch (m.type) {
            case ModType::Flat: flat += m.value; break;
            case ModType::PercentAdd: add += m.value; break;
            case ModType::PercentMult: mult *= (1.f + m.value); break;
            case ModType::Override:
                if (!hasOverride || m.priority >= overridePrio) {
                    hasOverride = true;
                    overridePrio = m.priority;
                    overrideValue = m.value;
                }
                break;
        }
    }
    float value = hasOverride ? overrideValue : (s.base + flat) * (1.f + add) * mult;
    return clampf(value, s.minValue, s.maxValue);
}

void StatSheet::markDirty(const std::string& stat) {
    auto it = m_stats.find(stat);
    if (it != m_stats.end()) it->second.dirty = true;
    // une ressource dont le maximum vient d'apparaitre (startFull) se remplit
    for (auto& [name, r] : m_resources) {
        if (r.current < 0.f && get(r.maxStat) > 0.f) r.current = get(r.maxStat);   // current < 0 : "a remplir"
    }
    clampResources();
}

void StatSheet::clampResources() {
    for (auto& [name, r] : m_resources) {
        if (r.current < 0.f) continue;   // en attente de remplissage
        float mx = std::max(0.f, get(r.maxStat));
        if (r.current > mx) r.current = mx;
    }
}

float StatSheet::get(const std::string& stat) const {
    auto it = m_stats.find(stat);
    if (it == m_stats.end()) return 0.f;
    if (it->second.dirty) {
        it->second.cached = compute(it->second, stat);
        it->second.dirty = false;
    }
    return it->second.cached;
}

float StatSheet::getBase(const std::string& stat) const {
    auto it = m_stats.find(stat);
    return it == m_stats.end() ? 0.f : it->second.base;
}

void StatSheet::setBase(const std::string& stat, float value) {
    float before = get(stat);
    m_stats[stat].base = value;
    markDirty(stat);
    float after = get(stat);
    if (m_onStatChanged && before != after) m_onStatChanged(stat, before, after);
}

void StatSheet::setLimits(const std::string& stat, float minValue, float maxValue) {
    float before = get(stat);
    auto& s = m_stats[stat];
    s.minValue = minValue;
    s.maxValue = maxValue;
    markDirty(stat);
    float after = get(stat);
    if (m_onStatChanged && before != after) m_onStatChanged(stat, before, after);
}

std::string StatSheet::addModifier(Modifier mod) {
    if (mod.id.empty()) mod.id = "mod#" + std::to_string(m_nextModId++);
    else removeModifier(mod.id);   // meme id = remplacement
    float before = get(mod.stat);
    m_stats[mod.stat];   // la statistique existe des qu'un modificateur la vise
    mod.remaining = mod.duration > 0.f ? mod.duration : -1.f;
    std::string id = mod.id;
    std::string stat = mod.stat;
    m_mods.push_back(std::move(mod));
    markDirty(stat);
    float after = get(stat);
    if (m_onStatChanged && before != after) m_onStatChanged(stat, before, after);
    return id;
}

std::string StatSheet::addModifier(const std::string& stat, ModType type, float value, const std::string& source,
                                   float duration, int priority) {
    Modifier m;
    m.stat = stat;
    m.type = type;
    m.value = value;
    m.source = source;
    m.duration = duration;
    m.priority = priority;
    return addModifier(std::move(m));
}

bool StatSheet::removeModifier(const std::string& id) {
    for (auto it = m_mods.begin(); it != m_mods.end(); ++it) {
        if (it->id == id) {
            std::string stat = it->stat;
            float before = get(stat);
            m_mods.erase(it);
            markDirty(stat);
            float after = get(stat);
            if (m_onStatChanged && before != after) m_onStatChanged(stat, before, after);
            return true;
        }
    }
    return false;
}

int StatSheet::removeModifiersFromSource(const std::string& source) {
    std::vector<std::string> ids;
    for (const auto& m : m_mods)
        if (m.source == source) ids.push_back(m.id);
    for (const auto& id : ids) removeModifier(id);
    return (int)ids.size();
}

int StatSheet::removeModifiersWithPrefix(const std::string& prefix) {
    std::vector<std::string> ids;
    for (const auto& m : m_mods)
        if (m.source.compare(0, prefix.size(), prefix) == 0) ids.push_back(m.id);
    for (const auto& id : ids) removeModifier(id);
    return (int)ids.size();
}

void StatSheet::defineResource(const std::string& name, const std::string& maxStat, const std::string& regenStat,
                               bool startFull) {
    Resource r;
    r.maxStat = maxStat;
    r.regenStat = regenStat;
    r.current = startFull ? -1.f : 0.f;   // -1 : sera rempli des que le maximum est connu
    m_resources[name] = r;
    m_stats[maxStat];
    markDirty(maxStat);
}

float StatSheet::getResource(const std::string& name) const {
    auto it = m_resources.find(name);
    if (it == m_resources.end()) return 0.f;
    return std::max(0.f, it->second.current);
}

float StatSheet::getResourceMax(const std::string& name) const {
    auto it = m_resources.find(name);
    return it == m_resources.end() ? 0.f : std::max(0.f, get(it->second.maxStat));
}

float StatSheet::getResourceRatio(const std::string& name) const {
    float mx = getResourceMax(name);
    return mx > 0.f ? getResource(name) / mx : 0.f;
}

void StatSheet::setResourceInternal(const std::string& name, float value) {
    auto it = m_resources.find(name);
    if (it == m_resources.end()) return;
    float mx = std::max(0.f, get(it->second.maxStat));
    float oldV = std::max(0.f, it->second.current);
    float newV = clampf(value, 0.f, mx);
    it->second.current = newV;
    if (newV != oldV) {
        if (m_onResourceChanged) m_onResourceChanged(name, oldV, newV);
        if (oldV > 0.f && newV <= 0.f && m_onResourceDepleted) m_onResourceDepleted(name);
    }
}

void StatSheet::setResource(const std::string& name, float value) { setResourceInternal(name, value); }

float StatSheet::modifyResource(const std::string& name, float delta) {
    if (!hasResource(name)) return 0.f;
    float before = getResource(name);
    setResourceInternal(name, before + delta);
    return getResource(name) - before;
}

bool StatSheet::spendResource(const std::string& name, float amount) {
    if (amount <= 0.f) return true;
    if (getResource(name) + 1e-4f < amount) return false;
    modifyResource(name, -amount);
    return true;
}

void StatSheet::fillResource(const std::string& name) {
    if (hasResource(name)) setResourceInternal(name, getResourceMax(name));
}

long long StatSheet::getXPToNext() const { return m_curve.xpForNext(m_level); }

int StatSheet::addXP(long long amount) {
    if (amount <= 0 || m_level >= m_curve.maxLevel) return 0;
    m_xp += amount;
    int gained = 0;
    while (m_level < m_curve.maxLevel && m_xp >= m_curve.xpForNext(m_level)) {
        m_xp -= m_curve.xpForNext(m_level);
        ++m_level;
        ++gained;
        for (const auto& [stat, gain] : m_growth) addBase(stat, gain);
        if (m_fillOnLevelUp)
            for (auto& [name, r] : m_resources) fillResource(name);
        if (m_onLevelUp) m_onLevelUp(m_level);
    }
    if (m_level >= m_curve.maxLevel) m_xp = 0;
    return gained;
}

void StatSheet::setLevel(int level) { m_level = std::clamp(level, 1, std::max(1, m_curve.maxLevel)); }

void StatSheet::addResourceRule(ResourceRule rule) {
    if (!rule.id.empty()) removeResourceRule(rule.id);
    m_rules.push_back(std::move(rule));
}

bool StatSheet::removeResourceRule(const std::string& id) {
    const auto before = m_rules.size();
    m_rules.erase(std::remove_if(m_rules.begin(), m_rules.end(),
                  [&](const ResourceRule& r) { return r.id == id; }), m_rules.end());
    return m_rules.size() != before;
}

void StatSheet::update(float dt) {
    if (dt <= 0.f) return;

    // modificateurs temporises
    std::vector<std::string> expired;
    for (auto& m : m_mods) {
        if (m.remaining > 0.f) {
            m.remaining -= dt;
            if (m.remaining <= 0.f) expired.push_back(m.id);
        }
    }
    for (const auto& id : expired) removeModifier(id);

    // regeneration (pas pour une ressource "health" a zero : un mort ne se soigne pas tout seul)
    std::vector<std::pair<std::string, float>> regens;
    for (const auto& [name, r] : m_resources) {
        if (r.regenStat.empty()) continue;
        float rate = get(r.regenStat);
        if (rate == 0.f) continue;
        if (name == kHealth && r.current <= 0.f) continue;
        regens.emplace_back(name, rate * dt);
    }
    // regles conditionnelles : toutes evaluees avant d'appliquer (resultat independant de l'ordre)
    for (const auto& rule : m_rules) {
        auto it = m_resources.find(rule.resource);
        if (it == m_resources.end() || rule.perSecond == 0.f) continue;
        if (rule.when != ResourceRule::When::Always) {
            if (!hasResource(rule.watched)) continue;
            const float r = getResourceRatio(rule.watched);
            if (rule.when == ResourceRule::When::Below ? r > rule.ratio : r < rule.ratio) continue;
        }
        if (rule.condition && !rule.condition()) continue;
        if (rule.resource == kHealth && rule.perSecond > 0.f && it->second.current <= 0.f) continue;
        regens.emplace_back(rule.resource, rule.perSecond * dt);
    }
    for (const auto& [name, amount] : regens) modifyResource(name, amount);
}

void StatSheet::applyEquipment(Inventory::EquipmentSystem& equipment) {
    removeModifiersWithPrefix("equip:");
    equipment.forEachEquipped([this](const std::string& slot, const Inventory::Item& item) {
        const std::string source = "equip:" + slot;
        for (const auto& [key, value] : item.attributes) {
            Modifier m;
            m.source = source;
            if (endsWith(key, "%")) {
                m.stat = key.substr(0, key.size() - 1);
                m.type = ModType::PercentAdd;
            } else {
                m.stat = key;
                m.type = ModType::Flat;
            }
            m.value = value;
            m.id = source + ":" + key;
            addModifier(std::move(m));
        }
    });
}

void StatSheet::syncToEntity(Entity& entity) const {
    if (auto* h = entity.getComponent<HealthComponent>()) {
        if (has(Stat::MaxHealth)) h->maxHealth = get(Stat::MaxHealth);
        if (hasResource(kHealth)) h->health = getResource(kHealth);
    }
    if (auto* m = entity.getComponent<ManaComponent>()) {
        if (has(Stat::MaxMana)) m->maxMana = get(Stat::MaxMana);
        if (hasResource("mana")) m->mana = getResource("mana");
        if (has(Stat::ManaRegen)) m->regenRate = get(Stat::ManaRegen);
    }
    if (auto* c = entity.getComponent<CombatComponent>()) {
        if (has(Stat::Damage)) c->damage = get(Stat::Damage);
        if (has(Stat::Defense)) c->defense = get(Stat::Defense);
        if (has(Stat::CritChance)) c->criticalChance = get(Stat::CritChance);
        if (has(Stat::CritDamage)) c->criticalDamage = get(Stat::CritDamage);
        if (has(Stat::AttackSpeed)) c->attackSpeed = get(Stat::AttackSpeed);
    }
    if (auto* x = entity.getComponent<ExperienceComponent>()) {
        x->level = m_level;
        x->exp = (int)m_xp;
        x->expNeeded = (int)m_curve.xpForNext(m_level);
    }
}

void StatSheet::syncFromEntity(const Entity& entity) {
    if (const auto* h = entity.getComponent<HealthComponent>()) {
        setBase(Stat::MaxHealth, h->maxHealth);
        if (!hasResource(kHealth)) defineResource(kHealth, Stat::MaxHealth, Stat::HealthRegen, false);
        setResource(kHealth, h->health);
    }
    if (const auto* m = entity.getComponent<ManaComponent>()) {
        setBase(Stat::MaxMana, m->maxMana);
        setBase(Stat::ManaRegen, m->regenRate);
        if (!hasResource("mana")) defineResource("mana", Stat::MaxMana, Stat::ManaRegen, false);
        setResource("mana", m->mana);
    }
    if (const auto* c = entity.getComponent<CombatComponent>()) {
        setBase(Stat::Damage, c->damage);
        setBase(Stat::Defense, c->defense);
        setBase(Stat::CritChance, c->criticalChance);
        setBase(Stat::CritDamage, c->criticalDamage);
        setBase(Stat::AttackSpeed, c->attackSpeed);
    }
    if (const auto* x = entity.getComponent<ExperienceComponent>()) {
        setLevel(x->level);
        m_xp = x->exp;
    }
}

nlohmann::json StatSheet::toJson() const {
    nlohmann::json j;
    j["base"] = nlohmann::json::object();
    for (const auto& [name, s] : m_stats) j["base"][name] = s.base;
    j["modifiers"] = nlohmann::json::array();
    for (const auto& m : m_mods)
        if (m.source.rfind("status:", 0) != 0) j["modifiers"].push_back(m.toJson());   // cf. StatusEffects::toJson
    j["resources"] = nlohmann::json::object();
    for (const auto& [name, r] : m_resources) {
        j["resources"][name] = {{"maxStat", r.maxStat}, {"regenStat", r.regenStat}, {"current", std::max(0.f, r.current)},
                                {"full", r.current < 0.f}};
    }
    j["level"] = m_level;
    j["xp"] = m_xp;
    return j;
}

void StatSheet::fromJson(const nlohmann::json& j) {
    if (!j.is_object()) return;
    if (j.contains("base") && j["base"].is_object()) {
        for (auto& [name, v] : j["base"].items()) {
            if (v.is_number()) setBase(name, v.get<float>());
        }
    }
    // Les modificateurs des statuts actifs appartiennent a StatusEffects : on les garde.
    m_mods.erase(std::remove_if(m_mods.begin(), m_mods.end(),
                 [](const Modifier& m) { return m.source.rfind("status:", 0) != 0; }), m_mods.end());
    for (auto& [name, s] : m_stats) s.dirty = true;
    if (j.contains("modifiers") && j["modifiers"].is_array()) {
        for (const auto& mj : j["modifiers"]) {
            Modifier m = Modifier::fromJson(mj);
            if (m.stat.empty() || m.source.rfind("status:", 0) == 0) continue;   // anciennes sauvegardes
            float remaining = m.remaining;
            std::string id = addModifier(m);
            for (auto& mm : m_mods)
                if (mm.id == id) mm.remaining = remaining;
        }
    }
    if (j.contains("resources") && j["resources"].is_object()) {
        for (auto& [name, rj] : j["resources"].items()) {
            defineResource(name, rj.value("maxStat", ""), rj.value("regenStat", ""), rj.value("full", false));
            if (!rj.value("full", false)) setResource(name, rj.value("current", 0.f));
        }
    }
    m_level = std::max(1, j.value("level", 1));
    m_xp = j.value("xp", 0LL);
}

// =========================================================
// Status effects
// =========================================================
nlohmann::json StatusEffectDef::toJson() const {
    nlohmann::json j;
    j["id"] = id;
    j["name"] = name;
    j["description"] = description;
    j["duration"] = duration;
    j["maxStacks"] = maxStacks;
    j["stackMode"] = static_cast<int>(stackMode);
    j["tickInterval"] = tickInterval;
    j["tickAmount"] = tickAmount;
    j["tickResource"] = tickResource;
    j["tags"] = tags;
    j["flags"] = flags;
    j["positive"] = positive;
    j["dispellable"] = dispellable;
    j["modifiers"] = nlohmann::json::array();
    for (const auto& m : modifiers)
        j["modifiers"].push_back({{"stat", m.stat}, {"type", modTypeName(m.type)}, {"value", m.valuePerStack}});
    return j;
}

StatusEffectDef StatusEffectDef::fromJson(const nlohmann::json& j) {
    StatusEffectDef d;
    d.id = j.value("id", "");
    d.name = j.value("name", d.id);
    d.description = j.value("description", "");
    d.duration = j.value("duration", 5.f);
    d.maxStacks = std::max(1, j.value("maxStacks", 1));
    if (j.contains("stackMode")) {
        if (j["stackMode"].is_number()) {
            d.stackMode = static_cast<StackMode>(std::clamp(j["stackMode"].get<int>(), 0, 3));
        } else {
            std::string s = j["stackMode"].get<std::string>();
            if (s == "add" || s == "addDuration") d.stackMode = StackMode::AddDuration;
            else if (s == "stack") d.stackMode = StackMode::Stack;
            else if (s == "ignore") d.stackMode = StackMode::Ignore;
            else d.stackMode = StackMode::RefreshDuration;
        }
    }
    d.tickInterval = j.value("tickInterval", 0.f);
    d.tickAmount = j.value("tickAmount", 0.f);
    d.tickResource = j.value("tickResource", "health");
    if (j.contains("tags")) d.tags = j["tags"].get<std::vector<std::string>>();
    if (j.contains("flags")) d.flags = j["flags"].get<std::vector<std::string>>();
    d.positive = j.value("positive", false);
    d.dispellable = j.value("dispellable", true);
    if (j.contains("modifiers") && j["modifiers"].is_array()) {
        for (const auto& mj : j["modifiers"]) {
            StatModDef m;
            m.stat = mj.value("stat", "");
            if (mj.contains("type")) m.type = modTypeFromJson(mj["type"]);
            m.valuePerStack = mj.value("value", mj.value("valuePerStack", 0.f));
            if (!m.stat.empty()) d.modifiers.push_back(m);
        }
    }
    return d;
}

const StatusEffectDef* StatusEffectLibrary::get(const std::string& id) const {
    auto it = m_defs.find(id);
    return it == m_defs.end() ? nullptr : &it->second;
}

bool StatusEffectLibrary::loadFromJson(const nlohmann::json& j) {
    const nlohmann::json* arr = arrayOf(j, "effects");
    if (!arr) return false;
    try {
        for (const auto& e : *arr) {
            StatusEffectDef d = StatusEffectDef::fromJson(e);
            if (!d.id.empty()) add(d);
        }
    } catch (...) {
        return false;
    }
    return true;
}

bool StatusEffectLibrary::loadFromFile(const std::string& path) {
    nlohmann::json j;
    return readJsonFile(path, j) && loadFromJson(j);
}

bool StatusEffects::isImmune(const StatusEffectDef& def) const {
    if (m_immunities.count(def.id)) return true;
    for (const auto& t : def.tags)
        if (m_immunities.count(t)) return true;
    return false;
}

void StatusEffects::rebuildModifiers(const Instance& inst, const StatusEffectDef& def) {
    const std::string source = "status:" + def.id;
    m_sheet->removeModifiersFromSource(source);
    for (const auto& md : def.modifiers) {
        float value = md.valuePerStack * inst.stacks;
        if (md.type == ModType::PercentMult) value = std::pow(1.f + md.valuePerStack, (float)inst.stacks) - 1.f;
        m_sheet->addModifier(md.stat, md.type, value, source);
    }
}

void StatusEffects::removeAt(size_t index, bool expired) {
    if (index >= m_active.size()) return;
    std::string id = m_active[index].defId;
    m_active.erase(m_active.begin() + index);
    m_sheet->removeModifiersFromSource("status:" + id);
    const StatusEffectDef* def = m_lib->get(id);
    if (expired && def && m_onExpired) m_onExpired(*def);
}

nlohmann::json StatusEffects::toJson() const {
    nlohmann::json j;
    j["effects"] = nlohmann::json::array();
    for (const auto& i : m_active)
        j["effects"].push_back({{"id", i.defId}, {"stacks", i.stacks}, {"remaining", i.remaining},
                                {"tickTimer", i.tickTimer}, {"source", i.sourceId}});
    // Valeurs courantes (PV, mana...) : la StatSheet les plafonne tant qu'un bonus de maximum manque.
    j["resources"] = nlohmann::json::object();
    const auto sheet = m_sheet->toJson();
    for (const auto& [name, r] : sheet["resources"].items()) j["resources"][name] = m_sheet->getResource(name);
    return j;
}

void StatusEffects::fromJson(const nlohmann::json& j) {
    if (!j.is_object() || !j.contains("effects") || !j["effects"].is_array()) return;
    // Tout lire avant de toucher a l'etat courant.
    std::vector<Instance> loaded;
    std::vector<std::pair<std::string, float>> resources;
    try {
        for (const auto& e : j["effects"]) {
            Instance i;
            i.defId = e.value("id", "");
            const StatusEffectDef* def = m_lib->get(i.defId);
            if (!def) continue;
            i.stacks = std::clamp(e.value("stacks", 1), 1, std::max(1, def->maxStacks));
            i.remaining = e.value("remaining", -1.f);
            i.tickTimer = e.value("tickTimer", 0.f);
            i.sourceId = e.value("source", "");
            loaded.push_back(i);
        }
        if (j.contains("resources") && j["resources"].is_object())
            for (const auto& [name, v] : j["resources"].items()) resources.emplace_back(name, v.get<float>());
    } catch (const nlohmann::json::exception&) {
        return;
    }
    clear();
    m_active = std::move(loaded);
    for (const auto& i : m_active) rebuildModifiers(i, *m_lib->get(i.defId));
    for (const auto& [name, value] : resources)
        if (value > m_sheet->getResource(name)) m_sheet->setResource(name, value);
}

ApplyResult StatusEffects::apply(const std::string& effectId, const std::string& sourceId, float durationOverride) {
    const StatusEffectDef* def = m_lib->get(effectId);
    if (!def) return ApplyResult::Unknown;
    if (isImmune(*def)) return ApplyResult::Resisted;

    float dur = durationOverride > 0.f ? durationOverride : def->duration;
    float remaining = dur > 0.f ? dur : -1.f;

    for (auto& inst : m_active) {
        if (inst.defId != effectId) continue;
        switch (def->stackMode) {
            case StackMode::Ignore: return ApplyResult::Ignored;
            case StackMode::RefreshDuration:
                inst.remaining = remaining;
                inst.sourceId = sourceId;
                return ApplyResult::Refreshed;
            case StackMode::AddDuration:
                if (inst.remaining > 0.f && remaining > 0.f) inst.remaining += remaining;
                else inst.remaining = remaining;
                return ApplyResult::Refreshed;
            case StackMode::Stack: {
                bool grew = inst.stacks < def->maxStacks;
                if (grew) inst.stacks++;
                inst.remaining = remaining;
                inst.sourceId = sourceId;
                rebuildModifiers(inst, *def);
                Instance snapshot = inst;
                if (m_onApplied) m_onApplied(*def, snapshot);
                return grew ? ApplyResult::Stacked : ApplyResult::Refreshed;
            }
        }
    }

    Instance inst;
    inst.defId = effectId;
    inst.stacks = 1;
    inst.remaining = remaining;
    inst.sourceId = sourceId;
    m_active.push_back(inst);
    rebuildModifiers(inst, *def);
    if (m_onApplied) m_onApplied(*def, inst);
    return ApplyResult::Applied;
}

bool StatusEffects::remove(const std::string& effectId) {
    for (size_t i = 0; i < m_active.size(); ++i) {
        if (m_active[i].defId == effectId) {
            removeAt(i, false);
            return true;
        }
    }
    return false;
}

int StatusEffects::dispelTag(const std::string& tag) {
    std::vector<std::string> ids;
    for (const auto& inst : m_active) {
        const StatusEffectDef* d = m_lib->get(inst.defId);
        if (d && d->dispellable && std::find(d->tags.begin(), d->tags.end(), tag) != d->tags.end()) ids.push_back(inst.defId);
    }
    for (const auto& id : ids) remove(id);
    return (int)ids.size();
}

int StatusEffects::dispelNegative() {
    std::vector<std::string> ids;
    for (const auto& inst : m_active) {
        const StatusEffectDef* d = m_lib->get(inst.defId);
        if (d && d->dispellable && !d->positive) ids.push_back(inst.defId);
    }
    for (const auto& id : ids) remove(id);
    return (int)ids.size();
}

int StatusEffects::dispelPositive() {
    std::vector<std::string> ids;
    for (const auto& inst : m_active) {
        const StatusEffectDef* d = m_lib->get(inst.defId);
        if (d && d->dispellable && d->positive) ids.push_back(inst.defId);
    }
    for (const auto& id : ids) remove(id);
    return (int)ids.size();
}

void StatusEffects::clear() {
    while (!m_active.empty()) removeAt(m_active.size() - 1, false);
}

bool StatusEffects::has(const std::string& effectId) const { return getStacks(effectId) > 0; }

int StatusEffects::getStacks(const std::string& effectId) const {
    for (const auto& inst : m_active)
        if (inst.defId == effectId) return inst.stacks;
    return 0;
}

float StatusEffects::getRemaining(const std::string& effectId) const {
    for (const auto& inst : m_active)
        if (inst.defId == effectId) return inst.remaining;
    return 0.f;
}

bool StatusEffects::hasFlag(const std::string& flag) const {
    for (const auto& inst : m_active) {
        const StatusEffectDef* d = m_lib->get(inst.defId);
        if (d && std::find(d->flags.begin(), d->flags.end(), flag) != d->flags.end()) return true;
    }
    return false;
}

bool StatusEffects::hasTag(const std::string& tag) const {
    for (const auto& inst : m_active) {
        const StatusEffectDef* d = m_lib->get(inst.defId);
        if (d && std::find(d->tags.begin(), d->tags.end(), tag) != d->tags.end()) return true;
    }
    return false;
}

void StatusEffects::update(float dt) {
    if (dt <= 0.f) return;
    auto findIndex = [this](const std::string& id) -> int {
        for (size_t i = 0; i < m_active.size(); ++i)
            if (m_active[i].defId == id) return (int)i;
        return -1;
    };

    // les callbacks (onTick/onExpired) peuvent appliquer ou retirer des effets : on travaille sur une liste d'ids
    std::vector<std::string> ids;
    for (const auto& inst : m_active) ids.push_back(inst.defId);

    for (const auto& id : ids) {
        int idx = findIndex(id);
        if (idx < 0) continue;
        const StatusEffectDef* def = m_lib->get(id);
        if (!def) {
            removeAt((size_t)idx, false);
            continue;
        }
        if (def->tickInterval > 0.f && def->tickAmount != 0.f) {
            m_active[idx].tickTimer += dt;
            int guard = 0;
            while (guard++ < 100) {
                idx = findIndex(id);
                if (idx < 0 || m_active[idx].tickTimer < def->tickInterval) break;
                m_active[idx].tickTimer -= def->tickInterval;
                float amount = def->tickAmount * m_active[idx].stacks;
                m_sheet->modifyResource(def->tickResource, amount);
                if (m_onTick) m_onTick(*def, amount);
            }
        }
        idx = findIndex(id);
        if (idx >= 0 && m_active[idx].remaining > 0.f) {
            m_active[idx].remaining -= dt;
            if (m_active[idx].remaining <= 0.f) removeAt((size_t)idx, true);
        }
    }
}

// =========================================================
// ItemDatabase
// =========================================================
nlohmann::json UseEffect::toJson() const {
    static const char* names[] = {"restore", "status", "xp", "gold", "custom"};
    return {{"type", names[static_cast<int>(type)]}, {"key", key}, {"amount", amount}};
}

UseEffect UseEffect::fromJson(const nlohmann::json& j) {
    UseEffect u;
    std::string t = j.value("type", "restore");
    if (t == "status") u.type = UseEffectType::ApplyStatus;
    else if (t == "xp") u.type = UseEffectType::AddXP;
    else if (t == "gold") u.type = UseEffectType::AddGold;
    else if (t == "custom") u.type = UseEffectType::Custom;
    else u.type = UseEffectType::RestoreResource;
    u.key = j.value("key", "");
    u.amount = j.value("amount", 0.f);
    return u;
}

void ItemDatabase::add(ItemDef def) {
    def.item.quantity = 1;
    if (!def.useEffects.empty()) def.item.usable = true;
    if (def.item.maxStack <= 0) def.item.maxStack = 1;
    std::string id = def.item.id;
    if (id.empty()) return;
    m_defs[id] = std::move(def);
}

const ItemDef* ItemDatabase::get(const std::string& id) const {
    auto it = m_defs.find(id);
    return it == m_defs.end() ? nullptr : &it->second;
}

std::optional<Inventory::Item> ItemDatabase::create(const std::string& id, int quantity) const {
    const ItemDef* d = get(id);
    if (!d) return std::nullopt;
    Inventory::Item item = d->item;
    item.quantity = std::max(1, quantity);
    return item;
}

void ItemDatabase::install() {
    Inventory::Inventory::setItemFactory([this](const std::string& id, int qty, Inventory::Item& out) {
        auto item = create(id, qty);
        if (!item) return false;
        out = *item;
        return true;
    });
}

void ItemDatabase::uninstall() { Inventory::Inventory::setItemFactory(nullptr); }

bool ItemDatabase::give(Inventory::Inventory& inventory, const std::string& id, int quantity) const {
    auto item = create(id, quantity);
    return item && inventory.addItem(*item);
}

bool ItemDatabase::applyUse(const std::string& itemId, StatSheet* sheet, StatusEffects* effects,
                            Inventory::Inventory* inventory) const {
    const ItemDef* d = get(itemId);
    if (!d) return false;
    for (const auto& u : d->useEffects) {
        switch (u.type) {
            case UseEffectType::RestoreResource:
                if (sheet) sheet->modifyResource(u.key, u.amount);
                break;
            case UseEffectType::ApplyStatus:
                if (effects) effects->apply(u.key, itemId);
                break;
            case UseEffectType::AddXP:
                if (sheet) sheet->addXP((long long)u.amount);
                break;
            case UseEffectType::AddGold:
                if (inventory) inventory->addGold((int)u.amount);
                break;
            case UseEffectType::Custom:
                if (m_onCustomUse) m_onCustomUse(u.key, d->item);
                break;
        }
    }
    return true;
}

bool ItemDatabase::useFromInventory(Inventory::Inventory& inventory, int index, StatSheet* sheet,
                                    StatusEffects* effects) const {
    const Inventory::Item* it = inventory.getItemAt(index);
    if (!it) return false;
    std::string id = it->id;
    if (!inventory.useItem(index)) return false;   // consomme 1 exemplaire (objet "usable" requis)
    applyUse(id, sheet, effects, &inventory);
    return true;
}

bool ItemDatabase::loadFromJson(const nlohmann::json& j) {
    const nlohmann::json* arr = arrayOf(j, "items");
    if (!arr) return false;
    try {
        for (const auto& ij : *arr) {
            ItemDef d;
            d.item = Inventory::Item::fromJson(ij);
            d.category = ij.value("category", "");
            if (ij.contains("use") && ij["use"].is_array())
                for (const auto& u : ij["use"]) d.useEffects.push_back(UseEffect::fromJson(u));
            add(std::move(d));
        }
    } catch (...) {
        return false;
    }
    return true;
}

bool ItemDatabase::loadFromFile(const std::string& path) {
    nlohmann::json j;
    return readJsonFile(path, j) && loadFromJson(j);
}

nlohmann::json ItemDatabase::toJson() const {
    nlohmann::json arr = nlohmann::json::array();
    for (const auto& [id, d] : m_defs) {
        nlohmann::json ij = d.item.toJson();
        ij["category"] = d.category;
        ij["use"] = nlohmann::json::array();
        for (const auto& u : d.useEffects) ij["use"].push_back(u.toJson());
        arr.push_back(ij);
    }
    return {{"items", arr}};
}

// =========================================================
// Abilities
// =========================================================
const AbilityDef* AbilityLibrary::get(const std::string& id) const {
    auto it = m_defs.find(id);
    return it == m_defs.end() ? nullptr : &it->second;
}

float AbilityLibrary::defaultFormula(const StatSheet*, const StatSheet* defender, float raw, const std::string& type,
                                     bool) {
    if (!defender || type == "true") return std::max(0.f, raw);
    float def = defender->get(Stat::Defense);
    float mult = def >= 0.f ? 100.f / (100.f + def) : 2.f - 100.f / (100.f - def);
    return std::max(0.f, raw * mult);
}

namespace {
TargetType targetTypeFromString(const std::string& s) {
    if (s == "none") return TargetType::None;
    if (s == "self") return TargetType::Self;
    if (s == "ally") return TargetType::Ally;
    if (s == "ground") return TargetType::Ground;
    return TargetType::Enemy;
}

AbilityEffectType effectTypeFromString(const std::string& s) {
    if (s == "heal") return AbilityEffectType::Heal;
    if (s == "restore") return AbilityEffectType::RestoreResource;
    if (s == "drain") return AbilityEffectType::DrainResource;
    if (s == "status") return AbilityEffectType::ApplyStatus;
    if (s == "dispel") return AbilityEffectType::DispelTag;
    if (s == "custom") return AbilityEffectType::Custom;
    return AbilityEffectType::Damage;
}
}  // namespace

bool AbilityLibrary::loadFromJson(const nlohmann::json& j) {
    const nlohmann::json* arr = arrayOf(j, "abilities");
    if (!arr) return false;
    try {
        for (const auto& aj : *arr) {
            AbilityDef d;
            d.id = aj.value("id", "");
            if (d.id.empty()) continue;
            d.name = aj.value("name", d.id);
            d.description = aj.value("description", "");
            d.iconId = aj.value("icon", "");
            d.resource = aj.value("resource", "mana");
            d.cost = aj.value("cost", 0.f);
            d.cooldown = aj.value("cooldown", 0.f);
            d.castTime = aj.value("castTime", 0.f);
            d.range = aj.value("range", 0.f);
            d.targeting = targetTypeFromString(aj.value("targeting", "enemy"));
            d.maxCharges = std::max(1, aj.value("maxCharges", 1));
            d.usesGlobalCooldown = aj.value("usesGlobalCooldown", true);
            d.interruptible = aj.value("interruptible", true);
            d.moveWhileCasting = aj.value("moveWhileCasting", false);
            d.usableWhenDead = aj.value("usableWhenDead", false);
            d.skillId = aj.value("skillId", "");
            if (aj.contains("tags")) d.tags = aj["tags"].get<std::vector<std::string>>();
            if (aj.contains("effects") && aj["effects"].is_array()) {
                for (const auto& ej : aj["effects"]) {
                    AbilityEffect e;
                    e.type = effectTypeFromString(ej.value("type", "damage"));
                    e.target = ej.value("target", "target") == "self" ? EffectTarget::Self : EffectTarget::Target;
                    e.amount = ej.value("amount", 0.f);
                    e.scaleStat = ej.value("scaleStat", "");
                    e.scaleCoeff = ej.value("scaleCoeff", 0.f);
                    e.damageType = ej.value("damageType", "physical");
                    e.key = ej.value("key", "");
                    e.radius = ej.value("radius", 0.f);
                    e.canCrit = ej.value("canCrit", true);
                    d.effects.push_back(std::move(e));
                }
            }
            add(d);
        }
    } catch (...) {
        return false;
    }
    return true;
}

bool AbilityLibrary::loadFromFile(const std::string& path) {
    nlohmann::json j;
    return readJsonFile(path, j) && loadFromJson(j);
}

bool AbilityUser::learn(const std::string& abilityId) {
    const AbilityDef* def = m_lib->get(abilityId);
    if (!def) return false;
    if (!m_known.count(abilityId)) {
        State s;
        s.charges = std::max(1, def->maxCharges);
        m_known[abilityId] = s;
        m_order.push_back(abilityId);
    }
    return true;
}

void AbilityUser::forget(const std::string& abilityId) {
    m_known.erase(abilityId);
    m_order.erase(std::remove(m_order.begin(), m_order.end(), abilityId), m_order.end());
    if (m_casting && m_castId == abilityId) {
        m_casting = false;
        if (m_onCastInterrupted) m_onCastInterrupted(abilityId);
    }
}

float AbilityUser::cooldownFor(const AbilityDef& def) const {
    float cdr = m_sheet->has(Stat::CooldownReduction) ? clampf(m_sheet->get(Stat::CooldownReduction), 0.f, 0.9f) : 0.f;
    return def.cooldown * (1.f - cdr);
}

UseResult AbilityUser::check(const AbilityDef& def, const AbilityContext& ctx, bool starting) const {
    if (!def.usableWhenDead && m_sheet->hasResource(kHealth) && m_sheet->getResource(kHealth) <= 0.f) return UseResult::Dead;
    if (!def.skillId.empty() && m_skillCheck && !m_skillCheck(def.skillId)) return UseResult::SkillLocked;
    if (starting && m_casting) return UseResult::Casting;
    if (m_effects) {
        if (m_effects->isStunned()) return UseResult::Stunned;
        bool physical = std::find(def.tags.begin(), def.tags.end(), "physical") != def.tags.end();
        if (!physical && m_effects->isSilenced()) return UseResult::Silenced;
    }
    auto st = m_known.find(def.id);
    if (starting) {
        if (def.usesGlobalCooldown && m_gcdLeft > 0.f) return UseResult::GlobalCooldown;
        if (st != m_known.end() && st->second.charges <= 0) return UseResult::OnCooldown;
    }
    if (def.cost > 0.f) {
        if (!m_sheet->hasResource(def.resource) || m_sheet->getResource(def.resource) + 1e-4f < def.cost)
            return UseResult::NotEnoughResource;
    }
    if (def.targeting == TargetType::Enemy || def.targeting == TargetType::Ally) {
        if (!ctx.target.sheet) return UseResult::NoTarget;
    }
    if (def.range > 0.f && (def.targeting == TargetType::Enemy || def.targeting == TargetType::Ally ||
                            def.targeting == TargetType::Ground)) {
        float dx = ctx.target.position.x - m_position.x;
        float dy = ctx.target.position.y - m_position.y;
        if (std::sqrt(dx * dx + dy * dy) > def.range) return UseResult::OutOfRange;
    }
    return UseResult::Ok;
}

UseResult AbilityUser::canUse(const std::string& abilityId, const AbilityContext& ctx) const {
    const AbilityDef* def = m_lib->get(abilityId);
    if (!def) return UseResult::UnknownAbility;
    if (!m_known.count(abilityId)) return UseResult::NotLearned;
    AbilityContext c = ctx;
    if (def->targeting == TargetType::Self) {
        c.target.sheet = m_sheet;
        c.target.effects = m_effects;
        c.target.position = m_position;
    }
    return check(*def, c, true);
}

UseResult AbilityUser::use(const std::string& abilityId, AbilityContext ctx) {
    const AbilityDef* def = m_lib->get(abilityId);
    if (!def) return UseResult::UnknownAbility;
    if (!m_known.count(abilityId)) return UseResult::NotLearned;

    ctx.user = this;
    ctx.ability = def;
    if (def->targeting == TargetType::Self) {
        ctx.target.sheet = m_sheet;
        ctx.target.effects = m_effects;
        ctx.target.position = m_position;
    }
    UseResult r = check(*def, ctx, true);
    if (r != UseResult::Ok) return r;

    if (def->castTime > 0.f) {
        m_casting = true;
        m_castId = abilityId;
        m_castLeft = m_castTotal = def->castTime;
        m_castCtx = ctx;
        if (m_onCastStart) m_onCastStart(abilityId, def->castTime);
        return UseResult::CastStarted;
    }

    // utilisation immediate : paiement, cooldown, effets
    if (def->cost > 0.f && !m_sheet->spendResource(def->resource, def->cost)) return UseResult::NotEnoughResource;
    State& st = m_known[abilityId];
    float cd = cooldownFor(*def);
    if (cd > 0.f) {
        st.charges--;
        if (st.cooldownLeft <= 0.f) st.cooldownLeft = cd;
    }
    if (def->usesGlobalCooldown) m_gcdLeft = m_gcdDuration;
    execute(*def, ctx);
    if (m_onUsed) m_onUsed(abilityId);
    return UseResult::Ok;
}

void AbilityUser::update(float dt) {
    if (dt <= 0.f) return;
    if (m_gcdLeft > 0.f) m_gcdLeft = std::max(0.f, m_gcdLeft - dt);

    for (auto& [id, st] : m_known) {
        const AbilityDef* def = m_lib->get(id);
        if (!def) continue;
        int maxCharges = std::max(1, def->maxCharges);
        if (st.charges >= maxCharges) {
            st.cooldownLeft = 0.f;
            continue;
        }
        float cd = cooldownFor(*def);
        st.cooldownLeft -= dt;
        int guard = 0;
        while (st.cooldownLeft <= 0.f && st.charges < maxCharges && guard++ < 16) {
            st.charges++;
            st.cooldownLeft = st.charges < maxCharges ? st.cooldownLeft + std::max(cd, 0.0001f) : 0.f;
        }
    }

    if (m_casting) {
        const AbilityDef* def = m_lib->get(m_castId);
        bool broken = !def;
        if (def && m_effects) {
            bool physical = std::find(def->tags.begin(), def->tags.end(), "physical") != def->tags.end();
            if (m_effects->isStunned() || (!physical && m_effects->isSilenced())) broken = true;   // forcee, meme si non interruptible
        }
        if (broken) {
            std::string id = m_castId;
            m_casting = false;
            if (m_onCastInterrupted) m_onCastInterrupted(id);
            return;
        }
        m_castLeft -= dt;
        if (m_castLeft <= 0.f) {
            std::string id = m_castId;
            AbilityContext ctx = m_castCtx;
            m_casting = false;
            if (check(*def, ctx, false) != UseResult::Ok || (def->cost > 0.f && !m_sheet->spendResource(def->resource, def->cost))) {
                if (m_onCastInterrupted) m_onCastInterrupted(id);
                return;
            }
            State& st = m_known[id];
            float cd = cooldownFor(*def);
            if (cd > 0.f) {
                st.charges--;
                if (st.cooldownLeft <= 0.f) st.cooldownLeft = cd;
            }
            if (def->usesGlobalCooldown) m_gcdLeft = m_gcdDuration;
            execute(*def, ctx);
            if (m_onUsed) m_onUsed(id);
        }
    }
}

void AbilityUser::interrupt() {
    if (!m_casting) return;
    const AbilityDef* def = m_lib->get(m_castId);
    if (def && !def->interruptible) return;
    std::string id = m_castId;
    m_casting = false;
    if (m_onCastInterrupted) m_onCastInterrupted(id);
}

void AbilityUser::notifyMoved() {
    if (!m_casting) return;
    const AbilityDef* def = m_lib->get(m_castId);
    if (def && def->moveWhileCasting) return;
    std::string id = m_castId;
    m_casting = false;
    if (m_onCastInterrupted) m_onCastInterrupted(id);
}

float AbilityUser::cooldownRemaining(const std::string& abilityId) const {
    auto it = m_known.find(abilityId);
    if (it == m_known.end() || it->second.charges > 0) return 0.f;
    return std::max(0.f, it->second.cooldownLeft);
}

int AbilityUser::charges(const std::string& abilityId) const {
    auto it = m_known.find(abilityId);
    return it == m_known.end() ? 0 : it->second.charges;
}

void AbilityUser::execute(const AbilityDef& def, AbilityContext& ctx) {
    AbilityTarget self;
    self.sheet = m_sheet;
    self.effects = m_effects;
    self.position = m_position;

    for (const auto& fx : def.effects) {
        if (fx.type == AbilityEffectType::Custom) {
            if (fx.custom) fx.custom(ctx);
            continue;
        }
        if (fx.target == EffectTarget::Self) {
            AbilityTarget t = self;
            applyEffect(def, fx, ctx, t);
            continue;
        }
        if (fx.radius > 0.f) {
            // zone : cibles candidates fournies par le jeu (ctx.area), filtrees par distance au centre
            std::vector<AbilityTarget> targets;
            auto inRange = [&](const AbilityTarget& t) {
                float dx = t.position.x - ctx.target.position.x;
                float dy = t.position.y - ctx.target.position.y;
                return std::sqrt(dx * dx + dy * dy) <= fx.radius;
            };
            for (const auto& t : ctx.area)
                if (t.sheet && inRange(t)) targets.push_back(t);
            if (ctx.target.sheet) {
                bool present = false;
                for (const auto& t : targets)
                    if (t.sheet == ctx.target.sheet) present = true;
                if (!present) targets.push_back(ctx.target);
            }
            for (auto& t : targets) applyEffect(def, fx, ctx, t);
        } else {
            AbilityTarget t = ctx.target;
            applyEffect(def, fx, ctx, t);
        }
    }
}

void AbilityUser::applyEffect(const AbilityDef& def, const AbilityEffect& fx, AbilityContext&, AbilityTarget& target) {
    float amount = fx.amount;
    if (!fx.scaleStat.empty()) amount += fx.scaleCoeff * m_sheet->get(fx.scaleStat);

    AbilityEffectEvent ev;
    ev.abilityId = def.id;
    ev.type = fx.type;
    ev.target = &target;
    ev.damageType = fx.damageType;

    auto rollCrit = [&]() {
        if (!fx.canCrit || !m_sheet->has(Stat::CritChance)) return false;
        float chance = m_sheet->get(Stat::CritChance);
        if (chance <= 0.f) return false;
        std::uniform_real_distribution<float> d(0.f, 1.f);
        return d(m_rng) < chance;
    };
    auto critMult = [&]() {
        float m = m_sheet->has(Stat::CritDamage) ? m_sheet->get(Stat::CritDamage) : 1.5f;
        return std::max(1.f, m);
    };

    switch (fx.type) {
        case AbilityEffectType::Damage: {
            if (!target.sheet) return;
            bool crit = rollCrit();
            float raw = crit ? amount * critMult() : amount;
            const auto& formula = m_lib->damageFormula();
            float finalAmount = formula ? formula(m_sheet, target.sheet, raw, fx.damageType, crit)
                                        : AbilityLibrary::defaultFormula(m_sheet, target.sheet, raw, fx.damageType, crit);
            target.sheet->modifyResource(kHealth, -finalAmount);
            DamageInfo info;
            info.raw = raw;
            info.finalAmount = finalAmount;
            info.crit = crit;
            info.type = fx.damageType;
            ev.amount = finalAmount;
            ev.crit = crit;
            if (m_onDamage) m_onDamage(info, target);
            break;
        }
        case AbilityEffectType::Heal: {
            if (!target.sheet) return;
            bool crit = rollCrit();
            float heal = crit ? amount * critMult() : amount;
            ev.amount = target.sheet->modifyResource(kHealth, heal);
            ev.crit = crit;
            break;
        }
        case AbilityEffectType::RestoreResource:
            if (!target.sheet) return;
            ev.amount = target.sheet->modifyResource(fx.key, amount);
            break;
        case AbilityEffectType::DrainResource: {
            if (!target.sheet) return;
            float taken = -target.sheet->modifyResource(fx.key, -amount);
            m_sheet->modifyResource(fx.key, taken);   // le lanceur recupere ce qui a ete reellement pris
            ev.amount = taken;
            break;
        }
        case AbilityEffectType::ApplyStatus:
            if (!target.effects) return;
            target.effects->apply(fx.key, def.id);
            break;
        case AbilityEffectType::DispelTag:
            if (!target.effects) return;
            ev.amount = (float)target.effects->dispelTag(fx.key);
            break;
        case AbilityEffectType::Custom:
            return;
    }
    if (m_onEffect) m_onEffect(ev);
}

// =========================================================
// Loot
// =========================================================
void LootRoller::rollInto(const LootTable& table, int level, float luck, int depth, LootResult& out) {
    if (depth > 8) return;   // garde-fou contre les tables qui se referencent en boucle

    auto addItem = [&](const std::string& id, int qty) {
        for (auto& p : out.items) {
            if (p.first == id) {
                p.second += qty;
                return;
            }
        }
        out.items.emplace_back(id, qty);
    };
    auto resolve = [&](const LootEntry& e) {
        if (!e.tableRef.empty()) {
            auto it = m_tables.find(e.tableRef);
            if (it != m_tables.end()) rollInto(it->second, level, luck, depth + 1, out);
            return;
        }
        if (e.itemId.empty()) return;
        int lo = std::min(e.minQty, e.maxQty), hi = std::max(e.minQty, e.maxQty);
        std::uniform_int_distribution<int> q(std::max(1, lo), std::max(1, hi));
        addItem(e.itemId, q(m_rng));
    };

    int rlo = std::min(table.rollsMin, table.rollsMax), rhi = std::max(table.rollsMin, table.rollsMax);
    std::uniform_int_distribution<int> rolls(std::max(0, rlo), std::max(0, rhi));
    int n = rolls(m_rng);
    for (int i = 0; i < n; ++i) {
        std::vector<std::pair<const LootEntry*, float>> pool;
        float total = 0.f;
        for (const auto& e : table.entries) {
            if (level < e.minLevel || level > e.maxLevel) continue;
            float w = std::max(0.f, e.weight * (1.f + luck * e.luckBias));
            if (w <= 0.f) continue;
            pool.emplace_back(&e, w);
            total += w;
        }
        if (total <= 0.f) continue;
        std::uniform_real_distribution<float> d(0.f, total);
        float pick = d(m_rng), acc = 0.f;
        const LootEntry* chosen = pool.back().first;
        for (const auto& [e, w] : pool) {
            acc += w;
            if (pick < acc) {
                chosen = e;
                break;
            }
        }
        resolve(*chosen);
    }

    std::uniform_real_distribution<float> unit(0.f, 1.f);
    for (const auto& g : table.guaranteed) {
        if (level < g.minLevel || level > g.maxLevel) continue;
        if (g.weight >= 1.f || unit(m_rng) < g.weight) resolve(g);
    }

    if (table.goldMax > 0 || table.goldMin > 0) {
        int lo = std::min(table.goldMin, table.goldMax), hi = std::max(table.goldMin, table.goldMax);
        std::uniform_int_distribution<int> g(std::max(0, lo), std::max(0, hi));
        out.gold += g(m_rng);
    }
}

LootResult LootRoller::roll(const std::string& tableId, int level, float luck) {
    LootResult out;
    auto it = m_tables.find(tableId);
    if (it != m_tables.end()) rollInto(it->second, level, luck, 0, out);
    return out;
}

std::vector<std::pair<std::string, int>> LootRoller::give(const LootResult& result, Inventory::Inventory& inventory,
                                                          const ItemDatabase* db) {
    std::vector<std::pair<std::string, int>> leftover;
    for (const auto& [id, qty] : result.items) {
        Inventory::Item item;
        if (db) {
            auto created = db->create(id, qty);
            item = created ? *created : Inventory::Inventory::makeItem(id, qty);
        } else {
            item = Inventory::Inventory::makeItem(id, qty);
        }
        if (!inventory.addItem(item)) leftover.emplace_back(id, qty);
    }
    if (result.gold > 0) inventory.addGold(result.gold);
    return leftover;
}

bool LootRoller::loadFromJson(const nlohmann::json& j) {
    const nlohmann::json* arr = arrayOf(j, "tables");
    if (!arr) return false;
    auto readEntry = [](const nlohmann::json& ej) {
        LootEntry e;
        e.itemId = ej.value("item", ej.value("itemId", ""));
        e.tableRef = ej.value("table", "");
        e.weight = ej.value("weight", 1.f);
        e.minQty = ej.value("min", 1);
        e.maxQty = ej.value("max", e.minQty);
        e.minLevel = ej.value("minLevel", 0);
        e.maxLevel = ej.value("maxLevel", 9999);
        e.luckBias = ej.value("luckBias", 0.f);
        return e;
    };
    try {
        for (const auto& tj : *arr) {
            LootTable t;
            t.id = tj.value("id", "");
            if (t.id.empty()) continue;
            if (tj.contains("rolls")) {
                if (tj["rolls"].is_array() && tj["rolls"].size() == 2) {
                    t.rollsMin = tj["rolls"][0].get<int>();
                    t.rollsMax = tj["rolls"][1].get<int>();
                } else if (tj["rolls"].is_number()) {
                    t.rollsMin = t.rollsMax = tj["rolls"].get<int>();
                }
            }
            if (tj.contains("entries"))
                for (const auto& ej : tj["entries"]) t.entries.push_back(readEntry(ej));
            if (tj.contains("guaranteed"))
                for (const auto& ej : tj["guaranteed"]) t.guaranteed.push_back(readEntry(ej));
            if (tj.contains("gold") && tj["gold"].is_array() && tj["gold"].size() == 2) {
                t.goldMin = tj["gold"][0].get<int>();
                t.goldMax = tj["gold"][1].get<int>();
            }
            add(t);
        }
    } catch (...) {
        return false;
    }
    return true;
}

bool LootRoller::loadFromFile(const std::string& path) {
    nlohmann::json j;
    return readJsonFile(path, j) && loadFromJson(j);
}

}  // namespace RPG
}  // namespace win
