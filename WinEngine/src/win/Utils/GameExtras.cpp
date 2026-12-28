#include "win/Utils/GameExtras.hpp"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <fstream>

namespace win::Extras {

namespace {
constexpr float kPi = 3.14159265358979f;
float toRad(float d) { return d * kPi / 180.f; }
float toDeg(float r) { return r * 180.f / kPi; }
float lengthOf(sf::Vector2f v) { return std::sqrt(v.x * v.x + v.y * v.y); }
}

// ============================================================================
// SettingsManager
// ============================================================================
SettingsManager::Value SettingsManager::clampTo(const Entry& e, Value v) {
    if (!e.bounded) return v;
    if (auto* i = std::get_if<int>(&v)) return std::clamp(*i, (int)e.minV, (int)e.maxV);
    if (auto* f = std::get_if<float>(&v)) return std::clamp(*f, e.minV, e.maxV);
    return v;
}

bool SettingsManager::assign(const std::string& key, Value v) {
    auto it = m_entries.find(key);
    if (it == m_entries.end() || it->second.value.index() != v.index()) return false;
    v = clampTo(it->second, v);
    if (it->second.value == v) return true;
    it->second.value = v;
    m_dirty = true;
    if (m_onChanged) m_onChanged(key);
    return true;
}

void SettingsManager::defineBool(const std::string& key, bool def) { m_entries[key] = Entry{def, def, 0, 0, false}; }
void SettingsManager::defineInt(const std::string& key, int def, int lo, int hi) {
    if (hi < lo) std::swap(lo, hi);
    Entry e{Value(std::clamp(def, lo, hi)), Value(std::clamp(def, lo, hi)), (float)lo, (float)hi, true};
    m_entries[key] = e;
}
void SettingsManager::defineFloat(const std::string& key, float def, float lo, float hi) {
    if (hi < lo) std::swap(lo, hi);
    Entry e{Value(std::clamp(def, lo, hi)), Value(std::clamp(def, lo, hi)), lo, hi, true};
    m_entries[key] = e;
}
void SettingsManager::defineString(const std::string& key, const std::string& def) { m_entries[key] = Entry{def, def, 0, 0, false}; }

bool SettingsManager::getBool(const std::string& key, bool fb) const {
    auto it = m_entries.find(key);
    if (it != m_entries.end()) if (auto* v = std::get_if<bool>(&it->second.value)) return *v;
    return fb;
}
int SettingsManager::getInt(const std::string& key, int fb) const {
    auto it = m_entries.find(key);
    if (it != m_entries.end()) if (auto* v = std::get_if<int>(&it->second.value)) return *v;
    return fb;
}
float SettingsManager::getFloat(const std::string& key, float fb) const {
    auto it = m_entries.find(key);
    if (it != m_entries.end()) if (auto* v = std::get_if<float>(&it->second.value)) return *v;
    return fb;
}
std::string SettingsManager::getString(const std::string& key, const std::string& fb) const {
    auto it = m_entries.find(key);
    if (it != m_entries.end()) if (auto* v = std::get_if<std::string>(&it->second.value)) return *v;
    return fb;
}

bool SettingsManager::setBool(const std::string& k, bool v) { return assign(k, Value(v)); }
bool SettingsManager::setInt(const std::string& k, int v) { return assign(k, Value(v)); }
bool SettingsManager::setFloat(const std::string& k, float v) { return assign(k, Value(v)); }
bool SettingsManager::setString(const std::string& k, const std::string& v) { return assign(k, Value(v)); }

bool SettingsManager::setFromString(const std::string& key, const std::string& text) {
    auto it = m_entries.find(key);
    if (it == m_entries.end()) return false;
    try {
        switch (it->second.value.index()) {
            case 0: {
                std::string t; for (char c : text) t += (char)std::tolower((unsigned char)c);
                if (t == "true" || t == "1" || t == "on" || t == "yes" || t == "oui") return setBool(key, true);
                if (t == "false" || t == "0" || t == "off" || t == "no" || t == "non") return setBool(key, false);
                return false;
            }
            case 1: { size_t n = 0; int v = std::stoi(text, &n); return n == text.size() && setInt(key, v); }
            case 2: { size_t n = 0; float v = std::stof(text, &n); return n == text.size() && setFloat(key, v); }
            default: return setString(key, text);
        }
    } catch (...) { return false; }
}

std::string SettingsManager::toString(const std::string& key) const {
    auto it = m_entries.find(key);
    if (it == m_entries.end()) return "";
    const Value& v = it->second.value;
    if (auto* b = std::get_if<bool>(&v)) return *b ? "true" : "false";
    if (auto* i = std::get_if<int>(&v)) return std::to_string(*i);
    if (auto* f = std::get_if<float>(&v)) { std::string s = std::to_string(*f); s.erase(s.find_last_not_of('0') + 1); if (!s.empty() && s.back() == '.') s += '0'; return s; }
    return std::get<std::string>(v);
}

void SettingsManager::reset(const std::string& key) {
    auto it = m_entries.find(key);
    if (it != m_entries.end()) assign(key, it->second.def);
}
void SettingsManager::resetAll() { for (auto& [k, e] : m_entries) assign(k, e.def); }

std::vector<std::string> SettingsManager::keys(const std::string& prefix) const {
    std::vector<std::string> out;
    for (const auto& [k, e] : m_entries) if (k.rfind(prefix, 0) == 0) out.push_back(k);
    return out;
}

nlohmann::json SettingsManager::toJson() const {
    nlohmann::json j = nlohmann::json::object();
    for (const auto& [k, e] : m_entries) std::visit([&](auto&& v) { j[k] = v; }, e.value);
    return j;
}

void SettingsManager::fromJson(const nlohmann::json& j) {
    if (!j.is_object()) return;
    for (auto& [k, e] : m_entries) {
        if (!j.contains(k)) continue;
        const auto& v = j[k];
        switch (e.value.index()) {
            case 0: if (v.is_boolean()) assign(k, Value(v.get<bool>())); break;
            case 1: if (v.is_number_integer()) assign(k, Value(v.get<int>())); break;
            case 2: if (v.is_number()) assign(k, Value(v.get<float>())); break;
            default: if (v.is_string()) assign(k, Value(v.get<std::string>()));
        }
    }
    m_dirty = false;
}

bool SettingsManager::save(const std::string& path) {
    std::ofstream f(path);
    if (!f) return false;
    f << toJson().dump(2);
    if (!f.good()) return false;
    m_dirty = false;
    return true;
}

bool SettingsManager::load(const std::string& path) {
    std::ifstream f(path);
    if (!f) return false;
    auto j = nlohmann::json::parse(f, nullptr, false);
    if (j.is_discarded()) return false;
    fromJson(j);
    return true;
}

// ============================================================================
// DevConsole
// ============================================================================
DevConsole::DevConsole() {
    registerCommand("help", "help [commande] : liste les commandes", [this](const std::vector<std::string>& a) {
        std::string out;
        if (!a.empty()) {
            auto it = m_commands.find(a[0]);
            return it == m_commands.end() ? "commande inconnue : " + a[0] : it->second.help;
        }
        for (const auto& [n, c] : m_commands) out += n + " - " + c.help + "\n";
        if (!out.empty()) out.pop_back();
        return out;
    });
    registerCommand("echo", "echo <texte>", [](const std::vector<std::string>& a) {
        std::string out;
        for (size_t i = 0; i < a.size(); ++i) out += (i ? " " : "") + a[i];
        return out;
    });
    registerCommand("clear", "vide le journal", [this](const std::vector<std::string>&) { m_log.clear(); return std::string(); });
    registerCommand("get", "get <cle> : valeur d'une option", [this](const std::vector<std::string>& a) {
        if (!m_settings) return std::string("pas d'options liees");
        if (a.size() != 1) return std::string("usage : get <cle>");
        return m_settings->has(a[0]) ? a[0] + " = " + m_settings->toString(a[0]) : "option inconnue : " + a[0];
    });
    registerCommand("set", "set <cle> <valeur> : change une option", [this](const std::vector<std::string>& a) {
        if (!m_settings) return std::string("pas d'options liees");
        if (a.size() != 2) return std::string("usage : set <cle> <valeur>");
        if (!m_settings->has(a[0])) return "option inconnue : " + a[0];
        if (!m_settings->setFromString(a[0], a[1])) return "valeur invalide : " + a[1];
        return a[0] + " = " + m_settings->toString(a[0]);
    });
    registerCommand("settings", "settings [prefixe] : liste les options", [this](const std::vector<std::string>& a) {
        if (!m_settings) return std::string("pas d'options liees");
        std::string out;
        for (const auto& k : m_settings->keys(a.empty() ? "" : a[0])) out += k + " = " + m_settings->toString(k) + "\n";
        if (!out.empty()) out.pop_back();
        return out;
    });
}

void DevConsole::registerCommand(const std::string& name, const std::string& help, Command fn) {
    m_commands[name] = Cmd{help, std::move(fn)};
}

void DevConsole::print(const std::string& s) {
    m_log.push_back(s);
    if (m_log.size() > m_maxLog) m_log.erase(m_log.begin(), m_log.begin() + (m_log.size() - m_maxLog));
}

std::vector<std::string> DevConsole::tokenize(const std::string& line) {
    std::vector<std::string> out;
    std::string cur;
    bool inQuote = false, has = false;
    for (size_t i = 0; i < line.size(); ++i) {
        char c = line[i];
        if (inQuote) {
            if (c == '\\' && i + 1 < line.size() && (line[i + 1] == '"' || line[i + 1] == '\\')) cur += line[++i];
            else if (c == '"') inQuote = false;
            else cur += c;
        } else if (c == '"') { inQuote = true; has = true; }
        else if (std::isspace((unsigned char)c)) { if (has || !cur.empty()) { out.push_back(cur); cur.clear(); has = false; } }
        else cur += c;
    }
    if (has || !cur.empty()) out.push_back(cur);
    return out;
}

std::string DevConsole::execute(const std::string& line) {
    auto tokens = tokenize(line);
    if (tokens.empty()) return "";
    if (m_history.empty() || m_history.back() != line) m_history.push_back(line);
    m_historyPos = (int)m_history.size();
    print("> " + line);
    std::string name = tokens.front();
    tokens.erase(tokens.begin());
    std::string out;
    auto it = m_commands.find(name);
    if (it == m_commands.end()) out = "commande inconnue : " + name;
    else {
        Command fn = it->second.fn;           // copie : la commande peut se desenregistrer elle-meme
        try { out = fn(tokens); }
        catch (const std::exception& e) { out = std::string("erreur : ") + e.what(); }
        catch (...) { out = "erreur inconnue"; }
    }
    if (!out.empty()) print(out);
    return out;
}

std::vector<std::string> DevConsole::complete(const std::string& prefix) const {
    std::vector<std::string> out;
    for (const auto& [n, c] : m_commands) if (n.rfind(prefix, 0) == 0) out.push_back(n);
    return out;
}

std::string DevConsole::historyPrev() {
    if (m_history.empty()) return "";
    if (m_historyPos > 0) --m_historyPos;
    return m_history[m_historyPos];
}

std::string DevConsole::historyNext() {
    if (m_history.empty()) return "";
    if (m_historyPos < (int)m_history.size() - 1) { ++m_historyPos; return m_history[m_historyPos]; }
    m_historyPos = (int)m_history.size();
    return "";
}

// ============================================================================
// BulletSpawner
// ============================================================================
void BulletSpawner::emit(const sf::Vector2f& origin, const BulletPattern& p, float aimDeg, float spin) {
    int n = std::max(1, p.count);
    float base = aimDeg + p.angleOffsetDeg + spin;
    for (int i = 0; i < n; ++i) {
        if (m_bullets.size() >= m_maxBullets) return;
        float a = base;
        if (n > 1) {
            if (p.spreadDeg >= 360.f) a += 360.f * i / n;
            else a += -p.spreadDeg * 0.5f + p.spreadDeg * i / (n - 1);
        }
        float speed = p.speed + p.speedStep * i;
        Bullet b;
        b.position = origin;
        b.velocity = {std::cos(toRad(a)) * speed, std::sin(toRad(a)) * speed};
        b.radius = p.radius; b.damage = p.damage; b.life = p.life; b.team = p.team;
        b.type = p.type; b.homingTurnRate = p.homingTurnRate;
        m_bullets.push_back(std::move(b));
    }
}

void BulletSpawner::fire(sf::Vector2f origin, float aimDeg, const BulletPattern& p) { emit(origin, p, aimDeg, 0.f); }

void BulletSpawner::fireAt(sf::Vector2f origin, sf::Vector2f target, const BulletPattern& p) {
    emit(origin, p, toDeg(std::atan2(target.y - origin.y, target.x - origin.x)), 0.f);
}

void BulletSpawner::addEmitter(const std::string& id, sf::Vector2f origin, const BulletPattern& p, float interval,
                               int bursts, bool aim, float baseAngle) {
    removeEmitter(id);
    Emitter e;
    e.id = id; e.origin = origin; e.pattern = p; e.interval = std::max(0.005f, interval);
    e.burstsLeft = bursts; e.timer = e.interval; e.aimAtTarget = aim; e.baseAngleDeg = baseAngle;
    m_emitters.push_back(std::move(e));
}

void BulletSpawner::moveEmitter(const std::string& id, sf::Vector2f origin) {
    for (auto& e : m_emitters) if (e.id == id) e.origin = origin;
}

void BulletSpawner::removeEmitter(const std::string& id) {
    m_emitters.erase(std::remove_if(m_emitters.begin(), m_emitters.end(),
                     [&](const Emitter& e) { return e.id == id; }), m_emitters.end());
}

void BulletSpawner::update(float dt, const sf::Vector2f& bmin, const sf::Vector2f& bmax) {
    // emetteurs
    for (auto& e : m_emitters) {
        e.timer += dt;
        int guard = 0;
        while (e.timer >= e.interval && e.burstsLeft != 0 && guard++ < 100) {
            e.timer -= e.interval;
            float aim = e.baseAngleDeg;
            sf::Vector2f t;
            if (e.aimAtTarget && m_target && m_target(t)) aim = toDeg(std::atan2(t.y - e.origin.y, t.x - e.origin.x));
            emit(e.origin, e.pattern, aim, e.spin);
            e.spin += e.pattern.spinPerBurstDeg;
            if (e.burstsLeft > 0) --e.burstsLeft;
        }
    }
    m_emitters.erase(std::remove_if(m_emitters.begin(), m_emitters.end(),
                     [](const Emitter& e) { return e.burstsLeft == 0; }), m_emitters.end());

    // projectiles
    sf::Vector2f tgt; bool hasTarget = m_target && m_target(tgt);
    size_t w = 0;
    for (size_t i = 0; i < m_bullets.size(); ++i) {
        Bullet& b = m_bullets[i];
        b.life -= dt;
        if (b.homingTurnRate > 0.f && hasTarget) {
            float speed = lengthOf(b.velocity);
            if (speed > 0.f) {
                float cur = toDeg(std::atan2(b.velocity.y, b.velocity.x));
                float want = toDeg(std::atan2(tgt.y - b.position.y, tgt.x - b.position.x));
                float diff = std::fmod(want - cur + 540.f, 360.f) - 180.f;
                float step = std::clamp(diff, -b.homingTurnRate * dt, b.homingTurnRate * dt);
                float a = toRad(cur + step);
                b.velocity = {std::cos(a) * speed, std::sin(a) * speed};
            }
        }
        b.position += b.velocity * dt;
        bool out = b.position.x < bmin.x || b.position.y < bmin.y || b.position.x > bmax.x || b.position.y > bmax.y;
        if (b.life <= 0.f || out) continue;
        if (w != i) m_bullets[w] = std::move(m_bullets[i]);
        ++w;
    }
    m_bullets.resize(w);
}

int BulletSpawner::collide(sf::Vector2f c, float r, int ownTeam, const std::function<void(const Bullet&)>& onHit) {
    std::vector<Bullet> hits;
    size_t w = 0;
    for (size_t i = 0; i < m_bullets.size(); ++i) {
        const Bullet& b = m_bullets[i];
        float dx = b.position.x - c.x, dy = b.position.y - c.y, rr = b.radius + r;
        if (b.team != ownTeam && dx * dx + dy * dy <= rr * rr) { hits.push_back(b); continue; }
        if (w != i) m_bullets[w] = std::move(m_bullets[i]);
        ++w;
    }
    m_bullets.resize(w);
    if (onHit) for (const auto& h : hits) onHit(h);      // callbacks apres le nettoyage : ils peuvent tirer sans casser la boucle
    return (int)hits.size();
}

// ============================================================================
// HitFeedback / Knockback
// ============================================================================
void HitFeedback::hit(float hitstop, float shakeAmp, float shakeDuration, float flashDuration) {
    m_hitstop = std::max(m_hitstop, hitstop);
    if (shakeAmp > 0.f && shakeDuration > 0.f && shakeAmp >= m_shakeAmp * (m_shakeTime / std::max(m_shakeDuration, 1e-6f))) {
        m_shakeAmp = shakeAmp; m_shakeDuration = shakeDuration; m_shakeTime = shakeDuration;
    }
    if (flashDuration > 0.f) { m_flashDuration = flashDuration; m_flash = flashDuration; }
}

void HitFeedback::slowMotion(float scale, float duration) {
    m_slowScale = std::clamp(scale, 0.f, 1.f);
    m_slowTime = std::max(0.f, duration);
}

void HitFeedback::update(float dt) {
    if (m_hitstop > 0.f) m_hitstop = std::max(0.f, m_hitstop - dt);
    if (m_slowTime > 0.f && m_hitstop <= 0.f) m_slowTime = std::max(0.f, m_slowTime - dt);   // le ralenti attend la fin du hitstop
    if (m_flash > 0.f) m_flash = std::max(0.f, m_flash - dt);
    if (m_shakeTime > 0.f) {
        m_shakeTime = std::max(0.f, m_shakeTime - dt);
        float k = m_shakeDuration > 0.f ? m_shakeTime / m_shakeDuration : 0.f;
        auto rnd = [&] { return ((m_rng() & 0xFFFF) / 65535.f) * 2.f - 1.f; };
        m_offset = {rnd() * m_shakeAmp * k, rnd() * m_shakeAmp * k};
    } else {
        m_offset = {0.f, 0.f};
        m_shakeAmp = 0.f;
    }
}

float HitFeedback::timeScale() const {
    if (m_hitstop > 0.f) return 0.f;
    if (m_slowTime > 0.f) return m_slowScale;
    return 1.f;
}

void Knockback::apply(sf::Vector2f dir, float force, float duration, float resistance) {
    float len = lengthOf(dir);
    if (len <= 1e-6f || duration <= 0.f || force <= 0.f) return;
    float dist = force * (1.f - std::clamp(std::max(resistance, m_resistance), 0.f, 1.f));
    if (dist <= 0.f) return;
    m_duration = m_time = duration;
    m_velocity = {dir.x / len * (2.f * dist / duration), dir.y / len * (2.f * dist / duration)};   // decroissance lineaire : distance = v0*T/2
}

sf::Vector2f Knockback::update(float dt) {
    if (m_time <= 0.f || dt <= 0.f) return {0.f, 0.f};
    float step = std::min(dt, m_time);
    float t0 = m_duration - m_time, t1 = t0 + step;
    float k = (t1 - t0) - (t1 * t1 - t0 * t0) / (2.f * m_duration);
    m_time -= step;
    if (m_time <= 1e-6f) m_time = 0.f;
    return m_velocity * k;
}

// ============================================================================
// FogOfWar
// ============================================================================
FogOfWar::FogOfWar(int w, int h) : m_w(std::max(1, w)), m_h(std::max(1, h)), m_cells((size_t)m_w * m_h, FogState::Hidden) {}

FogState FogOfWar::at(int x, int y) const {
    return (x < 0 || y < 0 || x >= m_w || y >= m_h) ? FogState::Hidden : m_cells[(size_t)y * m_w + x];
}

void FogOfWar::beginFrame() {
    for (auto& c : m_cells) if (c == FogState::Visible) c = FogState::Explored;
}

bool FogOfWar::lineClear(int x0, int y0, int x1, int y1) const {
    if (!m_opaque) return true;
    int dx = std::abs(x1 - x0), dy = -std::abs(y1 - y0);
    int sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1;
    int err = dx + dy, x = x0, y = y0;
    while (!(x == x1 && y == y1)) {
        int e2 = 2 * err;
        if (e2 >= dy) { err += dy; x += sx; }
        if (e2 <= dx) { err += dx; y += sy; }
        if (x == x1 && y == y1) break;
        if (m_opaque(x, y)) return false;               // une case opaque intermediaire bloque
    }
    return true;
}

void FogOfWar::reveal(int cx, int cy, int radius) {
    if (radius < 0) return;
    for (int y = std::max(0, cy - radius); y <= std::min(m_h - 1, cy + radius); ++y)
        for (int x = std::max(0, cx - radius); x <= std::min(m_w - 1, cx + radius); ++x) {
            int dx = x - cx, dy = y - cy;
            if (dx * dx + dy * dy > radius * radius) continue;
            if (lineClear(cx, cy, x, y)) m_cells[(size_t)y * m_w + x] = FogState::Visible;
        }
}

void FogOfWar::revealAll() { std::fill(m_cells.begin(), m_cells.end(), FogState::Explored); }
void FogOfWar::reset() { std::fill(m_cells.begin(), m_cells.end(), FogState::Hidden); }

int FogOfWar::countExplored() const {
    return (int)std::count_if(m_cells.begin(), m_cells.end(), [](FogState s) { return s != FogState::Hidden; });
}

sf::Image FogOfWar::renderMinimap(const std::function<sf::Color(int, int)>& tileColor, int ppt,
                                  const std::vector<std::pair<sf::Vector2i, sf::Color>>& markers) const {
    ppt = std::max(1, ppt);
    sf::Image img(sf::Vector2u((unsigned)(m_w * ppt), (unsigned)(m_h * ppt)), sf::Color::Black);
    for (int y = 0; y < m_h; ++y)
        for (int x = 0; x < m_w; ++x) {
            FogState s = at(x, y);
            if (s == FogState::Hidden) continue;
            sf::Color c = tileColor ? tileColor(x, y) : sf::Color::White;
            if (s == FogState::Explored) c = sf::Color((std::uint8_t)(c.r / 2), (std::uint8_t)(c.g / 2), (std::uint8_t)(c.b / 2), c.a);
            for (int py = 0; py < ppt; ++py)
                for (int px = 0; px < ppt; ++px) img.setPixel({(unsigned)(x * ppt + px), (unsigned)(y * ppt + py)}, c);
        }
    for (const auto& [pos, col] : markers) {
        if (pos.x < 0 || pos.y < 0 || pos.x >= m_w || pos.y >= m_h) continue;
        for (int py = 0; py < ppt; ++py)
            for (int px = 0; px < ppt; ++px) img.setPixel({(unsigned)(pos.x * ppt + px), (unsigned)(pos.y * ppt + py)}, col);
    }
    return img;
}

nlohmann::json FogOfWar::toJson() const {
    std::string s(m_cells.size(), '0');
    for (size_t i = 0; i < m_cells.size(); ++i) if (m_cells[i] != FogState::Hidden) s[i] = '1';
    return {{"w", m_w}, {"h", m_h}, {"cells", s}};
}

void FogOfWar::fromJson(const nlohmann::json& j) {
    if (!j.is_object() || j.value("w", -1) != m_w || j.value("h", -1) != m_h) return;
    std::string s = j.value("cells", "");
    if (s.size() != m_cells.size()) return;
    for (size_t i = 0; i < s.size(); ++i) m_cells[i] = s[i] == '1' ? FogState::Explored : FogState::Hidden;
}

} // namespace win::Extras
