// win/Gameplay/QuestBoard.hpp
// Panneau de quetes generees a partir de modeles : livraisons, contrats de chasse,
// missions quotidiennes, commandes de restaurant... Tout est rythme par l'heure du JEU.
// Les quetes creees vivent dans le QuestManager (sauvegarde par lui) ; le panneau
// sauvegarde seulement son etat (toJson/fromJson).
#pragma once
#include "win/Gameplay/QuestSystem.hpp"

namespace win {
namespace Quest {

struct IntRange {
    int min = 1;
    int max = 1;
};

// Textes : {target} {count} (objectif), {giver} {recipient} (quete).
struct ObjectiveTemplate {
    ObjectiveType type = ObjectiveType::Collect;
    std::vector<std::string> targets;   // une cible est tiree au hasard
    IntRange count;
    float weight = 1.f;
    std::string description;
};

struct RewardTemplate {
    RewardType type = RewardType::Gold;
    std::vector<std::string> targets;   // vide pour XP / or
    IntRange amount;
    int perUnit = 0;                    // bonus par unite demandee (paie proportionnelle)
    float weight = 1.f;
};

enum class TurnIn { Automatic, Giver, Recipient };

// Regle de compatibilite : "si <when> vaut <value>, alors <then> doit etre dans <allowed>".
// Ex. {Role::Giver, "boucher", Role::Target, {"steak", "saucisse"}}
enum class Role { Giver, Recipient, Target };

struct CompatibilityRule {
    Role when = Role::Giver;
    std::string value;
    Role then = Role::Target;
    std::vector<std::string> allowed;
};

// Combinaison tiree, pour une verification libre (comme Dungeon::canConnect).
struct QuestCombo {
    std::string giver;
    std::string recipient;
    std::vector<std::string> targets;
};

// Ligne d'historique d'une quete retiree du panneau.
struct QuestRecord {
    std::string id, templateId, name;
    QuestState state = QuestState::Rewarded;
    double gameHours = 0.0;              // moment du retrait
};

struct QuestTemplate {
    std::string id;
    std::string name;
    std::string description;            // {target} et {count} : premier objectif tire
    QuestType type = QuestType::Dynamic;
    int priority = 0;
    float weight = 1.f;                 // frequence d'apparition

    std::vector<std::string> givers;
    std::vector<std::string> recipients;
    TurnIn turnIn = TurnIn::Automatic;

    std::vector<ObjectiveTemplate> objectives;   // reserve, tirage sans remise
    IntRange objectiveCount;
    std::vector<RewardTemplate> rewards;         // reserve, tirage sans remise
    IntRange rewardCount;
    std::vector<QuestReward> fixedRewards;
    std::vector<QuestCondition> prerequisites;
    std::vector<CompatibilityRule> rules;                 // chargeables depuis JSON
    std::function<bool(const QuestCombo&)> canCombine;    // en code uniquement

    int minDay = 1;
    float fromHour = 0.f, toHour = 24.f;   // heures ou le modele peut etre propose (peut passer minuit)
    float offerHours = 0.f;                // duree de l'offre (0 : jusqu'au renouvellement)
    float deadlineHours = 0.f;             // delai apres acceptation (0 : aucun)

    static QuestTemplate fromJson(const nlohmann::json& j);   // types = valeurs entieres des enums
};

class QuestBoard {
private:
    QuestManager* m_manager;
    std::string m_name;
    std::vector<QuestTemplate> m_templates;
    std::unordered_map<std::string, std::string> m_quests;   // id de quete -> id de modele
    std::mt19937 m_rng{std::random_device{}()};
    int m_slots = 3;
    double m_every = 24.0;
    double m_atHour = 6.0;
    long long m_lastPeriod = 0;
    bool m_initialized = false;
    int m_serial = 0;
    std::function<void(Quest&)> m_onGenerated;
    std::function<void()> m_onRefreshed;

    std::vector<QuestRecord> m_history;
    size_t m_historyLimit = 0;

    bool offeredNow(const QuestTemplate& t) const;
    bool removeFinishedAndOffers(bool offersToo);
    size_t offerCount() const;

public:
    QuestBoard(QuestManager& manager, std::string name) : m_manager(&manager), m_name(std::move(name)) {}

    void addTemplate(const QuestTemplate& t);
    void loadTemplates(const nlohmann::json& array);
    void setSlots(int n) { m_slots = n < 0 ? 0 : n; }
    // Renouvelle toutes les "everyHours" heures de jeu, calees sur "atHour" (24, 6 : chaque jour a 06:00)
    void setRenewal(double everyHours, double atHour = 0.0);
    void setSeed(unsigned seed) { m_rng.seed(seed); }
    void setOnGenerated(std::function<void(Quest&)> cb) { m_onGenerated = std::move(cb); }
    void setOnRefreshed(std::function<void()> cb) { m_onRefreshed = std::move(cb); }

    // A appeler dans la boucle (transmet aussi l'heure au QuestManager). Peut SUPPRIMER des quetes :
    // ne pas garder de Quest* d'un appel a l'autre (rafraichir QuestViewer dans onRefreshed).
    void update(int day, float hour);
    void refresh();                                  // renouvellement immediat
    // Une quete precise (ex. un client arrive). nullptr si le modele est hors horaires / avant
    // minDay (sauf force) ou si aucune combinaison compatible n'existe.
    Quest* generate(const std::string& templateId, bool force = false);
    // Historique facultatif (0 = desactive) des quetes terminees ou echouees.
    void setHistoryLimit(size_t limit);
    const std::vector<QuestRecord>& history() const { return m_history; }
    std::vector<Quest*> getOffers() const;           // quetes du panneau pouvant etre acceptees

    nlohmann::json toJson() const;
    void fromJson(const nlohmann::json& j);          // charger le QuestManager AVANT
};

}  // namespace Quest
}  // namespace win
