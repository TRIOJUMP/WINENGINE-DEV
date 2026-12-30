#include "DataStudioWorkspace.hpp"

#include <imgui.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>

namespace win::tools {
namespace {

constexpr const char* kNodeTypes[] = {
    "Root", "Say", "Choice", "Condition", "Action", "Goto", "Random", "End"
};
constexpr const char* kEmotions[] = {
    "Neutral", "Happy", "Sad", "Angry", "Surprised", "Scared",
    "Thinking", "Laughing", "Crying", "Blush", "Sleepy"
};
constexpr const char* kCondTypes[] = {
    "None", "Variable", "Random", "And", "Or", "Not", "Timer", "Flag", "Custom",
    "HasItem", "HasQuest", "QuestCompleted", "Level", "Gold", "Reputation"
};
constexpr const char* kActionTypes[] = {
    "None", "SetVariable", "PlaySound", "PlayMusic", "StopMusic", "FadeMusic",
    "Wait", "SetFlag", "ClearFlag", "ShowImage", "HideImage", "ShowPortrait",
    "HidePortrait", "SetEmotion", "PlayAnimation", "StopAnimation", "Custom",
    "GiveItem", "RemoveItem", "GiveGold", "RemoveGold", "StartQuest", "CompleteQuest",
    "Teleport", "SpawnEntity", "AddVariable", "SetString"
};
constexpr const char* kLNPositions[] = {
    "Left", "CenterLeft", "Center", "CenterRight", "Right", "Custom"
};
constexpr const char* kLNActions[] = {
    "Afficher", "Masquer", "Déplacer", "Expression", "Retourner (Flip)"
};
constexpr const char* kQuestTypes[] = {
    "Main", "Side", "Daily", "Weekly", "Event", "Repeatable", "Dynamic", "Custom"
};
constexpr const char* kObjectiveTypes[] = {
    "Collect", "Reach", "Timer", "Talk", "UseItem", "Currency", "Level", "Score",
    "Distance", "Interact", "Any", "Kill", "Damage", "Heal", "Combo", "Headshot",
    "Critical", "Perfect", "NoDamage", "Craft", "Cook", "Upgrade", "Merge",
    "Win", "Lose", "Rank", "HighScore", "Lap", "Position", "Overtake", "Drift",
    "Boost", "Puzzle", "Hint", "Mistake", "TimePuzzle", "Trade", "Party",
    "Assist", "Compete", "Deliver", "Custom"
};
constexpr const char* kQuestRewardTypes[] = {
    "Experience", "Gold", "Item", "Skill", "Reputation", "Quest", "Title",
    "Achievement", "StatBoost", "Currency", "Recipe", "Key", "Custom"
};
constexpr const char* kAchTypes[] = {
    "Incremental", "Threshold", "Discovery", "Completion", "KillCount", "DamageDealt",
    "DamageTaken", "Combo", "PerfectBattle", "CriticalHit", "OneShot", "Distance",
    "Locations", "Collectibles", "Level", "Quest", "Crafting", "Multiplayer",
    "Trading", "Seasonal", "TimeBased", "Random", "Score", "Custom"
};
constexpr const char* kAchRarities[] = {
    "Common", "Uncommon", "Rare", "Epic", "Legendary", "Mythic"
};
constexpr const char* kAchTriggers[] = {
    "OnUpdate", "OnEvent", "OnDemand", "OnInterval"
};
constexpr const char* kAchRewardTypes[] = {
    "None", "Experience", "Gold", "Item", "Title", "StatBoost", "Skill",
    "Quest", "Cosmetic", "Currency", "LootBox", "Custom"
};
constexpr const char* kTransitionTypes[] = {
    "Fade", "SlideLeft", "SlideRight", "SlideUp", "SlideDown",
    "ZoomIn", "ZoomOut", "Wipe", "CircleWipe", "Flash",
    "FlipHorizontal", "FlipVertical", "Rotate", "Blur", "Mosaic",
    "RadialWipe", "CrossFade", "Shatter", "Curtains", "Blinds",
    "GlitchTear", "DiamondWipe", "SplitHorizontal", "SplitVertical",
    "TVShutdown", "IrisBox", "Dissolve", "Custom", "Video"
};
constexpr const char* kEasingTypes[] = {
    "Linear", "QuadIn", "QuadOut", "QuadInOut",
    "CubicIn", "CubicOut", "CubicInOut",
    "SineIn", "SineOut", "SineInOut",
    "BackIn", "BackOut", "BackInOut",
    "BounceOut", "ElasticOut"
};
constexpr const char* kShatterPatterns[] = {
    "Radial", "Diagonal", "Explosion", "ShatterDown", "Random"
};
constexpr const char* kDissolveStyles[] = {
    "RunicFlux", "PrismShatter", "BlightVapor", "EmberAsh", "VoidRift",
    "FrostCrystal", "CyberSweep", "GoldenDust", "AcidMelt"
};
constexpr const char* kEffectTargets[] = {"Screen", "Object"};
constexpr const char* kCustomTemplates[] = {
    "Vide", "Objet RPG", "Ennemi / Boss", "Zone / Trigger", "Thème UI", "Gameplay Tuning"
};

bool inputString(const char* label, std::string& str, std::size_t maxLen = 512) {
    std::vector<char> buf(std::max<std::size_t>(maxLen, str.size() + 64), '\0');
    std::snprintf(buf.data(), buf.size(), "%s", str.c_str());
    if (ImGui::InputText(label, buf.data(), buf.size())) {
        str = buf.data();
        return true;
    }
    return false;
}

bool inputMultiline(const char* label, std::string& str, ImVec2 size = ImVec2(-1.f, 76.f)) {
    std::vector<char> buf(std::max<std::size_t>(1024, str.size() + 256), '\0');
    std::snprintf(buf.data(), buf.size(), "%s", str.c_str());
    if (ImGui::InputTextMultiline(label, buf.data(), buf.size(), size)) {
        str = buf.data();
        return true;
    }
    return false;
}

bool comboFromStrings(const char* label, std::string& value, const std::vector<std::string>& ids) {
    bool changed = false;
    const std::string preview = value.empty() ? "(aucun)" : value;
    if (ImGui::BeginCombo(label, preview.c_str())) {
        if (ImGui::Selectable("(aucun)", value.empty())) {
            value.clear();
            changed = true;
        }
        for (const auto& id : ids) {
            if (ImGui::Selectable(id.c_str(), value == id)) {
                value = id;
                changed = true;
            }
        }
        ImGui::EndCombo();
    }
    return changed;
}

float evalEasing(int easing, float t) {
    t = std::clamp(t, 0.f, 1.f);
    switch (easing) {
    case 1: return t * t;
    case 2: return 1.f - (1.f - t) * (1.f - t);
    case 3: return t < 0.5f ? 2.f * t * t : 1.f - std::pow(-2.f * t + 2.f, 2.f) * 0.5f;
    case 4: return t * t * t;
    case 5: return 1.f - std::pow(1.f - t, 3.f);
    case 6: return t < 0.5f ? 4.f * t * t * t : 1.f - std::pow(-2.f * t + 2.f, 3.f) * 0.5f;
    case 7: return 1.f - std::cos(t * 1.5707963f);
    case 8: return std::sin(t * 1.5707963f);
    case 9: return -(std::cos(3.1415926f * t) - 1.f) * 0.5f;
    case 10: { const float c = 1.70158f; return (c + 1.f) * t * t * t - c * t * t; }
    case 11: { const float c = 1.70158f; const float u = t - 1.f; return 1.f + (c + 1.f) * u * u * u + c * u * u; }
    case 12: return t < 0.5f
        ? (std::pow(2.f * t, 2.f) * ((2.5949f + 1.f) * 2.f * t - 2.5949f)) * 0.5f
        : (std::pow(2.f * t - 2.f, 2.f) * ((2.5949f + 1.f) * (2.f * t - 2.f) + 2.5949f) + 2.f) * 0.5f;
    case 13: {
        const float n1 = 7.5625f, d1 = 2.75f;
        if (t < 1.f / d1) return n1 * t * t;
        if (t < 2.f / d1) { t -= 1.5f / d1; return n1 * t * t + 0.75f; }
        if (t < 2.5f / d1) { t -= 2.25f / d1; return n1 * t * t + 0.9375f; }
        t -= 2.625f / d1; return n1 * t * t + 0.984375f;
    }
    case 14: {
        if (t <= 0.f || t >= 1.f) return t;
        return std::pow(2.f, -10.f * t) * std::sin((t * 10.f - 0.75f) * 2.0943951f) + 1.f;
    }
    default: return t;
    }
}

nlohmann::json colorToJson(const std::array<float, 4>& c) {
    return nlohmann::json::array({c[0], c[1], c[2], c[3]});
}

std::array<float, 4> colorFromJson(const nlohmann::json& j, std::array<float, 4> def) {
    if (!j.is_array() || j.size() < 3) return def;
    return {
        j[0].get<float>(),
        j[1].get<float>(),
        j[2].get<float>(),
        j.size() >= 4 ? j[3].get<float>() : 1.0f
    };
}

ImU32 toCol32(const std::array<float, 4>& c, float alphaMul = 1.0f) {
    return IM_COL32(
        static_cast<int>(std::clamp(c[0], 0.f, 1.f) * 255.f),
        static_cast<int>(std::clamp(c[1], 0.f, 1.f) * 255.f),
        static_cast<int>(std::clamp(c[2], 0.f, 1.f) * 255.f),
        static_cast<int>(std::clamp(c[3] * alphaMul, 0.f, 1.f) * 255.f));
}

nlohmann::json choiceToJson(const DSChoice& ch) {
    return {
        {"text", ch.text},
        {"next", ch.nextNodeId},
        {"condition_type", ch.conditionType},
        {"condition_key", ch.conditionKey},
        {"condition_val", ch.conditionVal},
        {"action_type", ch.actionType},
        {"action_key", ch.actionKey},
        {"action_val", ch.actionVal}
    };
}

DSChoice choiceFromJson(const nlohmann::json& j) {
    DSChoice ch;
    ch.text = j.value("text", std::string{"Continuer"});
    ch.nextNodeId = j.value("next", std::string{});
    ch.conditionType = j.value("condition_type", 0);
    ch.conditionKey = j.value("condition_key", std::string{});
    ch.conditionVal = j.value("condition_val", std::string{});
    ch.actionType = j.value("action_type", 0);
    ch.actionKey = j.value("action_key", std::string{});
    ch.actionVal = j.value("action_val", std::string{});
    return ch;
}

nlohmann::json rewardToJson(const DSReward& r) {
    return {{"type", r.type}, {"target", r.target}, {"amount", r.amount}};
}

DSReward rewardFromJson(const nlohmann::json& j) {
    return {j.value("type", 0), j.value("target", std::string{}), j.value("amount", 0)};
}

} // namespace

// =========================================================================
// DataStudioDocument JSON
// =========================================================================

nlohmann::json DataStudioDocument::toJson() const {
    nlohmann::json j;
    j["format"] = "wintools.datastudio";
    j["version"] = CurrentVersion;
    j["name"] = name;

    nlohmann::json dlgArr = nlohmann::json::array();
    for (const auto& n : dialogues) {
        nlohmann::json chArr = nlohmann::json::array();
        for (const auto& ch : n.choices) chArr.push_back(choiceToJson(ch));
        dlgArr.push_back({
            {"id", n.id}, {"type", n.nodeType}, {"speaker", n.speaker},
            {"emotion", n.emotion}, {"text", n.text}, {"next", n.nextNodeId},
            {"sound_id", n.soundId}, {"voice_id", n.voiceId},
            {"animation_id", n.animationId}, {"choices", std::move(chArr)},
            {"custom_data", n.customData}
        });
    }
    j["dialogues"] = std::move(dlgArr);

    nlohmann::json lnChars = nlohmann::json::array();
    for (const auto& c : lnCharacters) {
        lnChars.push_back({
            {"id", c.id}, {"display_name", c.displayName},
            {"default_expression", c.defaultExpression},
            {"expressions", c.expressions}, {"color", colorToJson(c.color)}
        });
    }
    j["ln_characters"] = std::move(lnChars);

    nlohmann::json lnSc = nlohmann::json::array();
    for (const auto& sc : lnScenes) {
        nlohmann::json linesArr = nlohmann::json::array();
        for (const auto& ln : sc.lines) {
            nlohmann::json cmds = nlohmann::json::array();
            for (const auto& cmd : ln.commands) {
                cmds.push_back({
                    {"char_id", cmd.charId}, {"action", cmd.action},
                    {"pos", cmd.pos}, {"expression", cmd.expression}, {"flip_x", cmd.flipX}
                });
            }
            nlohmann::json chArr = nlohmann::json::array();
            for (const auto& ch : ln.choices) chArr.push_back(choiceToJson(ch));
            linesArr.push_back({
                {"speaker_id", ln.speakerId}, {"text", ln.text},
                {"bg_id", ln.bgId}, {"music_id", ln.musicId},
                {"sfx_id", ln.sfxId}, {"vfx_id", ln.vfxId},
                {"commands", std::move(cmds)}, {"choices", std::move(chArr)}
            });
        }
        lnSc.push_back({{"id", sc.id}, {"title", sc.title}, {"lines", std::move(linesArr)}});
    }
    j["ln_scenes"] = std::move(lnSc);

    nlohmann::json qArr = nlohmann::json::array();
    for (const auto& q : quests) {
        nlohmann::json objs = nlohmann::json::array();
        for (const auto& o : q.objectives) {
            objs.push_back({
                {"id", o.id}, {"type", o.type}, {"description", o.description},
                {"target", o.target}, {"required", o.required}, {"optional", o.optional}
            });
        }
        nlohmann::json rews = nlohmann::json::array();
        for (const auto& r : q.rewards) rews.push_back(rewardToJson(r));
        qArr.push_back({
            {"id", q.id}, {"title", q.title}, {"description", q.description},
            {"type", q.type}, {"min_level", q.minLevel}, {"time_limit_sec", q.timeLimitSec},
            {"repeatable", q.repeatable}, {"auto_accept", q.autoAccept},
            {"start_sound_id", q.startSoundId}, {"complete_sound_id", q.completeSoundId},
            {"prerequisites", q.prerequisites}, {"objectives", std::move(objs)},
            {"rewards", std::move(rews)}, {"custom_data", q.customData}
        });
    }
    j["quests"] = std::move(qArr);

    nlohmann::json aArr = nlohmann::json::array();
    for (const auto& a : achievements) {
        nlohmann::json rews = nlohmann::json::array();
        for (const auto& r : a.rewards) rews.push_back(rewardToJson(r));
        aArr.push_back({
            {"id", a.id}, {"name", a.name}, {"description", a.description},
            {"flavor_text", a.flavorText}, {"type", a.type}, {"rarity", a.rarity},
            {"trigger", a.trigger}, {"goal", a.goal}, {"hidden", a.hidden},
            {"repeatable", a.repeatable}, {"icon_id", a.iconId},
            {"unlock_sound_id", a.unlockSoundId}, {"claim_sound_id", a.claimSoundId},
            {"accent_color", colorToJson(a.accentColor)}, {"rewards", std::move(rews)},
            {"custom_data", a.customData}
        });
    }
    j["achievements"] = std::move(aArr);

    nlohmann::json tArr = nlohmann::json::array();
    for (const auto& t : transitions) {
        tArr.push_back({
            {"id", t.id}, {"is_effect", t.isEffect},
            {"transition_type", t.transitionType}, {"easing_type", t.easingType},
            {"shatter_pattern", t.shatterPattern}, {"dissolve_style", t.dissolveStyle},
            {"effect_target", t.effectTarget}, {"duration", t.duration},
            {"intensity", t.intensity}, {"cell_count", t.cellCount},
            {"primary_color", colorToJson(t.primaryColor)},
            {"secondary_color", colorToJson(t.secondaryColor)},
            {"sound_id", t.soundId}, {"vfx_id", t.vfxId}, {"video_id", t.videoId},
            {"custom_data", t.customData}
        });
    }
    j["transitions"] = std::move(tArr);

    nlohmann::json cArr = nlohmann::json::array();
    for (const auto& cp : customPacks) {
        cArr.push_back({
            {"id", cp.id}, {"category", cp.category},
            {"strings", cp.strings}, {"floats", cp.floats}, {"ints", cp.ints}
        });
    }
    j["custom_packs"] = std::move(cArr);
    return j;
}

bool DataStudioDocument::fromJson(const nlohmann::json& j, std::string* error) {
    try {
        if (j.value("format", std::string{}) != "wintools.datastudio") {
            if (error) *error = "Format DataStudio invalide (.wtdata.json attendu).";
            return false;
        }
        DataStudioDocument parsed;
        parsed.name = j.value("name", std::string{"Projet_WinEngine_Data"});

        if (j.contains("dialogues") && j["dialogues"].is_array()) {
            for (const auto& item : j["dialogues"]) {
                DSDialogueNode n;
                n.id = item.value("id", std::string{"node"});
                n.nodeType = item.value("type", 1);
                n.speaker = item.value("speaker", std::string{});
                n.emotion = item.value("emotion", 0);
                n.text = item.value("text", std::string{});
                n.nextNodeId = item.value("next", std::string{});
                n.soundId = item.value("sound_id", std::string{});
                n.voiceId = item.value("voice_id", std::string{});
                n.animationId = item.value("animation_id", std::string{});
                if (item.contains("choices") && item["choices"].is_array()) {
                    for (const auto& ch : item["choices"]) n.choices.push_back(choiceFromJson(ch));
                }
                if (item.contains("custom_data") && item["custom_data"].is_object()) {
                    n.customData = item["custom_data"].get<std::map<std::string, std::string>>();
                }
                parsed.dialogues.push_back(std::move(n));
            }
        }
        if (j.contains("ln_characters") && j["ln_characters"].is_array()) {
            for (const auto& item : j["ln_characters"]) {
                DSLNCharDef c;
                c.id = item.value("id", std::string{"char"});
                c.displayName = item.value("display_name", c.id);
                c.defaultExpression = item.value("default_expression", std::string{"neutral"});
                if (item.contains("expressions") && item["expressions"].is_array()) {
                    c.expressions = item["expressions"].get<std::vector<std::string>>();
                }
                if (item.contains("color")) c.color = colorFromJson(item["color"], c.color);
                parsed.lnCharacters.push_back(std::move(c));
            }
        }
        if (j.contains("ln_scenes") && j["ln_scenes"].is_array()) {
            for (const auto& item : j["ln_scenes"]) {
                DSLNScene sc;
                sc.id = item.value("id", std::string{"scene"});
                sc.title = item.value("title", sc.id);
                if (item.contains("lines") && item["lines"].is_array()) {
                    for (const auto& li : item["lines"]) {
                        DSLNLine ln;
                        ln.speakerId = li.value("speaker_id", std::string{});
                        ln.text = li.value("text", std::string{});
                        ln.bgId = li.value("bg_id", std::string{});
                        ln.musicId = li.value("music_id", std::string{});
                        ln.sfxId = li.value("sfx_id", std::string{});
                        ln.vfxId = li.value("vfx_id", std::string{});
                        if (li.contains("commands") && li["commands"].is_array()) {
                            for (const auto& cm : li["commands"]) {
                                ln.commands.push_back({
                                    cm.value("char_id", std::string{}),
                                    cm.value("action", 0),
                                    cm.value("pos", 2),
                                    cm.value("expression", std::string{"neutral"}),
                                    cm.value("flip_x", false)
                                });
                            }
                        }
                        if (li.contains("choices") && li["choices"].is_array()) {
                            for (const auto& ch : li["choices"]) ln.choices.push_back(choiceFromJson(ch));
                        }
                        sc.lines.push_back(std::move(ln));
                    }
                }
                parsed.lnScenes.push_back(std::move(sc));
            }
        }
        if (j.contains("quests") && j["quests"].is_array()) {
            for (const auto& item : j["quests"]) {
                DSQuest q;
                q.id = item.value("id", std::string{"quest"});
                q.title = item.value("title", q.id);
                q.description = item.value("description", std::string{});
                q.type = item.value("type", 0);
                q.minLevel = item.value("min_level", 1);
                q.timeLimitSec = item.value("time_limit_sec", 0.f);
                q.repeatable = item.value("repeatable", false);
                q.autoAccept = item.value("auto_accept", false);
                q.startSoundId = item.value("start_sound_id", std::string{});
                q.completeSoundId = item.value("complete_sound_id", std::string{});
                if (item.contains("prerequisites") && item["prerequisites"].is_array()) {
                    q.prerequisites = item["prerequisites"].get<std::vector<std::string>>();
                }
                if (item.contains("objectives") && item["objectives"].is_array()) {
                    for (const auto& oi : item["objectives"]) {
                        q.objectives.push_back({
                            oi.value("id", std::string{"obj"}),
                            oi.value("type", 0),
                            oi.value("description", std::string{}),
                            oi.value("target", std::string{}),
                            oi.value("required", 1),
                            oi.value("optional", false)
                        });
                    }
                }
                if (item.contains("rewards") && item["rewards"].is_array()) {
                    for (const auto& ri : item["rewards"]) q.rewards.push_back(rewardFromJson(ri));
                }
                if (item.contains("custom_data") && item["custom_data"].is_object()) {
                    q.customData = item["custom_data"].get<std::map<std::string, std::string>>();
                }
                parsed.quests.push_back(std::move(q));
            }
        }
        if (j.contains("achievements") && j["achievements"].is_array()) {
            for (const auto& item : j["achievements"]) {
                DSAchievement a;
                a.id = item.value("id", std::string{"ach"});
                a.name = item.value("name", a.id);
                a.description = item.value("description", std::string{});
                a.flavorText = item.value("flavor_text", std::string{});
                a.type = item.value("type", 0);
                a.rarity = item.value("rarity", 0);
                a.trigger = item.value("trigger", 1);
                a.goal = item.value("goal", 1);
                a.hidden = item.value("hidden", false);
                a.repeatable = item.value("repeatable", false);
                a.iconId = item.value("icon_id", std::string{});
                a.unlockSoundId = item.value("unlock_sound_id", std::string{});
                a.claimSoundId = item.value("claim_sound_id", std::string{});
                if (item.contains("accent_color")) a.accentColor = colorFromJson(item["accent_color"], a.accentColor);
                if (item.contains("rewards") && item["rewards"].is_array()) {
                    for (const auto& ri : item["rewards"]) a.rewards.push_back(rewardFromJson(ri));
                }
                if (item.contains("custom_data") && item["custom_data"].is_object()) {
                    a.customData = item["custom_data"].get<std::map<std::string, std::string>>();
                }
                parsed.achievements.push_back(std::move(a));
            }
        }
        if (j.contains("transitions") && j["transitions"].is_array()) {
            for (const auto& item : j["transitions"]) {
                DSTransitionPreset t;
                t.id = item.value("id", std::string{"trans"});
                t.isEffect = item.value("is_effect", false);
                t.transitionType = item.value("transition_type", 0);
                t.easingType = item.value("easing_type", 3);
                t.shatterPattern = item.value("shatter_pattern", 0);
                t.dissolveStyle = item.value("dissolve_style", 0);
                t.effectTarget = item.value("effect_target", 0);
                t.duration = item.value("duration", 0.8f);
                t.intensity = item.value("intensity", 1.f);
                t.cellCount = item.value("cell_count", 12);
                if (item.contains("primary_color")) t.primaryColor = colorFromJson(item["primary_color"], t.primaryColor);
                if (item.contains("secondary_color")) t.secondaryColor = colorFromJson(item["secondary_color"], t.secondaryColor);
                t.soundId = item.value("sound_id", std::string{});
                t.vfxId = item.value("vfx_id", std::string{});
                t.videoId = item.value("video_id", std::string{});
                if (item.contains("custom_data") && item["custom_data"].is_object()) {
                    t.customData = item["custom_data"].get<std::map<std::string, std::string>>();
                }
                parsed.transitions.push_back(std::move(t));
            }
        }
        if (j.contains("custom_packs") && j["custom_packs"].is_array()) {
            for (const auto& item : j["custom_packs"]) {
                DSCustomPack cp;
                cp.id = item.value("id", std::string{"custom"});
                cp.category = item.value("category", std::string{"Generic"});
                if (item.contains("strings") && item["strings"].is_object()) {
                    cp.strings = item["strings"].get<std::map<std::string, std::string>>();
                }
                if (item.contains("floats") && item["floats"].is_object()) {
                    cp.floats = item["floats"].get<std::map<std::string, float>>();
                }
                if (item.contains("ints") && item["ints"].is_object()) {
                    cp.ints = item["ints"].get<std::map<std::string, int>>();
                }
                parsed.customPacks.push_back(std::move(cp));
            }
        }

        *this = std::move(parsed);
        return true;
    } catch (const std::exception& ex) {
        if (error) *error = std::string("Erreur parsing DataStudio : ") + ex.what();
        return false;
    }
}

bool DataStudioDocument::load(const std::filesystem::path& path, std::string* error) {
    std::ifstream in(path);
    if (!in) {
        if (error) *error = "Impossible d'ouvrir : " + path.u8string();
        return false;
    }
    try {
        nlohmann::json j;
        in >> j;
        return fromJson(j, error);
    } catch (const std::exception& ex) {
        if (error) *error = std::string("Erreur lecture JSON : ") + ex.what();
        return false;
    }
}

bool DataStudioDocument::save(const std::filesystem::path& path, std::string* error) const {
    std::error_code ec;
    if (!path.parent_path().empty()) {
        std::filesystem::create_directories(path.parent_path(), ec);
    }
    std::ofstream out(path);
    if (!out) {
        if (error) *error = "Impossible d'écrire : " + path.u8string();
        return false;
    }
    out << toJson().dump(2) << '\n';
    return static_cast<bool>(out);
}

// =========================================================================
// DataStudioWorkspace
// =========================================================================

DataStudioWorkspace::DataStudioWorkspace() {
    newDocument();
}

void DataStudioWorkspace::bindConnectors(AudioConnectorWorkspace* audio,
                                         ParticleConnectorWorkspace* particles) {
    m_audio = audio;
    m_particles = particles;
}

void DataStudioWorkspace::newDocument() {
    m_doc = {};
    m_doc.dialogues.push_back({});
    m_doc.lnCharacters.push_back({});
    DSLNScene sc;
    sc.lines.push_back({});
    m_doc.lnScenes.push_back(std::move(sc));
    DSQuest q;
    q.objectives.push_back({});
    q.rewards.push_back({0, "XP", 150});
    m_doc.quests.push_back(std::move(q));
    m_doc.achievements.push_back({});
    m_doc.transitions.push_back({});
    m_doc.customPacks.push_back({});
    m_path.clear();
    m_dirty = false;
    m_selDialogue = m_selLNChar = m_selLNScene = m_selLNLine = 0;
    m_selQuest = m_selAch = m_selTransition = m_selCustom = 0;
    m_history.clear();
    m_status = "Studio Données prêt (Dialogues, Light Novel, Quêtes, Succès, Transitions/Effets, Custom).";
}

bool DataStudioWorkspace::loadFile(const std::filesystem::path& path, std::string* error) {
    DataStudioDocument loaded;
    if (!loaded.load(path, error)) {
        m_status = error ? *error : "Impossible de charger le fichier DataStudio.";
        return false;
    }
    m_doc = std::move(loaded);
    m_path = path;
    m_dirty = false;
    m_history.clear();
    m_selDialogue = m_selLNChar = m_selLNScene = m_selLNLine = 0;
    m_selQuest = m_selAch = m_selTransition = m_selCustom = 0;
    m_status = "Chargé : " + path.filename().u8string();
    return true;
}

bool DataStudioWorkspace::saveFile(std::string* error) {
    if (m_path.empty()) {
        if (error) *error = "Utilisez 'Enregistrer sous...' pour choisir le chemin.";
        return false;
    }
    return saveFileAs(m_path, error);
}

bool DataStudioWorkspace::saveFileAs(const std::filesystem::path& path, std::string* error) {
    if (!m_doc.save(path, error)) {
        m_status = error ? *error : "Erreur de sauvegarde.";
        return false;
    }
    m_path = path;
    m_dirty = false;
    m_status = "Sauvegardé : " + path.filename().u8string();
    return true;
}

DataStudioWorkspace::Snapshot DataStudioWorkspace::captureSnapshot() const {
    return {m_doc, m_selDialogue, m_selLNChar, m_selLNScene, m_selLNLine,
            m_selQuest, m_selAch, m_selTransition, m_selCustom};
}

void DataStudioWorkspace::applySnapshot(const Snapshot& s) {
    m_doc = s.doc;
    m_selDialogue = s.selDialogue;
    m_selLNChar = s.selLNChar;
    m_selLNScene = s.selLNScene;
    m_selLNLine = s.selLNLine;
    m_selQuest = s.selQuest;
    m_selAch = s.selAch;
    m_selTransition = s.selTransition;
    m_selCustom = s.selCustom;
    m_dirty = true;
}

void DataStudioWorkspace::pushHistory(const char* label) {
    m_history.push(captureSnapshot(), label ? label : "Modification données");
}

void DataStudioWorkspace::undo() {
    Snapshot restored;
    if (m_history.undo(captureSnapshot(), restored)) {
        applySnapshot(restored);
        m_status = "Action Studio Données annulée.";
    }
}

void DataStudioWorkspace::redo() {
    Snapshot restored;
    if (m_history.redo(captureSnapshot(), restored)) {
        applySnapshot(restored);
        m_status = "Action Studio Données rétablie.";
    }
}

void DataStudioWorkspace::jumpToUndo(std::size_t idx) {
    Snapshot restored;
    if (m_history.jumpToUndo(idx, captureSnapshot(), restored)) {
        applySnapshot(restored);
        m_status = "Retour à l'étape sélectionnée.";
    }
}

void DataStudioWorkspace::jumpToRedo(std::size_t idx) {
    Snapshot restored;
    if (m_history.jumpToRedo(idx, captureSnapshot(), restored)) {
        applySnapshot(restored);
        m_status = "Étape rétablie.";
    }
}

void DataStudioWorkspace::update(float dt) {
    if (m_fxPlaying && m_selTransition >= 0 &&
        m_selTransition < static_cast<int>(m_doc.transitions.size())) {
        const float dur = std::max(0.15f, m_doc.transitions[static_cast<std::size_t>(m_selTransition)].duration);
        m_fxProgress += dt / dur;
        if (m_fxProgress > 1.25f) m_fxProgress = 0.0f;
    }
}

void DataStudioWorkspace::renderCustomStringMap(const char* idPrefix,
                                                std::map<std::string, std::string>& map,
                                                bool& changed) {
    ImGui::PushID(idPrefix);
    ImGui::SetNextItemWidth(130.f);
    ImGui::InputTextWithHint("##k", "clé", m_kvKey.data(), m_kvKey.size());
    ImGui::SameLine();
    ImGui::SetNextItemWidth(170.f);
    ImGui::InputTextWithHint("##v", "valeur", m_kvVal.data(), m_kvVal.size());
    ImGui::SameLine();
    if (ImGui::Button("+ Ajouter") && m_kvKey[0] != '\0') {
        pushHistory("Ajout champ custom");
        map[m_kvKey.data()] = m_kvVal.data();
        m_kvKey.fill('\0');
        m_kvVal.fill('\0');
        changed = true;
    }
    std::string toErase;
    for (auto& [k, v] : map) {
        ImGui::PushID(k.c_str());
        ImGui::Text("%s", k.c_str());
        ImGui::SameLine(140.f);
        ImGui::SetNextItemWidth(220.f);
        changed |= inputString("##val", v, 256);
        ImGui::SameLine();
        if (ImGui::SmallButton("X")) toErase = k;
        ImGui::PopID();
    }
    if (!toErase.empty()) {
        pushHistory("Suppression champ custom");
        map.erase(toErase);
        changed = true;
    }
    ImGui::PopID();
}

void DataStudioWorkspace::renderTransitionPreview(const DSTransitionPreset& p) {
    const float w = std::max(240.f, ImGui::GetContentRegionAvail().x - 8.f);
    const float h = 190.f;
    const ImVec2 o = ImGui::GetCursorScreenPos();
    const ImVec2 e(o.x + w, o.y + h);
    ImDrawList* draw = ImGui::GetWindowDrawList();

    // Scène A de fond (damier dégradé bleu/nuit)
    draw->AddRectFilledMultiColor(o, e,
                                  IM_COL32(34, 62, 108, 255), IM_COL32(58, 92, 148, 255),
                                  IM_COL32(28, 36, 58, 255), IM_COL32(22, 46, 80, 255));
    draw->AddCircleFilled(ImVec2(o.x + w * 0.25f, o.y + h * 0.42f), 28.f, IM_COL32(255, 210, 95, 220));
    draw->AddRectFilled(ImVec2(o.x + w * 0.56f, o.y + h * 0.48f),
                        ImVec2(o.x + w * 0.86f, o.y + h * 0.84f),
                        IM_COL32(82, 195, 168, 210), 8.f);
    draw->AddText(ImVec2(o.x + 12.f, o.y + 10.f), IM_COL32(235, 245, 255, 220), "APERCU LIVE - SCENE");

    const float rawT = std::clamp(m_fxProgress, 0.f, 1.f);
    const float t = evalEasing(p.easingType, rawT);
    const ImU32 c1 = toCol32(p.primaryColor, 1.0f);
    const ImU32 c2 = toCol32(p.secondaryColor, 1.0f);

    draw->PushClipRect(o, e, true);
    if (p.isEffect) {
        // Aperçu visuel d'un Dissolve / PostFX stylisé
        const int cols = std::clamp(p.cellCount, 4, 28);
        const int rows = std::max(3, static_cast<int>(cols * h / w));
        const float cw = w / static_cast<float>(cols);
        const float ch = h / static_cast<float>(rows);
        for (int y = 0; y < rows; ++y) {
            for (int x = 0; x < cols; ++x) {
                const float hash = std::fmod(std::sin((x * 12.9898f + y * 78.233f) * (p.dissolveStyle + 1)) * 43758.5453f, 1.0f);
                const float n = std::abs(hash);
                if (n < t) {
                    const float edge = std::clamp(1.f - (t - n) * 8.f, 0.f, 1.f);
                    draw->AddRectFilled(ImVec2(o.x + x * cw, o.y + y * ch),
                                        ImVec2(o.x + (x + 1) * cw + 1.f, o.y + (y + 1) * ch + 1.f),
                                        edge > 0.25f ? c2 : c1);
                }
            }
        }
    } else {
        const ImVec2 center((o.x + e.x) * 0.5f, (o.y + e.y) * 0.5f);
        switch (p.transitionType) {
        case 0: // Fade
        case 13: // Blur
        case 16: // CrossFade
            draw->AddRectFilled(o, e, toCol32(p.primaryColor, t));
            break;
        case 1: // SlideLeft
            draw->AddRectFilled(ImVec2(e.x - w * t, o.y), e, c1);
            break;
        case 2: // SlideRight
            draw->AddRectFilled(o, ImVec2(o.x + w * t, e.y), c1);
            break;
        case 3: // SlideUp
            draw->AddRectFilled(ImVec2(o.x, e.y - h * t), e, c1);
            break;
        case 4: // SlideDown
            draw->AddRectFilled(o, ImVec2(e.x, o.y + h * t), c1);
            break;
        case 5: // ZoomIn
        case 26: { // IrisBox
            const float hw = w * 0.5f * t;
            const float hh = h * 0.5f * t;
            draw->AddRectFilled(ImVec2(center.x - hw, center.y - hh),
                                ImVec2(center.x + hw, center.y + hh), c1);
            draw->AddRect(ImVec2(center.x - hw, center.y - hh),
                          ImVec2(center.x + hw, center.y + hh), c2, 0.f, 0, 2.f);
            break;
        }
        case 6: // ZoomOut
        case 8: { // CircleWipe
            const float maxR = std::hypot(w, h) * 0.55f;
            draw->AddCircleFilled(center, maxR * t, c1, 48);
            draw->AddCircle(center, maxR * t, c2, 48, 2.f);
            break;
        }
        case 7: // Wipe
            draw->AddRectFilled(o, ImVec2(o.x + w * t, e.y), c1);
            draw->AddLine(ImVec2(o.x + w * t, o.y), ImVec2(o.x + w * t, e.y), c2, 3.f);
            break;
        case 9: // Flash
            draw->AddRectFilled(o, e, toCol32(p.secondaryColor, std::sin(rawT * 3.1415926f)));
            break;
        case 14: { // Mosaic
            const int cols = std::clamp(p.cellCount, 4, 24);
            const int rows = std::max(3, cols / 2);
            const float cw = w / cols, ch = h / rows;
            for (int r = 0; r < rows; ++r) {
                for (int c = 0; c < cols; ++c) {
                    const float s = t;
                    draw->AddRectFilled(ImVec2(o.x + c * cw, o.y + r * ch),
                                        ImVec2(o.x + c * cw + cw * s, o.y + r * ch + ch * s),
                                        ((r + c) % 2 == 0) ? c1 : c2);
                }
            }
            break;
        }
        case 18: { // Curtains
            const float hw = w * 0.5f * t;
            draw->AddRectFilled(o, ImVec2(o.x + hw, e.y), c1);
            draw->AddRectFilled(ImVec2(e.x - hw, o.y), e, c1);
            break;
        }
        case 19: { // Blinds
            const int stripes = std::clamp(p.cellCount, 4, 20);
            const float sw = h / stripes;
            for (int i = 0; i < stripes; ++i) {
                draw->AddRectFilled(ImVec2(o.x, o.y + i * sw),
                                    ImVec2(e.x, o.y + i * sw + sw * t), c1);
            }
            break;
        }
        case 21: { // DiamondWipe
            const float rx = w * 0.72f * t;
            const float ry = h * 0.72f * t;
            const ImVec2 pts[4] = {
                {center.x, center.y - ry}, {center.x + rx, center.y},
                {center.x, center.y + ry}, {center.x - rx, center.y}
            };
            draw->AddConvexPolyFilled(pts, 4, c1);
            draw->AddPolyline(pts, 4, c2, ImDrawFlags_Closed, 2.f);
            break;
        }
        case 22: // SplitHorizontal
            draw->AddRectFilled(o, ImVec2(e.x, o.y + h * 0.5f * t), c1);
            draw->AddRectFilled(ImVec2(o.x, e.y - h * 0.5f * t), e, c1);
            break;
        case 23: // SplitVertical
            draw->AddRectFilled(o, ImVec2(o.x + w * 0.5f * t, e.y), c1);
            draw->AddRectFilled(ImVec2(e.x - w * 0.5f * t, o.y), e, c1);
            break;
        case 24: { // TVShutdown
            const float barH = std::max(2.f, h * 0.5f * t);
            draw->AddRectFilled(o, ImVec2(e.x, o.y + barH), IM_COL32(5, 6, 10, 255));
            draw->AddRectFilled(ImVec2(o.x, e.y - barH), e, IM_COL32(5, 6, 10, 255));
            if (t > 0.7f) {
                draw->AddLine(ImVec2(o.x, center.y), ImVec2(e.x, center.y), c2, 3.f * (1.f - t) + 1.f);
            }
            break;
        }
        case 17: // Shatter
        case 20: { // GlitchTear
            const int slices = 10;
            const float sh = h / slices;
            for (int i = 0; i < slices; ++i) {
                const float off = std::sin(i * 4.2f + t * 8.f) * w * 0.18f * t;
                draw->AddRectFilled(ImVec2(o.x + off, o.y + i * sh),
                                    ImVec2(o.x + off + w * t, o.y + (i + 1) * sh),
                                    (i % 2 == 0) ? c1 : c2);
            }
            break;
        }
        default:
            draw->AddRectFilled(o, e, toCol32(p.primaryColor, t));
            break;
        }
    }
    draw->PopClipRect();
    draw->AddRect(o, e, IM_COL32(95, 118, 152, 255), 4.f);
    ImGui::Dummy(ImVec2(w, h));
}

void DataStudioWorkspace::renderDialoguesTab() {
    const auto audioIds = m_audio ? m_audio->getIds() : std::vector<std::string>{};
    const float h = ImGui::GetContentRegionAvail().y;
    ImGui::BeginChild("dlg-list", ImVec2(240.f, h), true);
    if (ImGui::Button("+ Noeud dialogue", ImVec2(-1.f, 0.f))) {
        pushHistory("Ajout noeud dialogue");
        DSDialogueNode n;
        n.id = "node_" + std::to_string(m_doc.dialogues.size() + 1);
        m_doc.dialogues.push_back(std::move(n));
        m_selDialogue = static_cast<int>(m_doc.dialogues.size()) - 1;
        m_dirty = true;
    }
    ImGui::Separator();
    std::vector<std::string> allIds;
    for (const auto& n : m_doc.dialogues) allIds.push_back(n.id);
    for (std::size_t i = 0; i < m_doc.dialogues.size(); ++i) {
        const auto& n = m_doc.dialogues[i];
        ImGui::PushID(static_cast<int>(i));
        const std::string lbl = n.id + "  [" + kNodeTypes[std::clamp(n.nodeType, 0, 7)] + "]";
        if (ImGui::Selectable(lbl.c_str(), m_selDialogue == static_cast<int>(i))) {
            m_selDialogue = static_cast<int>(i);
        }
        ImGui::PopID();
    }
    ImGui::EndChild();

    ImGui::SameLine();
    ImGui::BeginChild("dlg-edit", ImVec2(0.f, h), true);
    if (m_selDialogue >= 0 && m_selDialogue < static_cast<int>(m_doc.dialogues.size())) {
        auto& n = m_doc.dialogues[static_cast<std::size_t>(m_selDialogue)];
        bool ch = false;
        ch |= inputString("ID Noeud", n.id, 64);
        ch |= ImGui::Combo("Type (NodeType)", &n.nodeType, kNodeTypes, 8);
        ch |= inputString("Personnage (speaker)", n.speaker, 128);
        ch |= ImGui::Combo("Émotion", &n.emotion, kEmotions, 11);
        ch |= inputMultiline("Texte", n.text, ImVec2(-1.f, 84.f));
        ch |= comboFromStrings("Noeud suivant", n.nextNodeId, allIds);
        ch |= comboFromStrings("Son (SFX)", n.soundId, audioIds);
        ch |= comboFromStrings("Voix", n.voiceId, audioIds);
        ch |= inputString("Animation portrait", n.animationId, 128);

        ImGui::Separator();
        ImGui::TextUnformatted("Choix du joueur");
        if (ImGui::SmallButton("+ Ajouter choix")) {
            pushHistory("Ajout choix dialogue");
            n.choices.push_back({});
            ch = true;
        }
        int eraseChoice = -1;
        for (std::size_t i = 0; i < n.choices.size(); ++i) {
            auto& c = n.choices[i];
            ImGui::PushID(static_cast<int>(i));
            ImGui::Separator();
            ch |= inputString("Texte choix", c.text, 160);
            ch |= comboFromStrings("Vers noeud", c.nextNodeId, allIds);
            ch |= ImGui::Combo("Condition", &c.conditionType, kCondTypes, 15);
            if (c.conditionType > 0) {
                ch |= inputString("Clé condition", c.conditionKey, 64);
                ch |= inputString("Valeur condition", c.conditionVal, 64);
            }
            ch |= ImGui::Combo("Action", &c.actionType, kActionTypes, 27);
            if (c.actionType > 0) {
                ch |= inputString("Clé action", c.actionKey, 64);
                ch |= inputString("Valeur action", c.actionVal, 64);
            }
            if (ImGui::SmallButton("Supprimer choix")) eraseChoice = static_cast<int>(i);
            ImGui::PopID();
        }
        if (eraseChoice >= 0) {
            pushHistory("Suppression choix dialogue");
            n.choices.erase(n.choices.begin() + eraseChoice);
            ch = true;
        }
        if (ImGui::CollapsingHeader("Custom Data")) {
            renderCustomStringMap("dlg_custom", n.customData, ch);
        }
        ImGui::Spacing();
        if (ImGui::Button("Supprimer ce noeud")) {
            pushHistory("Suppression noeud dialogue");
            m_doc.dialogues.erase(m_doc.dialogues.begin() + m_selDialogue);
            m_selDialogue = m_doc.dialogues.empty() ? -1 : 0;
            ch = true;
        }
        if (ch) m_dirty = true;
    }
    ImGui::EndChild();
}

void DataStudioWorkspace::renderLightNovelTab() {
    const auto audioIds = m_audio ? m_audio->getIds() : std::vector<std::string>{};
    const auto vfxIds = m_particles ? m_particles->getEmitterIds() : std::vector<std::string>{};
    const float h = ImGui::GetContentRegionAvail().y;

    ImGui::BeginChild("ln-left", ImVec2(260.f, h), true);
    ImGui::TextUnformatted("Personnages LN");
    if (ImGui::SmallButton("+ Perso")) {
        pushHistory("Ajout perso LN");
        DSLNCharDef c;
        c.id = "char_" + std::to_string(m_doc.lnCharacters.size() + 1);
        c.displayName = c.id;
        m_doc.lnCharacters.push_back(std::move(c));
        m_selLNChar = static_cast<int>(m_doc.lnCharacters.size()) - 1;
        m_dirty = true;
    }
    for (std::size_t i = 0; i < m_doc.lnCharacters.size(); ++i) {
        if (ImGui::Selectable(m_doc.lnCharacters[i].displayName.c_str(), m_selLNChar == static_cast<int>(i))) {
            m_selLNChar = static_cast<int>(i);
        }
    }
    ImGui::Separator();
    ImGui::TextUnformatted("Scènes LN");
    if (ImGui::SmallButton("+ Scène")) {
        pushHistory("Ajout scène LN");
        DSLNScene sc;
        sc.id = "scene_" + std::to_string(m_doc.lnScenes.size() + 1);
        sc.title = "Scène " + std::to_string(m_doc.lnScenes.size() + 1);
        sc.lines.push_back({});
        m_doc.lnScenes.push_back(std::move(sc));
        m_selLNScene = static_cast<int>(m_doc.lnScenes.size()) - 1;
        m_selLNLine = 0;
        m_dirty = true;
    }
    for (std::size_t i = 0; i < m_doc.lnScenes.size(); ++i) {
        if (ImGui::Selectable(m_doc.lnScenes[i].title.c_str(), m_selLNScene == static_cast<int>(i))) {
            m_selLNScene = static_cast<int>(i);
            m_selLNLine = 0;
        }
    }
    ImGui::EndChild();

    ImGui::SameLine();
    ImGui::BeginChild("ln-right", ImVec2(0.f, h), true);
    bool ch = false;
    if (m_selLNChar >= 0 && m_selLNChar < static_cast<int>(m_doc.lnCharacters.size())) {
        if (ImGui::CollapsingHeader("Fiche personnage sélectionné")) {
            auto& c = m_doc.lnCharacters[static_cast<std::size_t>(m_selLNChar)];
            ch |= inputString("ID Perso", c.id, 64);
            ch |= inputString("Nom affiché", c.displayName, 128);
            ch |= inputString("Expression défaut", c.defaultExpression, 64);
            ch |= ImGui::ColorEdit4("Couleur boîte/nom", c.color.data());
        }
    }
    std::vector<std::string> charIds;
    for (const auto& c : m_doc.lnCharacters) charIds.push_back(c.id);

    if (m_selLNScene >= 0 && m_selLNScene < static_cast<int>(m_doc.lnScenes.size())) {
        auto& sc = m_doc.lnScenes[static_cast<std::size_t>(m_selLNScene)];
        ImGui::Separator();
        ch |= inputString("ID Scène", sc.id, 64);
        ch |= inputString("Titre scène", sc.title, 128);
        if (ImGui::Button("+ Ajouter réplique")) {
            pushHistory("Ajout réplique LN");
            sc.lines.push_back({});
            m_selLNLine = static_cast<int>(sc.lines.size()) - 1;
            ch = true;
        }
        ImGui::SameLine();
        if (ImGui::Button("<") && m_selLNLine > 0) --m_selLNLine;
        ImGui::SameLine();
        if (ImGui::Button(">") && m_selLNLine + 1 < static_cast<int>(sc.lines.size())) ++m_selLNLine;
        ImGui::SameLine();
        ImGui::Text("Réplique %d / %d", m_selLNLine + 1, static_cast<int>(sc.lines.size()));

        if (m_selLNLine >= 0 && m_selLNLine < static_cast<int>(sc.lines.size())) {
            auto& ln = sc.lines[static_cast<std::size_t>(m_selLNLine)];
            ch |= comboFromStrings("Orateur", ln.speakerId, charIds);
            ch |= inputMultiline("Dialogue ADV", ln.text, ImVec2(-1.f, 70.f));
            ch |= inputString("Fond (bgId)", ln.bgId, 128);
            ch |= comboFromStrings("Musique", ln.musicId, audioIds);
            ch |= comboFromStrings("SFX", ln.sfxId, audioIds);
            ch |= comboFromStrings("VFX", ln.vfxId, vfxIds);

            if (ImGui::SmallButton("+ Commande personnage")) {
                pushHistory("Ajout commande LN");
                ln.commands.push_back({});
                ch = true;
            }
            int eraseCmd = -1;
            for (std::size_t ci = 0; ci < ln.commands.size(); ++ci) {
                auto& cm = ln.commands[ci];
                ImGui::PushID(static_cast<int>(ci));
                ch |= comboFromStrings("Perso", cm.charId, charIds);
                ch |= ImGui::Combo("Action", &cm.action, kLNActions, 5);
                ch |= ImGui::Combo("Position", &cm.pos, kLNPositions, 6);
                ch |= inputString("Expression", cm.expression, 64);
                ch |= ImGui::Checkbox("Flip X", &cm.flipX);
                if (ImGui::SmallButton("Suppr cmd")) eraseCmd = static_cast<int>(ci);
                ImGui::PopID();
            }
            if (eraseCmd >= 0) {
                ln.commands.erase(ln.commands.begin() + eraseCmd);
                ch = true;
            }

            // Aperçu ADV
            ImGui::Spacing();
            ImGui::Separator();
            const float pw = std::max(240.f, ImGui::GetContentRegionAvail().x - 8.f);
            const ImVec2 po = ImGui::GetCursorScreenPos();
            ImDrawList* draw = ImGui::GetWindowDrawList();
            draw->AddRectFilled(po, ImVec2(po.x + pw, po.y + 110.f), IM_COL32(20, 26, 40, 255), 6.f);
            draw->AddRectFilled(ImVec2(po.x + 12.f, po.y + 38.f), ImVec2(po.x + pw - 12.f, po.y + 98.f),
                                IM_COL32(12, 16, 26, 235), 6.f);
            draw->AddRect(ImVec2(po.x + 12.f, po.y + 38.f), ImVec2(po.x + pw - 12.f, po.y + 98.f),
                          IM_COL32(95, 160, 240, 235), 6.f);
            const std::string speakerLabel = ln.speakerId.empty() ? "Narrateur" : ln.speakerId;
            draw->AddRectFilled(ImVec2(po.x + 22.f, po.y + 16.f),
                                ImVec2(po.x + 160.f, po.y + 40.f), IM_COL32(42, 92, 168, 255), 4.f);
            draw->AddText(ImVec2(po.x + 30.f, po.y + 20.f), IM_COL32(255, 255, 255, 255), speakerLabel.c_str());
            draw->AddText(ImGui::GetFont(), ImGui::GetFontSize(), ImVec2(po.x + 24.f, po.y + 48.f),
                          IM_COL32(235, 242, 252, 255), ln.text.c_str(), nullptr, pw - 48.f);
            ImGui::Dummy(ImVec2(pw, 114.f));
        }
    }
    if (ch) m_dirty = true;
    ImGui::EndChild();
}

void DataStudioWorkspace::renderQuestsTab() {
    const auto audioIds = m_audio ? m_audio->getIds() : std::vector<std::string>{};
    const float h = ImGui::GetContentRegionAvail().y;

    ImGui::BeginChild("q-list", ImVec2(240.f, h), true);
    if (ImGui::Button("+ Nouvelle quête", ImVec2(-1.f, 0.f))) {
        pushHistory("Ajout quête");
        DSQuest q;
        q.id = "quest_" + std::to_string(m_doc.quests.size() + 1);
        q.title = "Quête " + std::to_string(m_doc.quests.size() + 1);
        m_doc.quests.push_back(std::move(q));
        m_selQuest = static_cast<int>(m_doc.quests.size()) - 1;
        m_dirty = true;
    }
    ImGui::Separator();
    for (std::size_t i = 0; i < m_doc.quests.size(); ++i) {
        if (ImGui::Selectable(m_doc.quests[i].title.c_str(), m_selQuest == static_cast<int>(i))) {
            m_selQuest = static_cast<int>(i);
        }
    }
    ImGui::EndChild();

    ImGui::SameLine();
    ImGui::BeginChild("q-edit", ImVec2(0.f, h), true);
    if (m_selQuest >= 0 && m_selQuest < static_cast<int>(m_doc.quests.size())) {
        auto& q = m_doc.quests[static_cast<std::size_t>(m_selQuest)];
        bool ch = false;
        ch |= inputString("ID Quête", q.id, 64);
        ch |= inputString("Titre", q.title, 128);
        ch |= inputMultiline("Description", q.description, ImVec2(-1.f, 64.f));
        ch |= ImGui::Combo("Type (QuestType)", &q.type, kQuestTypes, 8);
        ch |= ImGui::DragInt("Niveau min.", &q.minLevel, 1.f, 1, 999);
        ch |= ImGui::DragFloat("Limite temps (0 = aucune)", &q.timeLimitSec, 1.f, 0.f, 86400.f);
        ch |= ImGui::Checkbox("Répétable", &q.repeatable);
        ImGui::SameLine();
        ch |= ImGui::Checkbox("Acceptation auto", &q.autoAccept);
        ch |= comboFromStrings("Son début", q.startSoundId, audioIds);
        ch |= comboFromStrings("Son fin", q.completeSoundId, audioIds);

        ImGui::Separator();
        ImGui::TextUnformatted("Objectifs");
        if (ImGui::SmallButton("+ Ajouter objectif")) {
            pushHistory("Ajout objectif quête");
            DSQuestObjective o;
            o.id = "obj_" + std::to_string(q.objectives.size() + 1);
            q.objectives.push_back(std::move(o));
            ch = true;
        }
        int eraseObj = -1;
        for (std::size_t i = 0; i < q.objectives.size(); ++i) {
            auto& o = q.objectives[i];
            ImGui::PushID(static_cast<int>(i));
            ImGui::Separator();
            ch |= inputString("ID Objectif", o.id, 64);
            ch |= ImGui::Combo("Type", &o.type, kObjectiveTypes, 42);
            ch |= inputString("Description", o.description, 160);
            ch |= inputString("Cible (target)", o.target, 64);
            ch |= ImGui::DragInt("Quantité", &o.required, 1.f, 1, 99999);
            ch |= ImGui::Checkbox("Optionnel", &o.optional);
            if (ImGui::SmallButton("Supprimer objectif")) eraseObj = static_cast<int>(i);
            ImGui::PopID();
        }
        if (eraseObj >= 0) {
            q.objectives.erase(q.objectives.begin() + eraseObj);
            ch = true;
        }

        ImGui::Separator();
        ImGui::TextUnformatted("Récompenses");
        if (ImGui::SmallButton("+ Ajouter récompense")) {
            pushHistory("Ajout récompense quête");
            q.rewards.push_back({});
            ch = true;
        }
        int eraseRew = -1;
        for (std::size_t i = 0; i < q.rewards.size(); ++i) {
            auto& r = q.rewards[i];
            ImGui::PushID(2000 + static_cast<int>(i));
            ch |= ImGui::Combo("Type", &r.type, kQuestRewardTypes, 13);
            ch |= inputString("Cible / ID", r.target, 64);
            ch |= ImGui::DragInt("Montant", &r.amount, 1.f, 0, 1000000);
            if (ImGui::SmallButton("Supprimer")) eraseRew = static_cast<int>(i);
            ImGui::PopID();
        }
        if (eraseRew >= 0) {
            q.rewards.erase(q.rewards.begin() + eraseRew);
            ch = true;
        }

        if (ImGui::CollapsingHeader("Custom Data")) {
            renderCustomStringMap("quest_custom", q.customData, ch);
        }
        if (ImGui::Button("Supprimer cette quête")) {
            pushHistory("Suppression quête");
            m_doc.quests.erase(m_doc.quests.begin() + m_selQuest);
            m_selQuest = m_doc.quests.empty() ? -1 : 0;
            ch = true;
        }
        if (ch) m_dirty = true;
    }
    ImGui::EndChild();
}

void DataStudioWorkspace::renderAchievementsTab() {
    const auto audioIds = m_audio ? m_audio->getIds() : std::vector<std::string>{};
    const float h = ImGui::GetContentRegionAvail().y;

    ImGui::BeginChild("ach-list", ImVec2(240.f, h), true);
    if (ImGui::Button("+ Nouveau succès", ImVec2(-1.f, 0.f))) {
        pushHistory("Ajout succès");
        DSAchievement a;
        a.id = "ach_" + std::to_string(m_doc.achievements.size() + 1);
        a.name = "Succès " + std::to_string(m_doc.achievements.size() + 1);
        m_doc.achievements.push_back(std::move(a));
        m_selAch = static_cast<int>(m_doc.achievements.size()) - 1;
        m_dirty = true;
    }
    ImGui::Separator();
    for (std::size_t i = 0; i < m_doc.achievements.size(); ++i) {
        if (ImGui::Selectable(m_doc.achievements[i].name.c_str(), m_selAch == static_cast<int>(i))) {
            m_selAch = static_cast<int>(i);
        }
    }
    ImGui::EndChild();

    ImGui::SameLine();
    ImGui::BeginChild("ach-edit", ImVec2(0.f, h), true);
    if (m_selAch >= 0 && m_selAch < static_cast<int>(m_doc.achievements.size())) {
        auto& a = m_doc.achievements[static_cast<std::size_t>(m_selAch)];
        bool ch = false;
        ch |= inputString("ID Succès", a.id, 64);
        ch |= inputString("Nom", a.name, 128);
        ch |= inputMultiline("Description", a.description, ImVec2(-1.f, 58.f));
        ch |= inputString("Citation / Flavor", a.flavorText, 160);
        ch |= ImGui::Combo("Type", &a.type, kAchTypes, 24);
        ch |= ImGui::Combo("Rareté", &a.rarity, kAchRarities, 6);
        ch |= ImGui::Combo("Déclencheur", &a.trigger, kAchTriggers, 4);
        ch |= ImGui::DragInt("Objectif (goal)", &a.goal, 1.f, 1, 1000000);
        ch |= ImGui::Checkbox("Caché", &a.hidden);
        ImGui::SameLine();
        ch |= ImGui::Checkbox("Répétable", &a.repeatable);
        ch |= inputString("ID Icône", a.iconId, 128);
        ch |= ImGui::ColorEdit4("Couleur accent", a.accentColor.data());
        ch |= comboFromStrings("Son déblocage", a.unlockSoundId, audioIds);
        ch |= comboFromStrings("Son réclamation", a.claimSoundId, audioIds);

        ImGui::Separator();
        ImGui::TextUnformatted("Récompenses");
        if (ImGui::SmallButton("+ Ajouter récompense")) {
            pushHistory("Ajout récompense succès");
            a.rewards.push_back({});
            ch = true;
        }
        int eraseRew = -1;
        for (std::size_t i = 0; i < a.rewards.size(); ++i) {
            auto& r = a.rewards[i];
            ImGui::PushID(static_cast<int>(i));
            ch |= ImGui::Combo("Type", &r.type, kAchRewardTypes, 12);
            ch |= inputString("Cible", r.target, 64);
            ch |= ImGui::DragInt("Montant", &r.amount, 1.f, 0, 1000000);
            if (ImGui::SmallButton("Supprimer")) eraseRew = static_cast<int>(i);
            ImGui::PopID();
        }
        if (eraseRew >= 0) {
            a.rewards.erase(a.rewards.begin() + eraseRew);
            ch = true;
        }
        if (ImGui::CollapsingHeader("Custom Data")) {
            renderCustomStringMap("ach_custom", a.customData, ch);
        }
        if (ImGui::Button("Supprimer ce succès")) {
            pushHistory("Suppression succès");
            m_doc.achievements.erase(m_doc.achievements.begin() + m_selAch);
            m_selAch = m_doc.achievements.empty() ? -1 : 0;
            ch = true;
        }
        if (ch) m_dirty = true;
    }
    ImGui::EndChild();
}

void DataStudioWorkspace::renderTransitionsTab() {
    const auto audioIds = m_audio ? m_audio->getIds() : std::vector<std::string>{};
    const auto vfxIds = m_particles ? m_particles->getEmitterIds() : std::vector<std::string>{};
    const float h = ImGui::GetContentRegionAvail().y;

    ImGui::BeginChild("fx-list", ImVec2(240.f, h), true);
    if (ImGui::Button("+ Transition / Effet", ImVec2(-1.f, 0.f))) {
        pushHistory("Ajout transition/effet");
        DSTransitionPreset t;
        t.id = "fx_" + std::to_string(m_doc.transitions.size() + 1);
        m_doc.transitions.push_back(std::move(t));
        m_selTransition = static_cast<int>(m_doc.transitions.size()) - 1;
        m_dirty = true;
    }
    ImGui::Separator();
    for (std::size_t i = 0; i < m_doc.transitions.size(); ++i) {
        const auto& t = m_doc.transitions[i];
        const std::string lbl = t.id + (t.isEffect ? "  [Effet]" : "  [Trans.]");
        if (ImGui::Selectable(lbl.c_str(), m_selTransition == static_cast<int>(i))) {
            m_selTransition = static_cast<int>(i);
            m_fxProgress = 0.0f;
        }
    }
    ImGui::EndChild();

    ImGui::SameLine();
    ImGui::BeginChild("fx-edit", ImVec2(0.f, h), true);
    if (m_selTransition >= 0 && m_selTransition < static_cast<int>(m_doc.transitions.size())) {
        auto& p = m_doc.transitions[static_cast<std::size_t>(m_selTransition)];
        renderTransitionPreview(p);
        if (ImGui::Button(m_fxPlaying ? "Pause aperçu" : "Lire aperçu")) m_fxPlaying = !m_fxPlaying;
        ImGui::SameLine();
        if (ImGui::Button("Rejouer")) { m_fxProgress = 0.f; m_fxPlaying = true; }
        ImGui::SameLine();
        ImGui::SetNextItemWidth(220.f);
        ImGui::SliderFloat("Progression", &m_fxProgress, 0.f, 1.f, "%.2f");
        ImGui::Separator();

        bool ch = false;
        ch |= inputString("ID", p.id, 64);
        ch |= ImGui::Checkbox("Mode Effet Dissolve/PostFX (sinon Transition)", &p.isEffect);
        if (!p.isEffect) {
            ch |= ImGui::Combo("TransitionType", &p.transitionType, kTransitionTypes, 29);
            if (p.transitionType == 17) {
                ch |= ImGui::Combo("ShatterPattern", &p.shatterPattern, kShatterPatterns, 5);
            }
            if (p.transitionType == 28) {
                ch |= inputString("Video ID (VideoManager)", p.videoId, 128);
            }
        } else {
            ch |= ImGui::Combo("DissolveStyle", &p.dissolveStyle, kDissolveStyles, 9);
            ch |= ImGui::Combo("EffectTarget", &p.effectTarget, kEffectTargets, 2);
        }
        ch |= ImGui::Combo("EasingType", &p.easingType, kEasingTypes, 15);
        ch |= ImGui::SliderFloat("Durée (s)", &p.duration, 0.1f, 5.f, "%.2f");
        ch |= ImGui::SliderFloat("Intensité", &p.intensity, 0.f, 3.f, "%.2f");
        ch |= ImGui::SliderInt("Cellules / Bandes", &p.cellCount, 4, 28);
        ch |= ImGui::ColorEdit4("Couleur primaire", p.primaryColor.data());
        ch |= ImGui::ColorEdit4("Couleur secondaire", p.secondaryColor.data());
        ch |= comboFromStrings("Son lié", p.soundId, audioIds);
        ch |= comboFromStrings("VFX lié", p.vfxId, vfxIds);
        if (ImGui::CollapsingHeader("Paramètres Custom")) {
            renderCustomStringMap("fx_custom", p.customData, ch);
        }
        if (ImGui::Button("Supprimer ce preset")) {
            pushHistory("Suppression transition/effet");
            m_doc.transitions.erase(m_doc.transitions.begin() + m_selTransition);
            m_selTransition = m_doc.transitions.empty() ? -1 : 0;
            ch = true;
        }
        if (ch) m_dirty = true;
    }
    ImGui::EndChild();
}

void DataStudioWorkspace::renderCustomTab() {
    const float h = ImGui::GetContentRegionAvail().y;
    static int templateIdx = 0;

    ImGui::BeginChild("cust-list", ImVec2(240.f, h), true);
    ImGui::SetNextItemWidth(-1.f);
    ImGui::Combo("##tpl", &templateIdx, kCustomTemplates, 6);
    if (ImGui::Button("+ Nouveau Pack Custom", ImVec2(-1.f, 0.f))) {
        pushHistory("Ajout pack custom");
        DSCustomPack cp;
        cp.id = "custom_" + std::to_string(m_doc.customPacks.size() + 1);
        cp.category = kCustomTemplates[templateIdx];
        if (templateIdx == 1) {
            cp.strings = {{"rarity", "common"}, {"slot", "weapon"}};
            cp.ints = {{"price", 100}, {"damage", 12}};
            cp.floats = {{"weight", 1.5f}};
        } else if (templateIdx == 2) {
            cp.strings = {{"ai_profile", "aggressive"}, {"drop_table", "loot_basic"}};
            cp.ints = {{"hp", 200}, {"xp", 45}};
            cp.floats = {{"move_speed", 140.f}, {"aggro_range", 240.f}};
        } else if (templateIdx == 3) {
            cp.strings = {{"event", "on_enter"}, {"target_map", ""}};
            cp.ints = {{"once", 1}};
            cp.floats = {{"cooldown", 0.f}};
        } else if (templateIdx == 4) {
            cp.strings = {{"accent_hex", "#45B8F5"}, {"font", "default"}};
            cp.floats = {{"corner_radius", 6.f}, {"opacity", 0.92f}};
        } else if (templateIdx == 5) {
            cp.floats = {{"gravity", 980.f}, {"time_scale", 1.f}, {"hitstop", 0.06f}};
            cp.ints = {{"max_combo", 99}};
        }
        m_doc.customPacks.push_back(std::move(cp));
        m_selCustom = static_cast<int>(m_doc.customPacks.size()) - 1;
        m_dirty = true;
    }
    ImGui::Separator();
    for (std::size_t i = 0; i < m_doc.customPacks.size(); ++i) {
        const auto& cp = m_doc.customPacks[i];
        if (ImGui::Selectable((cp.id + "  [" + cp.category + "]").c_str(),
                              m_selCustom == static_cast<int>(i))) {
            m_selCustom = static_cast<int>(i);
        }
    }
    ImGui::EndChild();

    ImGui::SameLine();
    ImGui::BeginChild("cust-edit", ImVec2(0.f, h), true);
    if (m_selCustom >= 0 && m_selCustom < static_cast<int>(m_doc.customPacks.size())) {
        auto& cp = m_doc.customPacks[static_cast<std::size_t>(m_selCustom)];
        bool ch = false;
        ch |= inputString("ID Pack", cp.id, 64);
        ch |= inputString("Catégorie", cp.category, 64);

        ImGui::Separator();
        ImGui::TextUnformatted("Chaînes (customData : string)");
        renderCustomStringMap("cp_str", cp.strings, ch);

        ImGui::Separator();
        ImGui::TextUnformatted("Nombres décimaux (customFloats : float)");
        ImGui::SetNextItemWidth(130.f);
        ImGui::InputTextWithHint("##fk", "clé", m_kvKey.data(), m_kvKey.size());
        ImGui::SameLine();
        ImGui::SetNextItemWidth(120.f);
        ImGui::InputFloat("##fv", &m_kvFloat, 0.f, 0.f, "%.3f");
        ImGui::SameLine();
        if (ImGui::Button("+ Float") && m_kvKey[0] != '\0') {
            pushHistory("Ajout float custom");
            cp.floats[m_kvKey.data()] = m_kvFloat;
            ch = true;
        }
        std::string eraseF;
        for (auto& [k, v] : cp.floats) {
            ImGui::PushID(("f_" + k).c_str());
            ImGui::Text("%s", k.c_str());
            ImGui::SameLine(140.f);
            ImGui::SetNextItemWidth(140.f);
            ch |= ImGui::DragFloat("##fv", &v, 0.1f);
            ImGui::SameLine();
            if (ImGui::SmallButton("X")) eraseF = k;
            ImGui::PopID();
        }
        if (!eraseF.empty()) { cp.floats.erase(eraseF); ch = true; }

        ImGui::Separator();
        ImGui::TextUnformatted("Entiers (customInts : int)");
        ImGui::SetNextItemWidth(130.f);
        ImGui::InputTextWithHint("##ik", "clé", m_kvKey.data(), m_kvKey.size());
        ImGui::SameLine();
        ImGui::SetNextItemWidth(120.f);
        ImGui::InputInt("##iv", &m_kvInt);
        ImGui::SameLine();
        if (ImGui::Button("+ Int") && m_kvKey[0] != '\0') {
            pushHistory("Ajout int custom");
            cp.ints[m_kvKey.data()] = m_kvInt;
            ch = true;
        }
        std::string eraseI;
        for (auto& [k, v] : cp.ints) {
            ImGui::PushID(("i_" + k).c_str());
            ImGui::Text("%s", k.c_str());
            ImGui::SameLine(140.f);
            ImGui::SetNextItemWidth(140.f);
            ch |= ImGui::DragInt("##iv", &v);
            ImGui::SameLine();
            if (ImGui::SmallButton("X")) eraseI = k;
            ImGui::PopID();
        }
        if (!eraseI.empty()) { cp.ints.erase(eraseI); ch = true; }

        ImGui::Spacing();
        if (ImGui::Button("Supprimer ce pack")) {
            pushHistory("Suppression pack custom");
            m_doc.customPacks.erase(m_doc.customPacks.begin() + m_selCustom);
            m_selCustom = m_doc.customPacks.empty() ? -1 : 0;
            ch = true;
        }
        if (ch) m_dirty = true;
    }
    ImGui::EndChild();
}

void DataStudioWorkspace::renderUi() {
    const float topInset = m_topInset >= 0.f ? m_topInset : ImGui::GetFrameHeight();
    const ImVec2 avail = ImGui::GetIO().DisplaySize;

    ImGui::SetNextWindowPos(ImVec2(0.f, topInset), ImGuiCond_Always);
    ImGui::SetNextWindowSize(ImVec2(avail.x, std::max(100.f, avail.y - topInset)), ImGuiCond_Always);
    if (!ImGui::Begin("Studio Données & Custom (WinEngine)", nullptr,
                      ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoMove |
                      ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse |
                      ImGuiWindowFlags_NoSavedSettings)) {
        ImGui::End();
        return;
    }

    ImGui::TextUnformatted("STUDIO DONNÉES & CUSTOM");
    ImGui::SameLine();
    ImGui::SetNextItemWidth(200.f);
    if (inputString("##docname", m_doc.name, 128)) m_dirty = true;
    ImGui::SameLine();
    if (ImGui::Button("Nouveau")) newDocument();
    ImGui::SameLine();
    if (ImGui::Button("Ouvrir JSON...") && m_filePicker) {
        std::string err;
        if (auto p = m_filePicker(false, "datastudio", m_path, &err)) {
            loadFile(*p, &err);
        } else if (!err.empty()) {
            m_status = err;
        }
    }
    ImGui::SameLine();
    if (ImGui::Button("Sauvegarder")) {
        std::string err;
        if (m_path.empty() && m_filePicker) {
            if (auto p = m_filePicker(true, "datastudio",
                                      std::filesystem::path(m_doc.name + ".wtdata.json"), &err)) {
                saveFileAs(*p, &err);
            }
        } else if (!saveFile(&err) && !err.empty()) {
            m_status = err;
        }
    }
    ImGui::SameLine();
    ImGui::TextDisabled("%s", m_dirty ? "* non sauvegardé" : m_status.c_str());
    ImGui::Separator();

    if (ImGui::BeginTabBar("DataStudioTabs")) {
        if (ImGui::BeginTabItem("Dialogues")) {
            m_activeTab = 0;
            renderDialoguesTab();
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Light Novel")) {
            m_activeTab = 1;
            renderLightNovelTab();
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Quêtes")) {
            m_activeTab = 2;
            renderQuestsTab();
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Succès")) {
            m_activeTab = 3;
            renderAchievementsTab();
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Transitions & Effets")) {
            m_activeTab = 4;
            renderTransitionsTab();
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Custom (Générique)")) {
            m_activeTab = 5;
            renderCustomTab();
            ImGui::EndTabItem();
        }
        ImGui::EndTabBar();
    }

    ImGui::End();
}

} // namespace win::tools
