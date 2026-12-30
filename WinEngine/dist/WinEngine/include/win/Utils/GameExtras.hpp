#pragma once
// ============================================================================
// GameExtras : outils transversaux, independants du genre (sans rendu).
//   SettingsManager : options typees (bool/int/float/string), bornes, defauts, callbacks, JSON
//   DevConsole      : commandes de debug (parsing avec guillemets, historique, autocompletion)
//   BulletSpawner   : motifs de projectiles (rayon, spirale, eventail, vise) + emetteurs + collisions cercle
//   HitFeedback     : hitstop, tremblement d'ecran, flash, ralenti  (+ Knockback : recul des entites)
//   FogOfWar        : brouillard de guerre avec ligne de vue + image de minimap
// Rien ici ne recree un systeme existant (la reputation reste dans QuestSystem, les hitbox de combat
// dans FightingSystem) ; ces classes sont des briques que tu relies a tes entites et a ton rendu.
// ============================================================================
#include <SFML/System/Vector2.hpp>
#include <SFML/Graphics/Color.hpp>
#include <SFML/Graphics/Image.hpp>
#include <nlohmann/json.hpp>
#include <functional>
#include <map>
#include <random>
#include <string>
#include <unordered_map>
#include <variant>
#include <vector>

namespace win::Extras {

// ============================================================================
// SettingsManager
// ============================================================================
class SettingsManager {
public:
    using Value = std::variant<bool, int, float, std::string>;

private:
    struct Entry {
        Value value, def;
        float minV = 0.f, maxV = 0.f;
        bool bounded = false;
    };
    std::map<std::string, Entry> m_entries;                 // ordonne : sauvegarde stable
    std::function<void(const std::string&)> m_onChanged;
    bool m_dirty = false;

    bool assign(const std::string& key, Value v);
    static Value clampTo(const Entry& e, Value v);

public:
    void setOnChanged(std::function<void(const std::string&)> cb) { m_onChanged = std::move(cb); }

    void defineBool(const std::string& key, bool def);
    void defineInt(const std::string& key, int def, int minV, int maxV);
    void defineFloat(const std::string& key, float def, float minV, float maxV);
    void defineString(const std::string& key, const std::string& def);

    bool has(const std::string& key) const { return m_entries.count(key) > 0; }
    bool getBool(const std::string& key, bool fallback = false) const;
    int getInt(const std::string& key, int fallback = 0) const;
    float getFloat(const std::string& key, float fallback = 0.f) const;
    std::string getString(const std::string& key, const std::string& fallback = "") const;

    // Les setters bornent la valeur et refusent un type different. Retournent false si inconnu/mauvais type.
    bool setBool(const std::string& key, bool v);
    bool setInt(const std::string& key, int v);
    bool setFloat(const std::string& key, float v);
    bool setString(const std::string& key, const std::string& v);
    bool setFromString(const std::string& key, const std::string& text);    // convertit selon le type declare (console, ligne de commande)
    std::string toString(const std::string& key) const;

    void reset(const std::string& key);
    void resetAll();
    std::vector<std::string> keys(const std::string& prefix = "") const;

    bool isDirty() const { return m_dirty; }                // modifie depuis le dernier save/load
    nlohmann::json toJson() const;
    void fromJson(const nlohmann::json& j);                 // ignore cles inconnues / mauvais types
    bool save(const std::string& path);
    bool load(const std::string& path);
};

// ============================================================================
// DevConsole
// ============================================================================
class DevConsole {
public:
    using Command = std::function<std::string(const std::vector<std::string>& args)>;

private:
    struct Cmd { std::string help; Command fn; };
    std::map<std::string, Cmd> m_commands;
    std::vector<std::string> m_log;
    std::vector<std::string> m_history;
    int m_historyPos = 0;
    size_t m_maxLog = 500;
    SettingsManager* m_settings = nullptr;

    void print(const std::string& s);

public:
    DevConsole();

    void registerCommand(const std::string& name, const std::string& help, Command fn);
    void unregisterCommand(const std::string& name) { m_commands.erase(name); }
    // Ajoute les commandes "set <cle> <valeur>", "get <cle>", "settings [prefixe]"
    void bindSettings(SettingsManager* s) { m_settings = s; }

    static std::vector<std::string> tokenize(const std::string& line);   // "say \"a b\" c" -> {say, a b, c}
    std::string execute(const std::string& line);                        // renvoie la sortie (aussi ajoutee au log)

    std::vector<std::string> complete(const std::string& prefix) const;
    std::string historyPrev();                                          // fleche haut
    std::string historyNext();                                          // fleche bas
    const std::vector<std::string>& log() const { return m_log; }
    void clearLog() { m_log.clear(); }
};

// ============================================================================
// BulletSpawner
// ============================================================================
struct Bullet {
    sf::Vector2f position, velocity;
    float radius = 4.f;
    float damage = 1.f;
    float life = 5.f;                 // secondes restantes
    int team = 0;                     // 0 : ennemi, 1 : joueur (libre)
    std::string type;                 // pour choisir le sprite
    float homingTurnRate = 0.f;       // deg/s (0 : pas de guidage)
};

struct BulletPattern {
    int count = 1;                    // projectiles par salve
    float spreadDeg = 0.f;            // ouverture totale (360 : cercle complet)
    float angleOffsetDeg = 0.f;
    float spinPerBurstDeg = 0.f;      // rotation ajoutee a chaque salve (spirale)
    float speed = 200.f;
    float speedStep = 0.f;            // vitesse ajoutee a chaque projectile d'une salve
    float radius = 4.f;
    float damage = 1.f;
    float life = 5.f;
    int team = 0;
    std::string type = "bullet";
    float homingTurnRate = 0.f;
};

class BulletSpawner {
private:
    struct Emitter {
        std::string id;
        sf::Vector2f origin;
        BulletPattern pattern;
        float interval = 0.5f;
        int burstsLeft = -1;          // -1 : infini
        float timer = 0.f;
        float spin = 0.f;
        bool aimAtTarget = false;
        float baseAngleDeg = 0.f;
    };
    std::vector<Bullet> m_bullets;
    std::vector<Emitter> m_emitters;
    size_t m_maxBullets = 4000;
    std::function<bool(sf::Vector2f&)> m_target;                         // cible du guidage / du tir vise

    void emit(const sf::Vector2f& origin, const BulletPattern& p, float aimDeg, float spin);

public:
    void setMaxBullets(size_t n) { m_maxBullets = n; }
    void setTarget(std::function<bool(sf::Vector2f&)> fn) { m_target = std::move(fn); }   // remplit la position, false si pas de cible

    // Tire une salve maintenant. aimDeg : direction centrale (0 = droite, 90 = bas, convention ecran)
    void fire(sf::Vector2f origin, float aimDeg, const BulletPattern& p);
    void fireAt(sf::Vector2f origin, sf::Vector2f target, const BulletPattern& p);

    void addEmitter(const std::string& id, sf::Vector2f origin, const BulletPattern& p, float interval,
                    int bursts = -1, bool aimAtTarget = false, float baseAngleDeg = 0.f);
    void moveEmitter(const std::string& id, sf::Vector2f origin);
    void removeEmitter(const std::string& id);

    // bounds : les projectiles qui en sortent disparaissent
    void update(float dt, const sf::Vector2f& boundsMin, const sf::Vector2f& boundsMax);

    // Teste un cercle (cible) contre les projectiles d'une autre equipe que `ownTeam`.
    // Les projectiles touches sont retires et passes a onHit. Retourne le nombre de touches.
    int collide(sf::Vector2f center, float radius, int ownTeam, const std::function<void(const Bullet&)>& onHit = {});

    void clearBullets() { m_bullets.clear(); }
    void clearEmitters() { m_emitters.clear(); }
    const std::vector<Bullet>& bullets() const { return m_bullets; }       // pour le rendu
    size_t emitterCount() const { return m_emitters.size(); }
};

// ============================================================================
// HitFeedback + Knockback
// ============================================================================
class HitFeedback {
private:
    float m_hitstop = 0.f;
    float m_shakeTime = 0.f, m_shakeDuration = 0.f, m_shakeAmp = 0.f;
    float m_flash = 0.f, m_flashDuration = 0.f;
    float m_slowTime = 0.f, m_slowScale = 1.f;
    std::mt19937 m_rng{7u};
    sf::Vector2f m_offset;

public:
    // hitstop en secondes (ex. 0.05), shake = amplitude en pixels
    void hit(float hitstop, float shakeAmp = 0.f, float shakeDuration = 0.15f, float flashDuration = 0.f);
    void slowMotion(float scale, float duration);
    void update(float realDt);                       // dt NON ralenti

    float timeScale() const;                         // 0 pendant le hitstop, sinon scale du ralenti : gameDt = realDt * timeScale()
    sf::Vector2f shakeOffset() const { return m_offset; }       // a ajouter a la vue / camera
    float flashAlpha() const { return m_flashDuration > 0.f ? m_flash / m_flashDuration : 0.f; }   // 0..1, pour un voile blanc
    bool isFrozen() const { return m_hitstop > 0.f; }
};

class Knockback {
private:
    sf::Vector2f m_velocity;
    float m_time = 0.f, m_duration = 0.f;
    float m_resistance = 0.f;

public:
    // dir : direction (normalisee en interne), force : distance totale approximative en pixels
    void apply(sf::Vector2f dir, float force, float duration = 0.2f, float resistance = 0.f);
    sf::Vector2f update(float dt);                   // deplacement a ajouter a la position ce tick
    bool isActive() const { return m_time > 0.f; }
    void cancel() { m_time = 0.f; m_velocity = {0.f, 0.f}; }
    void setResistance(float r) { m_resistance = r < 0.f ? 0.f : (r > 1.f ? 1.f : r); }   // 0..1 : reduit la force recue
};

// ============================================================================
// FogOfWar
// ============================================================================
enum class FogState : unsigned char { Hidden = 0, Explored = 1, Visible = 2 };

class FogOfWar {
private:
    int m_w, m_h;
    std::vector<FogState> m_cells;
    std::function<bool(int, int)> m_opaque;

    bool lineClear(int x0, int y0, int x1, int y1) const;

public:
    FogOfWar(int width, int height);
    void setOpaqueFunction(std::function<bool(int, int)> fn) { m_opaque = std::move(fn); }   // true : bloque la vue (mur)

    void beginFrame();                                            // les cases "Visible" repassent a "Explored"
    void reveal(int cx, int cy, int radius);                      // cercle + ligne de vue
    void revealAll();
    void reset();
    FogState at(int x, int y) const;
    int countExplored() const;                                    // explorees ou visibles

    // Image de minimap : tileColor(x,y) donne la couleur de la case. Cachee : noir, explorée : assombrie.
    sf::Image renderMinimap(const std::function<sf::Color(int, int)>& tileColor, int pixelsPerTile = 2,
                            const std::vector<std::pair<sf::Vector2i, sf::Color>>& markers = {}) const;

    nlohmann::json toJson() const;
    void fromJson(const nlohmann::json& j);                       // ignore si les dimensions different
};

} // namespace win::Extras
