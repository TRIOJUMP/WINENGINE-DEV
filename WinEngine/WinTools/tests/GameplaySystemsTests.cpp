// Tests de VariableStore et QuestBoard (sans fenetre ni ressources).
#include "win/Gameplay/QuestBoard.hpp"
#include "win/Utils/VariableStore.hpp"
#include <cstdio>

using namespace win;

static int failures = 0;
#define CHECK(x) do { if (!(x)) { std::printf("ECHEC ligne %d : %s\n", __LINE__, #x); ++failures; } } while (0)

static void testVariableStore() {
    VariableStore v;
    int main = 0, extra = 0;
    v.setOnChanged([&](const std::string&) { ++main; });
    const int sub = v.subscribe([&](const std::string&) { ++extra; });

    v.setInt("level", 10);
    v.setFloat("level", 25.5f);
    CHECK(v.size() == 1 && !v.hasInt("level") && v.getFloat("level") == 25.5f);
    v.setFloat("level", 25.5f);                       // valeur identique : pas de notification
    CHECK(main == 2 && extra == 2);
    v.addInt("level", 2);
    CHECK(v.hasFloat("level") && v.getFloat("level") == 27.5f);
    v.setString("level", "Maximum");
    CHECK(v.size() == 1 && v.getString("level") == "Maximum" && v.number("level", -1) == -1);
    v.unsubscribe(sub);
    v.clear(true);
    CHECK(v.size() == 0 && main == 5 && extra == 4);

    v.setBool("b", false);
    v.setString("s", "12");
    v.setInt("i", 10);
    VariableStore copy;
    copy.setInt("ancien", 1);
    copy.fromJson(v.toJson());
    CHECK(copy.size() == 4);
    copy.fromJson(v.toJson(), VariableStore::LoadMode::Replace);
    CHECK(copy.size() == 3 && !copy.has("ancien"));

    CSimpleIniA ini;
    v.toIni(ini, "v");
    VariableStore fromIni;
    fromIni.fromIni(ini, "v");
    CHECK(fromIni.hasBool("b") && fromIni.getString("s") == "12" && fromIni.getInt("i") == 10);

    // ancienne sauvegarde avec une cle en double
    VariableStore old;
    old.fromJson(nlohmann::json::parse(R"({"bools":{"k":true},"ints":{"k":3},"floats":{"k":1.5}})"));
    CHECK(old.size() == 1 && old.getInt("k") == 3);
}

static Quest::QuestTemplate order() {
    return Quest::QuestTemplate::fromJson(nlohmann::json::parse(R"({
      "id":"cmd", "name":"{count} x {target}",
      "givers":["boucher","maraicher"],
      "objectives":[{"type":0,"targets":["steak","salade"],"count":[1,3]}],
      "rewards":[{"type":1,"amount":[10,20],"perUnit":5}],
      "rules":[{"when":0,"value":"boucher","then":2,"allowed":["steak"]},
               {"when":0,"value":"maraicher","then":2,"allowed":["salade"]}],
      "deadlineHours":2, "offerHours":10})"));
}

static void testQuestBoard() {
    Quest::QuestManager m;
    Quest::QuestBoard b(m, "resto");
    b.setSeed(1);
    b.addTemplate(order());
    b.setSlots(3);
    b.setRenewal(24, 6);
    b.setHistoryLimit(2);

    b.update(1, 8.f);
    CHECK(b.getOffers().size() == 3);
    for (const auto* q : b.getOffers())
        CHECK(q->getObjectives()[0].target == (q->getGiverNPC() == "boucher" ? "steak" : "salade"));
    if (b.getOffers().size() != 3) return;

    const std::string first = b.getOffers()[0]->getId();
    CHECK(m.startQuest(first));
    b.update(1, 10.5f);
    m.update(0.1f);
    CHECK(m.isQuestFailed(first));                 // delai depasse
    b.update(1, 18.f);
    CHECK(b.getOffers().empty());                  // offres perimees, absentes de l'historique
    CHECK(b.history().empty());
    b.update(2, 6.f);
    CHECK(b.getOffers().size() == 3 && !m.hasQuest(first));
    CHECK(b.history().size() == 1 && b.history()[0].state == Quest::QuestState::Failed);

    Quest::QuestManager m2;
    Quest::QuestBoard b2(m2, "resto");
    b2.addTemplate(order());
    m2.fromJson(m.toJson());
    b2.fromJson(b.toJson());
    b2.update(2, 7.f);
    CHECK(b2.getOffers().size() == 3 && m2.getTotalCount() == 3 && b2.history().size() == 1);

    // horaires, jour minimum et combinaison impossible
    auto night = order();
    night.id = "nuit";
    night.fromHour = 22.f;
    night.toHour = 4.f;
    night.minDay = 5;
    b2.addTemplate(night);
    CHECK(b2.generate("nuit") == nullptr);
    CHECK(b2.generate("nuit", true) != nullptr);
    auto impossible = order();
    impossible.id = "non";
    impossible.canCombine = [](const Quest::QuestCombo&) { return false; };
    b2.addTemplate(impossible);
    CHECK(b2.generate("non") == nullptr);
}

int main() {
    testVariableStore();
    testQuestBoard();
    if (failures == 0) std::puts("GameplaySystemsTests : OK");
    return failures == 0 ? 0 : 1;
}
