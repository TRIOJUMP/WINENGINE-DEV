#include "win/Gameplay/GameFlow.hpp"
#include "win/Utils/EventBus.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace win::Flow {

// ============================================================================
// Shop
// ============================================================================
nlohmann::json ShopEntry::toJson() const {
    return {{"item", itemId}, {"price", price}, {"stock", stock}, {"maxStock", maxStock},
            {"restockEvery", restockEvery}, {"restockAmount", restockAmount},
            {"requiredReputation", requiredReputation}, {"currency", currency}};
}

ShopEntry ShopEntry::fromJson(const nlohmann::json& j) {
    ShopEntry e;
    e.itemId = j.value("item", "");
    e.price = j.value("price", -1);
    e.stock = j.value("stock", -1);
    e.maxStock = j.value("maxStock", -1);
    e.restockEvery = j.value("restockEvery", 0.f);
    e.restockAmount = j.value("restockAmount", 1);
    e.requiredReputation = j.value("requiredReputation", 0);
    e.currency = j.value("currency", "gold");
    return e;
}

int Shop::indexOf(const std::string& itemId) const {
    for (size_t i = 0; i < m_entries.size(); ++i)
        if (m_entries[i].itemId == itemId) return (int)i;
    return -1;
}

void Shop::addEntry(const ShopEntry& e) {
    int i = indexOf(e.itemId);
    if (i >= 0) { m_entries[i] = e; m_startStock[i] = e.maxStock >= 0 ? e.maxStock : e.stock; m_timers[i] = 0.f; return; }
    m_entries.push_back(e);
    m_timers.push_back(0.f);
    m_startStock.push_back(e.maxStock >= 0 ? e.maxStock : e.stock);
}

void Shop::addEntry(const std::string& itemId, int price, int stock) {
    ShopEntry e; e.itemId = itemId; e.price = price; e.stock = stock;
    addEntry(e);
}

void Shop::removeEntry(const std::string& itemId) {
    int i = indexOf(itemId);
    if (i < 0) return;
    m_entries.erase(m_entries.begin() + i);
    m_timers.erase(m_timers.begin() + i);
    m_startStock.erase(m_startStock.begin() + i);
}

int Shop::buyPrice(const std::string& itemId) const {
    int i = indexOf(itemId);
    if (i < 0) return -1;
    int base = m_entries[i].price;
    if (base < 0) base = Inventory::makeItem(itemId, 1).value;
    int p = (int)std::lround(base * m_buyMultiplier);
    return (base > 0 && p < 1) ? 1 : std::max(0, p);
}

int Shop::sellPrice(const Item& item) const {
    if (!item.tradable || item.value <= 0) return 0;
    int p = (int)std::floor(item.value * m_sellMultiplier);
    return std::max(1, p);
}

int Shop::stockOf(const std::string& itemId) const {
    int i = indexOf(itemId);
    return i < 0 ? 0 : m_entries[i].stock;
}

ShopResult Shop::buy(Inventory& inv, const std::string& itemId, int quantity, int reputation) {
    if (quantity <= 0) return ShopResult::InvalidQuantity;
    int i = indexOf(itemId);
    if (i < 0) return ShopResult::UnknownItem;
    ShopEntry& e = m_entries[i];
    if (reputation < e.requiredReputation) return ShopResult::ReputationTooLow;
    if (e.stock >= 0 && e.stock < quantity) return ShopResult::OutOfStock;
    long long total = (long long)buyPrice(itemId) * quantity;
    if (total > inv.getCurrency(e.currency)) return ShopResult::NotEnoughGold;
    if (!inv.addItem(Inventory::makeItem(itemId, quantity))) return ShopResult::InventoryFull;  // addItem est atomique
    inv.spendCurrency(e.currency, total);
    if (e.stock >= 0) e.stock -= quantity;
    return ShopResult::Ok;
}

ShopResult Shop::sell(Inventory& inv, const std::string& itemId, int quantity) {
    if (quantity <= 0) return ShopResult::InvalidQuantity;
    if (!m_buysFromPlayer) return ShopResult::NotSellable;
    if (inv.getItemCount(itemId) < quantity) return ShopResult::NotEnoughItems;
    const Item* found = nullptr;
    for (int k = 0; k < (int)inv.size(); ++k) {
        const Item* it = inv.getItemAt(k);
        if (it && it->id == itemId) { found = it; break; }
    }
    if (!found) return ShopResult::NotEnoughItems;
    int unit = sellPrice(*found);
    if (unit <= 0) return ShopResult::NotSellable;
    if (!inv.removeItem(itemId, quantity)) return ShopResult::NotEnoughItems;
    const int entry = indexOf(itemId);
    inv.addCurrency(entry >= 0 ? m_entries[entry].currency : "gold", (long long)unit * quantity);
    return ShopResult::Ok;
}

void Shop::update(float dt) {
    for (size_t i = 0; i < m_entries.size(); ++i) {
        ShopEntry& e = m_entries[i];
        if (e.restockEvery <= 0.f || e.stock < 0) continue;
        int cap = m_startStock[i];
        if (cap < 0 || e.stock >= cap) { m_timers[i] = 0.f; continue; }
        m_timers[i] += dt;
        while (m_timers[i] >= e.restockEvery && e.stock < cap) {
            m_timers[i] -= e.restockEvery;
            e.stock = std::min(cap, e.stock + std::max(1, e.restockAmount));
        }
    }
}

nlohmann::json Shop::toJson() const {
    nlohmann::json j;
    j["name"] = m_name; j["buyMultiplier"] = m_buyMultiplier; j["sellMultiplier"] = m_sellMultiplier;
    j["buysFromPlayer"] = m_buysFromPlayer;
    j["entries"] = nlohmann::json::array();
    for (size_t i = 0; i < m_entries.size(); ++i) {
        auto ej = m_entries[i].toJson();
        ej["startStock"] = m_startStock[i];
        j["entries"].push_back(ej);
    }
    return j;
}

void Shop::fromJson(const nlohmann::json& j) {
    m_name = j.value("name", m_name);
    m_buyMultiplier = j.value("buyMultiplier", 1.f);
    m_sellMultiplier = j.value("sellMultiplier", 0.5f);
    m_buysFromPlayer = j.value("buysFromPlayer", true);
    m_entries.clear(); m_timers.clear(); m_startStock.clear();
    if (!j.contains("entries") || !j["entries"].is_array()) return;
    for (const auto& ej : j["entries"]) {
        ShopEntry e = ShopEntry::fromJson(ej);
        m_entries.push_back(e);
        m_timers.push_back(0.f);
        m_startStock.push_back(ej.value("startStock", e.maxStock >= 0 ? e.maxStock : e.stock));
    }
}

// ============================================================================
// CraftQueue
// ============================================================================
int CraftQueue::enqueue(const std::string& recipeId, int playerLevel) {
    if ((int)m_jobs.size() >= m_maxQueued) return 0;
    const Recipe* r = m_craft->getRecipe(recipeId);
    if (!r || !m_craft->canCraft(recipeId, *m_inventory, playerLevel)) return 0;
    for (const auto& [item, qty] : r->requirements) m_inventory->removeItem(item, qty);
    Job j;
    j.id = m_nextId++;
    j.recipeId = recipeId;
    j.duration = std::max(0.f, r->craftTime);
    m_jobs.push_back(j);
    process(0.f);                       // les crafts instantanes se terminent tout de suite
    return j.id;
}

bool CraftQueue::cancel(int jobId) {
    for (auto it = m_jobs.begin(); it != m_jobs.end(); ++it) {
        if (it->id != jobId) continue;
        Job j = *it;
        // Rembourser d'abord : si tout ne rentre pas, on annule l'annulation.
        if (const Recipe* r = m_craft->getRecipe(j.recipeId)) {
            std::vector<std::pair<std::string, int>> refunded;
            for (const auto& [item, qty] : r->requirements) {
                if (!m_inventory->addItem(Inventory::makeItem(item, qty))) {
                    for (const auto& [name, n] : refunded) m_inventory->removeItem(name, n);
                    return false;
                }
                refunded.emplace_back(item, qty);
            }
        }
        for (it = m_jobs.begin(); it != m_jobs.end() && it->id != jobId; ++it) {}   // un callback a pu modifier la file
        if (it != m_jobs.end()) m_jobs.erase(it);
        if (m_onCancelled) m_onCancelled(j);
        return true;
    }
    return false;
}

void CraftQueue::update(float dt) { process(dt); }

void CraftQueue::process(float dt) {
    size_t active = std::min((size_t)m_slots, m_jobs.size());
    std::vector<int> done;
    for (size_t i = 0; i < active; ++i) {
        Job& j = m_jobs[i];
        if (!j.waitingForSpace) {
            j.elapsed += dt;
            if (j.elapsed < j.duration) continue;
            j.elapsed = j.duration;
        }
        const Recipe* r = m_craft->getRecipe(j.recipeId);
        if (!r) { done.push_back(j.id); continue; }
        Item result = Inventory::makeItem(r->resultId, r->resultCount);
        if (result.name == result.id && !r->name.empty()) result.name = r->name;
        if (m_inventory->addItem(result)) done.push_back(j.id);
        else j.waitingForSpace = true;      // reessaie au prochain update
    }
    for (int id : done) {
        for (auto it = m_jobs.begin(); it != m_jobs.end(); ++it) {
            if (it->id != id) continue;
            Job j = *it;
            m_jobs.erase(it);
            if (m_onFinished) m_onFinished(j);
            break;
        }
    }
}

nlohmann::json CraftQueue::toJson() const {
    nlohmann::json j;
    j["jobs"] = nlohmann::json::array();
    for (const auto& job : m_jobs)
        j["jobs"].push_back({{"id", job.id}, {"recipe", job.recipeId}, {"duration", job.duration},
                             {"elapsed", job.elapsed}, {"waiting", job.waitingForSpace}});
    j["nextId"] = m_nextId;
    return j;
}

void CraftQueue::fromJson(const nlohmann::json& j) {
    if (!j.is_object() || !j.contains("jobs") || !j["jobs"].is_array()) return;
    std::deque<Job> jobs;
    int nextId = 1;
    try {
        for (const auto& e : j["jobs"]) {
            Job job;
            job.id = e.value("id", 0);
            job.recipeId = e.value("recipe", "");
            job.duration = std::max(0.f, e.value("duration", 0.f));
            job.elapsed = std::max(0.f, e.value("elapsed", 0.f));
            job.waitingForSpace = e.value("waiting", false);
            if (job.id <= 0 || job.recipeId.empty()) continue;
            nextId = std::max(nextId, job.id + 1);
            jobs.push_back(job);
        }
        nextId = std::max(nextId, j.value("nextId", 1));
    } catch (const nlohmann::json::exception&) {
        return;
    }
    m_jobs = std::move(jobs);
    m_nextId = nextId;
}

float CraftQueue::progress(int jobId) const {
    for (const auto& j : m_jobs)
        if (j.id == jobId) return j.duration <= 0.f ? 1.f : std::min(1.f, j.elapsed / j.duration);
    return -1.f;
}

// ============================================================================
// WaveSpawner
// ============================================================================
void WaveSpawner::start() {
    m_wave = -1; m_alive = 0; m_pending.clear(); m_nextPending = 0; m_pointIdx = 0;
    if (m_waves.empty()) { m_state = State::Finished; if (m_onAllDone) m_onAllDone(); return; }
    m_wave = 0;
    m_state = State::Delay;
    m_timer = m_waves[0].delayBefore;
}

void WaveSpawner::stop() { m_state = State::Idle; m_pending.clear(); m_nextPending = 0; }

void WaveSpawner::buildPending(const WaveDef& w, int loop) {
    m_pending.clear(); m_nextPending = 0;
    float mult = m_difficulty * (1.f + m_endlessGrowth * loop);
    for (const auto& g : w.groups) {
        int n = std::max(1, (int)std::lround(g.count * mult));
        for (int k = 0; k < n; ++k) m_pending.push_back({g.delay + g.interval * k, g.enemyId});
    }
    std::stable_sort(m_pending.begin(), m_pending.end(),
                     [](const Pending& a, const Pending& b) { return a.time < b.time; });
}

void WaveSpawner::beginWave() {
    int n = (int)m_waves.size();
    int loop = m_wave / n;
    const WaveDef& w = m_waves[m_wave % n];
    buildPending(w, loop);
    m_waveTime = 0.f;
    m_state = State::Spawning;
    if (m_onWaveStart) m_onWaveStart(m_wave, w.name);
}

void WaveSpawner::finishWave() {
    int finished = m_wave;
    if (m_onWaveCleared) m_onWaveCleared(finished);
    // stop(), start() ou chargement appele dans le callback : ne pas ecraser le nouvel etat
    if (m_state != State::Clearing || m_wave != finished) return;
    int n = (int)m_waves.size();
    if (!m_endless && finished + 1 >= n) {
        m_state = State::Finished;
        if (m_onAllDone) m_onAllDone();
        return;
    }
    m_wave = finished + 1;
    m_state = State::Delay;
    m_timer = m_waves[m_wave % n].delayBefore;
}

void WaveSpawner::update(float dt) {
    if (m_state == State::Idle || m_state == State::Finished) return;
    if (m_state == State::Delay) {
        m_timer -= dt;
        if (m_timer > 0.f) return;
        beginWave();
        dt = 0.f;                                   // le temps du delai est deja consomme
    }
    if (m_state == State::Spawning) {
        m_waveTime += dt;
        while (m_nextPending < m_pending.size() && m_pending[m_nextPending].time <= m_waveTime) {
            const Pending p = m_pending[m_nextPending++];
            sf::Vector2f pos{0.f, 0.f};
            if (!m_points.empty()) {
                size_t idx = (m_mode == PointMode::Random) ? (size_t)(m_rng() % m_points.size())
                                                           : (size_t)(m_pointIdx++ % (int)m_points.size());
                pos = m_points[idx];
            }
            ++m_alive;
            if (m_spawn) m_spawn(p.enemyId, pos, m_wave);
            if (m_state != State::Spawning) return;     // stop() dans le callback
        }
        if (m_nextPending >= m_pending.size()) m_state = State::Clearing;
    }
    if (m_state == State::Clearing) {
        const WaveDef& w = m_waves[m_wave % (int)m_waves.size()];
        if (!w.waitForClear || m_alive <= 0) finishWave();
    }
}

void WaveSpawner::notifyEnemyDied(int count) {
    m_alive = std::max(0, m_alive - std::max(0, count));
}

void WaveSpawner::loadFromJson(const nlohmann::json& j) {
    clearWaves();
    if (!j.contains("waves") || !j["waves"].is_array()) return;
    for (const auto& wj : j["waves"]) {
        WaveDef w;
        w.name = wj.value("name", "");
        w.delayBefore = wj.value("delayBefore", 3.f);
        w.waitForClear = wj.value("waitForClear", true);
        if (wj.contains("groups") && wj["groups"].is_array())
            for (const auto& gj : wj["groups"]) {
                SpawnGroup g;
                g.enemyId = gj.value("enemy", "");
                g.count = gj.value("count", 1);
                g.interval = gj.value("interval", 0.5f);
                g.delay = gj.value("delay", 0.f);
                w.groups.push_back(g);
            }
        m_waves.push_back(w);
    }
}

// ============================================================================
// TurnManager
// ============================================================================
int TurnManager::findIndex(const std::string& id) const {
    for (size_t i = 0; i < m_actors.size(); ++i)
        if (m_actors[i].id == id) return (int)i;
    return -1;
}

int TurnManager::aliveTeams(int* lastTeam) const {
    std::unordered_set<int> teams;
    for (const auto& a : m_actors) if (a.alive) teams.insert(a.team);
    if (lastTeam) *lastTeam = teams.size() == 1 ? *teams.begin() : -1;
    return (int)teams.size();
}

void TurnManager::addActor(const Actor& a) {
    if (findIndex(a.id) >= 0) return;
    if (!m_active) { m_actors.push_back(a); return; }
    // en combat : insere selon l'initiative, apres l'acteur courant si egalite
    std::string curId = m_actors.empty() ? "" : m_actors[m_current].id;
    size_t pos = m_actors.size();
    for (size_t i = 0; i < m_actors.size(); ++i)
        if (m_actors[i].initiative < a.initiative) { pos = i; break; }
    m_actors.insert(m_actors.begin() + pos, a);
    int ci = findIndex(curId);
    if (ci >= 0) m_current = (size_t)ci;
}

void TurnManager::removeActor(const std::string& id) {
    int i = findIndex(id);
    if (i < 0) return;
    bool wasCurrent = m_active && (size_t)i == m_current;
    m_actors.erase(m_actors.begin() + i);
    if (m_actors.empty()) { if (m_active) end(); return; }
    if ((size_t)i < m_current) --m_current;
    if (m_active) {
        if (wasCurrent) {
            // l'acteur suivant a pris l'index courant : on commence son tour
            if (m_current >= m_actors.size()) { m_current = 0; ++m_round; if (m_onRoundStart) m_onRoundStart(m_round); }
            checkEnd();
            if (!m_active) return;
            // les morts ne jouent pas : on passe au prochain vivant
            for (size_t step = 0; step < m_actors.size() && !m_actors[m_current].alive; ++step) {
                if (++m_current >= m_actors.size()) {
                    m_current = 0; ++m_round;
                    if (m_onRoundStart) m_onRoundStart(m_round);
                    if (!m_active) return;
                }
            }
            beginTurn();
        } else {
            checkEnd();
        }
    }
}

void TurnManager::setAlive(const std::string& id, bool alive) {
    int i = findIndex(id);
    if (i < 0 || m_actors[i].alive == alive) return;
    m_actors[i].alive = alive;
    if (!m_active) return;
    checkEnd();
    if (m_active && !alive && (size_t)i == m_current) endTurn();   // meurt pendant son tour
}

void TurnManager::checkEnd() {
    if (!m_active) return;
    int last = -1;
    int n = aliveTeams(&last);
    if (n <= 1) {
        m_active = false;
        if (m_onCombatEnd) m_onCombatEnd(n == 1 ? last : -1);
    }
}

void TurnManager::start() {
    std::stable_sort(m_actors.begin(), m_actors.end(),
                     [](const Actor& a, const Actor& b) { return a.initiative > b.initiative; });
    m_round = 1; m_current = 0; m_active = !m_actors.empty();
    if (!m_active) return;
    checkEnd();
    if (!m_active) return;
    if (m_onRoundStart) m_onRoundStart(m_round);
    if (!m_active || m_actors.empty()) return;
    // premier acteur vivant
    size_t guard = 0;
    while (!m_actors[m_current].alive && guard++ < m_actors.size()) m_current = (m_current + 1) % m_actors.size();
    beginTurn();
}

void TurnManager::beginTurn() {
    m_ap = m_actors[m_current].maxAP;
    if (m_onTurnStart) m_onTurnStart(m_actors[m_current], m_round);
}

void TurnManager::endTurn() {
    if (!m_active || m_actors.empty()) return;
    const Actor endingActor = m_actors[m_current];
    const int endingRound = m_round;
    if (m_onTurnEnd) m_onTurnEnd(endingActor);
    if (!m_active || m_actors.empty() || m_current >= m_actors.size()) return;
    if (m_round != endingRound || m_actors[m_current].id != endingActor.id) return;
    size_t n = m_actors.size();
    for (size_t step = 0; step < n; ++step) {
        ++m_current;
        if (m_current >= n) {
            m_current = 0; ++m_round;
            const int newRound = m_round;
            const std::string firstActorId = m_actors[m_current].id;
            if (m_onRoundStart) m_onRoundStart(m_round);
            if (!m_active || m_actors.empty() || m_current >= m_actors.size()) return;
            if (m_round != newRound || m_actors[m_current].id != firstActorId) return;
            n = m_actors.size();
        }
        if (m_actors[m_current].alive) break;
    }
    beginTurn();
}

void TurnManager::end() { m_active = false; }

bool TurnManager::spendAP(int n) {
    if (!m_active || n < 0 || n > m_ap) return false;
    m_ap -= n;
    return true;
}

const TurnManager::Actor* TurnManager::current() const {
    return (m_active && m_current < m_actors.size()) ? &m_actors[m_current] : nullptr;
}

bool TurnManager::isCurrent(const std::string& id) const {
    const Actor* c = current();
    return c && c->id == id;
}

std::vector<std::string> TurnManager::order() const {
    std::vector<std::string> out;
    size_t n = m_actors.size();
    for (size_t k = 0; k < n; ++k) {
        const Actor& a = m_actors[(m_current + k) % n];
        if (a.alive) out.push_back(a.id);
    }
    return out;
}

// ============================================================================
// GameClock
// ============================================================================
void GameClock::setCalendar(int daysPerMonth, int monthsPerYear, int monthsPerSeason) {
    m_daysPerMonth = std::max(1, daysPerMonth);
    m_monthsPerYear = std::max(1, monthsPerYear);
    m_monthsPerSeason = std::max(1, monthsPerSeason);
}

void GameClock::setPhaseHours(float dawn, float day, float dusk, float night) {
    m_dawn = dawn; m_dayStart = day; m_dusk = dusk; m_night = night;
    m_phase = computePhase();
}

DayPhase GameClock::computePhase() const {
    float h = (float)m_hour;
    if (h >= m_night || h < m_dawn) return DayPhase::Night;
    if (h < m_dayStart) return DayPhase::Dawn;
    if (h < m_dusk) return DayPhase::Day;
    return DayPhase::Dusk;
}

void GameClock::setTime(float hour, int day) {
    m_hour = std::fmod(std::fmod((double)hour, 24.0) + 24.0, 24.0);
    if (day >= 1) m_day = day;
    m_phase = computePhase();
    for (auto& d : m_daily) d.lastDay = (m_hour >= d.hour) ? m_day : -1;   // pas de declenchement retroactif
}

void GameClock::addDailyEvent(float hour, std::function<void()> fn) {
    Daily d; d.hour = hour; d.fn = std::move(fn);
    d.lastDay = (m_hour >= hour) ? m_day : -1;
    m_daily.push_back(std::move(d));
}

float GameClock::daylight() const {
    // meme courbe que LightSystem : 0 a minuit, 1 a midi
    return 0.5f - 0.5f * std::cos((float)(m_hour / 24.0) * 2.f * 3.14159265f);
}

std::string GameClock::timeString() const {
    int h = (int)m_hour;
    int m = (int)((m_hour - h) * 60.0);
    char buf[16];
    std::snprintf(buf, sizeof(buf), "%02d:%02d", h, m);
    return buf;
}

void GameClock::update(float dt) {
    if (m_paused || !std::isfinite(dt) || dt <= 0.f || !std::isfinite(m_timeScale)) return;
    double advance = (double)dt * m_timeScale / 3600.0;       // en heures de jeu
    // avance par pas d'au plus 1 h pour ne rater ni heure, ni evenement, ni changement de jour
    while (advance > 0.0) {
        double step = std::min(advance, 1.0);
        advance -= step;
        int prevHour = (int)m_hour;
        m_hour += step;
        bool newDay = false;
        if (m_hour >= 24.0) { m_hour -= 24.0; ++m_day; newDay = true; }
        if (newDay) {
            for (auto& d : m_daily) d.lastDay = -1;
            if (m_onDay) m_onDay(m_day);
        }
        if ((int)m_hour != prevHour || newDay) { if (m_onHour) m_onHour((int)m_hour); }
        DayPhase p = computePhase();
        if (p != m_phase) { m_phase = p; if (m_onPhase) m_onPhase(p); }
        for (size_t i = 0; i < m_daily.size(); ++i) {
            if (m_daily[i].lastDay != m_day && m_hour >= m_daily[i].hour) {
                m_daily[i].lastDay = m_day;
                auto fn = m_daily[i].fn;
                if (fn) fn();
            }
        }
    }
}

nlohmann::json GameClock::toJson() const {
    return {{"hour", m_hour}, {"day", m_day}, {"timeScale", m_timeScale}};
}

void GameClock::fromJson(const nlohmann::json& j) {
    m_timeScale = j.value("timeScale", m_timeScale);
    setTime(j.value("hour", 8.f), j.value("day", 1));
}

// ============================================================================
// TriggerSystem
// ============================================================================
bool TriggerSystem::contains(const TriggerZone& z, sf::Vector2f p) {
    if (z.radius > 0.f) {
        float dx = p.x - z.center.x, dy = p.y - z.center.y;
        return dx * dx + dy * dy <= z.radius * z.radius;
    }
    return z.rect.contains(p);
}

void TriggerSystem::addZone(const TriggerZone& z) {
    removeZone(z.id);
    State s; s.zone = z;
    m_zones.push_back(std::move(s));
}

void TriggerSystem::removeZone(const std::string& id) {
    m_zones.erase(std::remove_if(m_zones.begin(), m_zones.end(),
                  [&](const State& s) { return s.zone.id == id; }), m_zones.end());
}

void TriggerSystem::setEnabled(const std::string& id, bool e) {
    for (auto& s : m_zones) if (s.zone.id == id) { s.zone.enabled = e; if (!e) s.inside.clear(); }
}

bool TriggerSystem::isInside(const std::string& zoneId, const std::string& occupantId) const {
    for (const auto& s : m_zones)
        if (s.zone.id == zoneId) return s.inside.count(occupantId) > 0;
    return false;
}

void TriggerSystem::update(float dt, const std::vector<Occupant>& occupants) {
    // Copie des ids : les callbacks peuvent ajouter/supprimer des zones
    std::vector<std::string> ids;
    ids.reserve(m_zones.size());
    for (const auto& s : m_zones) ids.push_back(s.zone.id);

    for (const auto& zid : ids) {
        auto find = [&]() -> State* {
            for (auto& s : m_zones) if (s.zone.id == zid) return &s;
            return nullptr;
        };
        State* s = find();
        if (!s || !s->zone.enabled) continue;
        if (s->cooldownLeft > 0.f) s->cooldownLeft = std::max(0.f, s->cooldownLeft - dt);

        std::unordered_set<std::string> now;
        for (const auto& o : occupants) {
            if (!s->zone.filterPrefix.empty() && o.id.rfind(s->zone.filterPrefix, 0) != 0) continue;
            if (contains(s->zone, o.position)) now.insert(o.id);
        }
        // sorties
        std::vector<std::string> left;
        for (const auto& id : s->inside) if (!now.count(id)) left.push_back(id);
        TriggerZone zoneCopy = s->zone;
        for (const auto& id : left) {
            if (State* t = find()) t->inside.erase(id);
            if (m_onExit) m_onExit(zoneCopy, id);
        }
        // entrees
        for (const auto& id : now) {
            State* t = find();
            if (!t || !t->zone.enabled) break;
            if (t->inside.count(id)) continue;
            if (t->cooldownLeft > 0.f) continue;        // reste "dehors" : reessaiera quand le delai est fini
            t->inside.insert(id);
            t->cooldownLeft = t->zone.cooldown;
            bool once = t->zone.once;
            zoneCopy = t->zone;
            if (m_onEnter) m_onEnter(zoneCopy, id);
            if (once) { if (State* u = find()) { u->zone.enabled = false; u->inside.clear(); } break; }
        }
        // presence
        if (State* t = find()) {
            if (t->zone.enabled && m_onStay) {
                zoneCopy = t->zone;
                std::vector<std::string> stay(t->inside.begin(), t->inside.end());
                for (const auto& id : stay) m_onStay(zoneCopy, id);
            }
        }
    }
}

// ============================================================================
// CheckpointManager
// ============================================================================
bool CheckpointManager::activate(const std::string& id) {
    auto it = m_points.find(id);
    if (it == m_points.end()) return false;
    bool changed = m_active != id;
    m_active = id;
    if (changed && m_onActivated) m_onActivated(it->second);
    return true;
}

const CheckpointManager::Checkpoint* CheckpointManager::active() const {
    auto it = m_points.find(m_active);
    return it == m_points.end() ? nullptr : &it->second;
}

sf::Vector2f CheckpointManager::respawnPosition(sf::Vector2f fallback) const {
    const Checkpoint* c = active();
    return c ? c->position : fallback;
}

nlohmann::json CheckpointManager::toJson() const { return {{"active", m_active}}; }

void CheckpointManager::fromJson(const nlohmann::json& j) {
    std::string a = j.value("active", "");
    m_active = m_points.count(a) ? a : "";     // ignore un checkpoint qui n'existe plus
}

// ============================================================================
// VarCondition
// ============================================================================
bool VarCondition::check(const win::VariableStore& vars) const {
    const double v = vars.number(key);
    switch (op) {
        case Op::Equal:        return v == value;
        case Op::NotEqual:     return v != value;
        case Op::Less:         return v < value;
        case Op::LessEqual:    return v <= value;
        case Op::Greater:      return v > value;
        case Op::GreaterEqual: return v >= value;
    }
    return false;
}

// ============================================================================
// Schedule
// ============================================================================
bool ScheduleEntry::covers(int day, float hour) const {
    if (!inHourWindow(hour, startHour, endHour)) return false;
    if (weekDays.empty()) return true;
    const int startDay = (startHour > endHour && hour < endHour) ? day - 1 : day;
    const int wd = ((startDay - 1) % 7 + 7) % 7;
    return std::find(weekDays.begin(), weekDays.end(), wd) != weekDays.end();
}

nlohmann::json ScheduleEntry::toJson() const {
    return {{"id", id}, {"owner", owner}, {"activity", activity}, {"location", location},
            {"start", startHour}, {"end", endHour}, {"weekDays", weekDays}, {"priority", priority}};
}

ScheduleEntry ScheduleEntry::fromJson(const nlohmann::json& j) {
    ScheduleEntry e;
    e.id = j.value("id", "");
    e.owner = j.value("owner", "");
    e.activity = j.value("activity", "");
    e.location = j.value("location", "");
    e.startHour = j.value("start", 0.f);
    e.endHour = j.value("end", 24.f);
    e.weekDays = j.value("weekDays", std::vector<int>{});
    e.priority = j.value("priority", 0);
    return e;
}

const ScheduleEntry* Schedule::find(const std::string& owner, const std::string& id) const {
    for (const auto& e : m_entries)
        if (e.owner == owner && e.id == id) return &e;
    return nullptr;
}

void Schedule::add(const ScheduleEntry& entry) {
    for (auto& e : m_entries)
        if (e.owner == entry.owner && e.id == entry.id) { e = entry; return; }
    m_entries.push_back(entry);
}

void Schedule::remove(const std::string& owner, const std::string& id) {
    m_entries.erase(std::remove_if(m_entries.begin(), m_entries.end(),
                    [&](const ScheduleEntry& e) { return e.owner == owner && e.id == id; }), m_entries.end());
    auto it = m_current.find(owner);
    if (it != m_current.end() && it->second == id) m_current.erase(it);
}

const ScheduleEntry* Schedule::current(const std::string& owner, int day, float hour) const {
    const ScheduleEntry* best = nullptr;
    for (const auto& e : m_entries)
        if (e.owner == owner && e.covers(day, hour) && (!best || e.priority > best->priority)) best = &e;
    return best;
}

void Schedule::update(const GameClock& clock) {
    std::vector<std::string> owners;
    for (const auto& e : m_entries)
        if (std::find(owners.begin(), owners.end(), e.owner) == owners.end()) owners.push_back(e.owner);
    for (const auto& owner : owners) {
        const ScheduleEntry* now = current(owner, clock.day(), clock.hour());
        const std::string id = now ? now->id : "";
        const std::string previous = m_current[owner];
        if (previous == id) continue;
        m_current[owner] = id;
        // copies : un callback peut modifier le planning
        const ScheduleEntry* old = find(owner, previous);
        const ScheduleEntry oldCopy = old ? *old : ScheduleEntry{};
        const ScheduleEntry newCopy = now ? *now : ScheduleEntry{};
        if (old && m_onEnd) m_onEnd(oldCopy);
        if (!id.empty() && m_onStart) m_onStart(newCopy);
    }
}

nlohmann::json Schedule::toJson() const {
    nlohmann::json j{{"entries", nlohmann::json::array()}, {"current", m_current}};
    for (const auto& e : m_entries) j["entries"].push_back(e.toJson());
    return j;
}

void Schedule::fromJson(const nlohmann::json& j) {
    m_entries.clear();
    m_current.clear();
    if (j.contains("entries"))
        for (const auto& e : j["entries"]) add(ScheduleEntry::fromJson(e));
    if (j.contains("current")) m_current = j["current"].get<std::unordered_map<std::string, std::string>>();
}

// ============================================================================
// EventDirector
// ============================================================================
void EventDirector::add(const DirectedEvent& event) {
    for (auto& e : m_events)
        if (e.id == event.id) { e = event; return; }
    m_events.push_back(event);
}

void EventDirector::remove(const std::string& id) {
    m_events.erase(std::remove_if(m_events.begin(), m_events.end(),
                   [&](const DirectedEvent& e) { return e.id == id; }), m_events.end());
}

bool EventDirector::eligible(const DirectedEvent& e, double now, const win::VariableStore& vars) const {
    const int day = (int)std::floor(now / 24.0) + 1;
    const float hour = (float)std::fmod(now, 24.0);
    if (day < e.minDay || !inHourWindow(hour, e.fromHour, e.toHour)) return false;
    auto it = m_runtime.find(e.id);
    if (it != m_runtime.end()) {
        if (e.maxTimes > 0 && it->second.times >= e.maxTimes) return false;
        if (now - it->second.lastFired < e.cooldownHours) return false;
    }
    for (const auto& c : e.conditions)
        if (!c.check(vars)) return false;
    return !e.condition || e.condition();
}

void EventDirector::update(double now, const win::VariableStore& vars) {
    const double slot = std::floor(now / m_interval);
    if (slot == m_lastSlot) return;
    m_lastSlot = slot;

    std::uniform_real_distribution<float> roll(0.f, 1.f);
    std::vector<std::string> fired;
    std::vector<std::string> groups;                       // ordre d'ajout : reproductible
    std::unordered_map<std::string, std::vector<const DirectedEvent*>> candidates;
    for (const auto& e : m_events) {
        if (!eligible(e, now, vars) || roll(m_rng) >= e.chance) continue;
        if (e.group.empty()) { fired.push_back(e.id); continue; }
        if (!candidates.count(e.group)) groups.push_back(e.group);
        candidates[e.group].push_back(&e);
    }
    for (const auto& g : groups) {
        std::vector<double> weights;
        for (const auto* e : candidates[g]) weights.push_back(std::max(0.f, e->weight));
        if (std::all_of(weights.begin(), weights.end(), [](double w) { return w <= 0.0; })) continue;
        std::discrete_distribution<size_t> pick(weights.begin(), weights.end());
        fired.push_back(candidates[g][pick(m_rng)]->id);
    }
    for (const auto& id : fired) trigger(id, now);
}

bool EventDirector::trigger(const std::string& id, double now) {
    auto it = std::find_if(m_events.begin(), m_events.end(), [&](const DirectedEvent& e) { return e.id == id; });
    if (it == m_events.end()) return false;
    const std::string copy = id;
    const auto action = it->action;        // copie : l'action peut ajouter/retirer des evenements
    Runtime& r = m_runtime[copy];
    ++r.times;
    r.lastFired = now;
    if (action) action();
    if (m_onTriggered) m_onTriggered(copy);
    if (m_bus) m_bus->publishGeneric(FlowEventTriggered{copy});
    return true;
}

int EventDirector::timesTriggered(const std::string& id) const {
    auto it = m_runtime.find(id);
    return it == m_runtime.end() ? 0 : it->second.times;
}

nlohmann::json EventDirector::toJson() const {
    nlohmann::json j{{"lastSlot", m_lastSlot}, {"events", nlohmann::json::object()}};
    for (const auto& [id, r] : m_runtime) j["events"][id] = {{"times", r.times}, {"last", r.lastFired}};
    return j;
}

void EventDirector::fromJson(const nlohmann::json& j) {
    m_runtime.clear();
    m_lastSlot = j.value("lastSlot", -1.0e18);
    if (!j.contains("events")) return;
    for (auto& [id, r] : j["events"].items())
        m_runtime[id] = {r.value("times", 0), r.value("last", -1.0e18)};
}

// ============================================================================
// RelationshipGraph
// ============================================================================
void RelationshipGraph::setLimits(float minValue, float maxValue) {
    m_min = std::min(minValue, maxValue);
    m_max = std::max(minValue, maxValue);
}

float RelationshipGraph::get(const std::string& from, const std::string& to, const std::string& kind,
                             float fallback) const {
    auto a = m_edges.find(from);
    if (a == m_edges.end()) return fallback;
    auto b = a->second.find(to);
    if (b == a->second.end()) return fallback;
    auto k = b->second.find(kind);
    return k == b->second.end() ? fallback : k->second;
}

void RelationshipGraph::set(const std::string& from, const std::string& to, const std::string& kind, float value) {
    const float old = get(from, to, kind);
    const float v = std::max(m_min, std::min(m_max, value));
    m_edges[from][to][kind] = v;
    if (m_onChanged && old != v) m_onChanged(from, to, kind, old, v);
}

float RelationshipGraph::modify(const std::string& from, const std::string& to, const std::string& kind, float delta) {
    set(from, to, kind, get(from, to, kind) + delta);
    return get(from, to, kind);
}

void RelationshipGraph::modifyMutual(const std::string& a, const std::string& b, const std::string& kind, float delta) {
    modify(a, b, kind, delta);
    modify(b, a, kind, delta);
}

std::vector<std::string> RelationshipGraph::related(const std::string& from, const std::string& kind,
                                                    float minValue) const {
    std::vector<std::pair<float, std::string>> found;
    auto a = m_edges.find(from);
    if (a != m_edges.end())
        for (const auto& [to, kinds] : a->second) {
            auto k = kinds.find(kind);
            if (k != kinds.end() && k->second >= minValue) found.emplace_back(k->second, to);
        }
    std::sort(found.begin(), found.end(), [](const auto& x, const auto& y) {
        return x.first != y.first ? x.first > y.first : x.second < y.second;
    });
    std::vector<std::string> out;
    for (auto& f : found) out.push_back(std::move(f.second));
    return out;
}

void RelationshipGraph::removeEntity(const std::string& id) {
    m_edges.erase(id);
    for (auto& [from, targets] : m_edges) targets.erase(id);
}

nlohmann::json RelationshipGraph::toJson() const {
    return {{"min", m_min}, {"max", m_max}, {"edges", m_edges}};
}

void RelationshipGraph::fromJson(const nlohmann::json& j) {
    m_min = j.value("min", -100.f);
    m_max = j.value("max", 100.f);
    m_edges.clear();
    if (j.contains("edges")) m_edges = j["edges"].get<decltype(m_edges)>();
}

}  // namespace win::Flow
