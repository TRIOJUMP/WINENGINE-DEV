// win/Gameplay/QuestBoard.cpp
#include "win/Gameplay/QuestBoard.hpp"
#include "win/Gameplay/GameFlow.hpp"   // inHourWindow
#include <algorithm>
#include <cmath>
#include <sstream>

namespace win {
namespace Quest {

namespace {

int roll(std::mt19937& rng, IntRange r) {
    if (r.max < r.min) r.max = r.min;
    return std::uniform_int_distribution<int>(r.min, r.max)(rng);
}

std::string pickOne(std::mt19937& rng, const std::vector<std::string>& v) {
    if (v.empty()) return "";
    return v[std::uniform_int_distribution<size_t>(0, v.size() - 1)(rng)];
}

// Tirage pondere sans remise ; les poids <= 0 sont ignores.
template <typename T>
std::vector<const T*> pickWeighted(std::mt19937& rng, const std::vector<T>& pool, int count) {
    std::vector<const T*> left, out;
    for (const auto& e : pool)
        if (e.weight > 0.f) left.push_back(&e);
    while (count-- > 0 && !left.empty()) {
        std::vector<double> weights;
        for (const auto* e : left) weights.push_back(e->weight);
        const size_t i = std::discrete_distribution<size_t>(weights.begin(), weights.end())(rng);
        out.push_back(left[i]);
        left.erase(left.begin() + i);
    }
    return out;
}

std::string fill(std::string text, const std::string& key, const std::string& value) {
    for (size_t p = text.find(key); p != std::string::npos; p = text.find(key, p + value.size()))
        text.replace(p, key.size(), value);
    return text;
}

IntRange rangeFrom(const nlohmann::json& j, const char* key) {
    IntRange r;
    if (!j.contains(key)) return r;
    const auto& v = j[key];
    if (v.is_number()) r.min = r.max = v.get<int>();
    else if (v.is_array() && v.size() == 2) { r.min = v[0].get<int>(); r.max = v[1].get<int>(); }
    return r;
}

bool isOffer(QuestState s) {
    return s == QuestState::Locked || s == QuestState::Available || s == QuestState::Abandoned;
}

bool allowed(const QuestTemplate& t, const std::string& giver, const std::string& recipient,
             const std::string& target) {
    auto value = [&](Role r) -> const std::string& {
        return r == Role::Giver ? giver : r == Role::Recipient ? recipient : target;
    };
    for (const auto& rule : t.rules) {
        if (value(rule.when) != rule.value) continue;
        if (std::find(rule.allowed.begin(), rule.allowed.end(), value(rule.then)) == rule.allowed.end()) return false;
    }
    return true;
}

struct Draw {
    QuestCombo combo;
    std::vector<ObjectiveTemplate> pool;               // cibles deja filtrees
    std::vector<const ObjectiveTemplate*> objectives;  // pointe dans pool
};

// Essaie tous les couples donneur / destinataire dans un ordre aleatoire.
bool drawCombination(std::mt19937& rng, const QuestTemplate& t, Draw& out) {
    const std::vector<std::string> none{""};
    std::vector<std::pair<std::string, std::string>> pairs;
    for (const auto& g : t.givers.empty() ? none : t.givers)
        for (const auto& r : t.recipients.empty() ? none : t.recipients) pairs.emplace_back(g, r);
    std::shuffle(pairs.begin(), pairs.end(), rng);

    for (const auto& [giver, recipient] : pairs) {
        out.pool.clear();
        for (const auto& objective : t.objectives) {
            ObjectiveTemplate copy = objective;
            if (copy.targets.empty()) copy.targets = none;
            copy.targets.erase(std::remove_if(copy.targets.begin(), copy.targets.end(),
                [&](const std::string& target) { return !allowed(t, giver, recipient, target); }), copy.targets.end());
            if (!copy.targets.empty()) out.pool.push_back(std::move(copy));
        }
        const int tries = t.canCombine ? 16 : 1;
        for (int i = 0; i < tries; ++i) {
            out.objectives = pickWeighted(rng, out.pool, std::max(1, roll(rng, t.objectiveCount)));
            if (out.objectives.empty()) break;
            out.combo = {giver, recipient, {}};
            for (const auto* o : out.objectives) out.combo.targets.push_back(pickOne(rng, o->targets));
            if (!t.canCombine || t.canCombine(out.combo)) return true;
        }
    }
    return false;
}

}  // namespace

QuestTemplate QuestTemplate::fromJson(const nlohmann::json& j) {
    QuestTemplate t;
    t.id = j.value("id", "");
    t.name = j.value("name", "");
    t.description = j.value("description", "");
    t.type = static_cast<QuestType>(j.value("type", static_cast<int>(QuestType::Dynamic)));
    t.priority = j.value("priority", 0);
    t.weight = j.value("weight", 1.f);
    t.givers = j.value("givers", std::vector<std::string>{});
    t.recipients = j.value("recipients", std::vector<std::string>{});
    t.turnIn = static_cast<TurnIn>(j.value("turnIn", 0));
    if (j.contains("objectives"))
        for (const auto& o : j["objectives"]) {
            ObjectiveTemplate ot;
            ot.type = static_cast<ObjectiveType>(o.value("type", 0));
            ot.targets = o.value("targets", std::vector<std::string>{});
            ot.count = rangeFrom(o, "count");
            ot.weight = o.value("weight", 1.f);
            ot.description = o.value("description", "");
            t.objectives.push_back(std::move(ot));
        }
    t.objectiveCount = rangeFrom(j, "objectiveCount");
    if (j.contains("rewards"))
        for (const auto& r : j["rewards"]) {
            RewardTemplate rt;
            rt.type = static_cast<RewardType>(r.value("type", static_cast<int>(RewardType::Gold)));
            rt.targets = r.value("targets", std::vector<std::string>{});
            rt.amount = rangeFrom(r, "amount");
            rt.perUnit = r.value("perUnit", 0);
            rt.weight = r.value("weight", 1.f);
            t.rewards.push_back(std::move(rt));
        }
    t.rewardCount = rangeFrom(j, "rewardCount");
    if (j.contains("fixedRewards"))
        for (const auto& r : j["fixedRewards"]) t.fixedRewards.push_back(QuestReward::fromJson(r));
    if (j.contains("prerequisites"))
        for (const auto& c : j["prerequisites"]) t.prerequisites.push_back(QuestCondition::fromJson(c));
    if (j.contains("rules"))     // {"when":0,"value":"boucher","then":2,"allowed":["steak"]}
        for (const auto& r : j["rules"])
            t.rules.push_back({static_cast<Role>(r.value("when", 0)), r.value("value", ""),
                               static_cast<Role>(r.value("then", 2)),
                               r.value("allowed", std::vector<std::string>{})});
    t.minDay = j.value("minDay", 1);
    t.fromHour = j.value("fromHour", 0.f);
    t.toHour = j.value("toHour", 24.f);
    t.offerHours = j.value("offerHours", 0.f);
    t.deadlineHours = j.value("deadlineHours", 0.f);
    return t;
}

void QuestBoard::addTemplate(const QuestTemplate& t) {
    for (auto& e : m_templates)
        if (e.id == t.id) { e = t; return; }
    m_templates.push_back(t);
}

void QuestBoard::loadTemplates(const nlohmann::json& array) {
    if (!array.is_array()) return;
    for (const auto& j : array) addTemplate(QuestTemplate::fromJson(j));
}

void QuestBoard::setRenewal(double everyHours, double atHour) {
    m_every = everyHours > 0.01 ? everyHours : 0.01;
    m_atHour = atHour;
}

bool QuestBoard::offeredNow(const QuestTemplate& t) const {
    if (t.objectives.empty()) return false;
    if (!m_manager->hasGameTime()) return true;
    if (m_manager->getGameDay() < t.minDay) return false;
    const float h = static_cast<float>(std::fmod(m_manager->getGameHours(), 24.0));
    return win::Flow::inHourWindow(h, t.fromHour, t.toHour);
}

Quest* QuestBoard::generate(const std::string& templateId, bool force) {
    auto it = std::find_if(m_templates.begin(), m_templates.end(),
                           [&](const QuestTemplate& t) { return t.id == templateId; });
    if (it == m_templates.end() || (!force && !offeredNow(*it))) return nullptr;
    const QuestTemplate& t = *it;
    Draw draw;
    if (!drawCombination(m_rng, t, draw)) return nullptr;

    std::string id;
    do { id = "board:" + m_name + ":" + std::to_string(++m_serial); } while (m_manager->hasQuest(id));

    auto quest = std::make_unique<Quest>(id, t.name);
    const std::string& giver = draw.combo.giver;
    const std::string& recipient = draw.combo.recipient;
    quest->setType(t.type);
    quest->setPriority(t.priority);
    quest->setGenerated(true);
    quest->setGiverNPC(giver);
    quest->setTargetNPC(recipient);
    if (t.turnIn == TurnIn::Giver) quest->setCompletionNPC(giver);
    if (t.turnIn == TurnIn::Recipient) quest->setCompletionNPC(recipient);

    auto text = [&](std::string s, const std::string& target, int count) {
        s = fill(std::move(s), "{target}", target);
        s = fill(std::move(s), "{count}", std::to_string(count));
        s = fill(std::move(s), "{giver}", giver);
        return fill(std::move(s), "{recipient}", recipient);
    };

    int units = 0, index = 0, firstCount = 0;
    std::string firstTarget;
    for (const auto* ot : draw.objectives) {
        QuestObjective o;
        o.id = "obj" + std::to_string(index++);
        o.type = ot->type;
        o.target = draw.combo.targets[index - 1];
        o.required = std::max(1, roll(m_rng, ot->count));
        o.description = text(ot->description, o.target, o.required);
        if (firstCount == 0) { firstTarget = o.target; firstCount = o.required; }
        units += o.required;
        quest->addObjective(o);
    }
    quest->setName(text(t.name, firstTarget, firstCount));
    quest->setDescription(text(t.description, firstTarget, firstCount));

    for (const auto* rt : pickWeighted(m_rng, t.rewards, roll(m_rng, t.rewardCount))) {
        QuestReward r;
        r.type = rt->type;
        r.target = pickOne(m_rng, rt->targets);
        r.amount = roll(m_rng, rt->amount) + rt->perUnit * units;
        quest->addReward(r);
    }
    for (const auto& r : t.fixedRewards) quest->addReward(r);
    for (const auto& c : t.prerequisites) quest->addPrerequisite(c);

    quest->setGameDuration(t.deadlineHours);
    if (t.offerHours > 0.f && m_manager->hasGameTime())
        quest->setGameExpiresAt(m_manager->getGameHours() + t.offerHours);

    m_quests[id] = t.id;
    m_manager->registerQuest(std::move(quest));
    Quest* result = m_manager->getQuest(id);
    if (result && m_onGenerated) m_onGenerated(*result);
    return result;
}

// offersToo = false : retire seulement les offres perimees.
bool QuestBoard::removeFinishedAndOffers(bool offersToo) {
    bool removed = false;
    for (auto it = m_quests.begin(); it != m_quests.end();) {
        const Quest* q = m_manager->getQuestConst(it->first);
        bool drop = q == nullptr;
        if (q && offersToo) drop = q->getState() != QuestState::Active;
        else if (q && isOffer(q->getState()))
            drop = q->getGameExpiresAt() >= 0.0 && m_manager->getGameHours() >= q->getGameExpiresAt();
        if (!drop) { ++it; continue; }
        if (q && m_historyLimit > 0 && !isOffer(q->getState())) {
            m_history.push_back({it->first, it->second, q->getName(), q->getState(), m_manager->getGameHours()});
            setHistoryLimit(m_historyLimit);
        }
        m_manager->unregisterQuest(it->first);
        it = m_quests.erase(it);
        removed = true;
    }
    return removed;
}

void QuestBoard::setHistoryLimit(size_t limit) {
    m_historyLimit = limit;
    if (m_history.size() > limit)
        m_history.erase(m_history.begin(), m_history.end() - static_cast<std::ptrdiff_t>(limit));
}

size_t QuestBoard::offerCount() const {
    size_t n = 0;
    for (const auto& [id, tpl] : m_quests) {
        const Quest* q = m_manager->getQuestConst(id);
        if (q && isOffer(q->getState())) ++n;
    }
    return n;
}

void QuestBoard::refresh() {
    removeFinishedAndOffers(true);
    // Modeles pas encore presents en priorite ; on ne reutilise qu'une fois la liste epuisee.
    std::vector<QuestTemplate> pool;
    auto refill = [&](bool skipUsed) {
        pool.clear();
        for (const auto& t : m_templates) {
            if (t.weight <= 0.f || !offeredNow(t)) continue;   // poids 0 : seulement via generate()
            const bool used = std::any_of(m_quests.begin(), m_quests.end(),
                                          [&](const auto& kv) { return kv.second == t.id; });
            if (!skipUsed || !used) pool.push_back(t);
        }
    };
    refill(true);
    bool reused = false;
    while (offerCount() < static_cast<size_t>(m_slots)) {
        if (pool.empty()) { refill(false); reused = true; }
        const auto pick = pickWeighted(m_rng, pool, 1);
        if (pick.empty()) break;
        const std::string id = pick.front()->id;
        const bool created = generate(id) != nullptr;
        if (!created || !reused)
            pool.erase(std::remove_if(pool.begin(), pool.end(),
                       [&](const QuestTemplate& t) { return t.id == id; }), pool.end());
    }
    if (m_onRefreshed) m_onRefreshed();
}

void QuestBoard::update(int day, float hour) {
    m_manager->setGameTime(day, hour);
    const long long period = static_cast<long long>(std::floor((m_manager->getGameHours() - m_atHour) / m_every));
    if (!m_initialized || period != m_lastPeriod) {
        m_initialized = true;
        m_lastPeriod = period;
        refresh();
    } else if (removeFinishedAndOffers(false) && m_onRefreshed) {
        m_onRefreshed();
    }
}

std::vector<Quest*> QuestBoard::getOffers() const {
    std::vector<Quest*> out;
    for (const auto& [id, tpl] : m_quests) {
        Quest* q = m_manager->getQuest(id);
        if (q && q->isAvailable()) out.push_back(q);
    }
    std::sort(out.begin(), out.end(), [](const Quest* a, const Quest* b) {
        if (a->getPriority() != b->getPriority()) return a->getPriority() > b->getPriority();
        return a->getId() < b->getId();
    });
    return out;
}

nlohmann::json QuestBoard::toJson() const {
    std::ostringstream rng;
    rng << m_rng;
    nlohmann::json history = nlohmann::json::array();
    for (const auto& r : m_history)
        history.push_back({{"id", r.id}, {"template", r.templateId}, {"name", r.name},
                           {"state", static_cast<int>(r.state)}, {"hours", r.gameHours}});
    return {{"lastPeriod", m_lastPeriod}, {"initialized", m_initialized}, {"serial", m_serial},
            {"quests", m_quests}, {"rng", rng.str()}, {"slots", m_slots}, {"every", m_every},
            {"atHour", m_atHour}, {"historyLimit", m_historyLimit}, {"history", history}};
}

void QuestBoard::fromJson(const nlohmann::json& j) {
    m_lastPeriod = j.value("lastPeriod", 0LL);
    m_initialized = j.value("initialized", false);
    m_serial = j.value("serial", 0);
    m_slots = j.value("slots", m_slots);              // anciennes sauvegardes : valeurs du code
    m_every = j.value("every", m_every);
    m_atHour = j.value("atHour", m_atHour);
    m_historyLimit = j.value("historyLimit", m_historyLimit);
    m_history.clear();
    if (j.contains("history"))
        for (const auto& r : j["history"])
            m_history.push_back({r.value("id", ""), r.value("template", ""), r.value("name", ""),
                                 static_cast<QuestState>(r.value("state", 0)), r.value("hours", 0.0)});
    m_quests.clear();
    if (j.contains("quests")) m_quests = j["quests"].get<std::unordered_map<std::string, std::string>>();
    if (j.contains("rng")) { std::istringstream rng(j["rng"].get<std::string>()); rng >> m_rng; }
}

}  // namespace Quest
}  // namespace win
