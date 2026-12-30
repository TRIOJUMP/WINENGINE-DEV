#include "FightingCharacterWorkspace.hpp"
#include "AnimEditor.hpp"   // onion skin
#include "WinToolsViewportGrid.hpp"

#include <imgui.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <sstream>

namespace win::tools {
namespace {

constexpr float kFixedDt = 1.f / 60.f;
constexpr float kGroundY = 0.f;
constexpr float kStageLeft = -340.f;
constexpr float kStageRight = 340.f;

constexpr const char* kPriorityNames[] = {
    "VeryLow", "Low", "Medium", "High", "VeryHigh", "Custom"
};
constexpr const char* kMotionTypeNames[] = {
    "None", "DirectionSequence", "ButtonSequence", "Charge",
    "Hold", "Tap", "DoubleTap", "Custom"
};
constexpr const char* kDummyModeNames[] = {
    "Idle", "Crouch", "Guard", "Jump", "Repeat Move"
};
constexpr const char* kBoxListNames[] = {
    "Hitboxes", "Hurtboxes", "Pushboxes"
};
constexpr const char* kHitboxTypeNames[] = {
    "Hurtbox", "Hitbox", "Pushbox", "Grabbox", "Clashbox", "Guardbox", "Throwbox", "Custom"
};
constexpr int kHitboxTypeCount = 8;

const char* hitboxTypeName(win::Fighting::HitboxType type) {
    const int idx = static_cast<int>(type);
    if (idx >= 0 && idx < kHitboxTypeCount) return kHitboxTypeNames[idx];
    return "Custom";
}

struct PropFlag {
    const char* label;
    win::Fighting::MoveProperty flag;
};

constexpr PropFlag kMoveProperties[] = {
    {"Low", win::Fighting::MoveProperty::Low},
    {"High", win::Fighting::MoveProperty::High},
    {"Overhead", win::Fighting::MoveProperty::Overhead},
    {"Projectile", win::Fighting::MoveProperty::Projectile},
    {"Armor", win::Fighting::MoveProperty::Armor},
    {"Invincible", win::Fighting::MoveProperty::Invincible},
    {"GuardCrush", win::Fighting::MoveProperty::GuardCrush},
    {"WallBounce", win::Fighting::MoveProperty::WallBounce},
    {"GroundBounce", win::Fighting::MoveProperty::GroundBounce},
    {"Launcher", win::Fighting::MoveProperty::Launcher},
    {"Sweep", win::Fighting::MoveProperty::Sweep},
    {"Cancelable", win::Fighting::MoveProperty::Cancelable},
    {"Custom1", win::Fighting::MoveProperty::Custom1},
    {"Custom2", win::Fighting::MoveProperty::Custom2},
    {"Custom3", win::Fighting::MoveProperty::Custom3},
    {"Custom4", win::Fighting::MoveProperty::Custom4}
};

template <std::size_t N>
void copyBuf(std::array<char, N>& buf, const std::string& val) {
    std::snprintf(buf.data(), buf.size(), "%s", val.c_str());
}

std::string toLower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
}

std::string intsToString(const std::vector<int>& vals, bool spaced) {
    std::ostringstream oss;
    for (std::size_t i = 0; i < vals.size(); ++i) {
        if (spaced && i > 0) oss << ' ';
        oss << vals[i];
    }
    return oss.str();
}

std::vector<int> parseDigits(const char* text) {
    std::vector<int> out;
    for (const char* p = text; *p != '\0'; ++p) {
        if (*p >= '0' && *p <= '9') out.push_back(*p - '0');
    }
    return out;
}

bool comboFromIds(const char* label, std::string& current,
                  const std::vector<std::string>& ids) {
    bool changed = false;
    const char* preview = current.empty() ? "(aucun)" : current.c_str();
    if (ImGui::BeginCombo(label, preview)) {
        if (ImGui::Selectable("(aucun)", current.empty())) {
            current.clear();
            changed = true;
        }
        for (const auto& id : ids) {
            const bool selected = (current == id);
            if (ImGui::Selectable(id.c_str(), selected)) {
                current = id;
                changed = true;
            }
            if (selected) ImGui::SetItemDefaultFocus();
        }
        ImGui::EndCombo();
    }
    return changed;
}

bool comboOrTextField(const char* label, std::string& current,
                      const std::vector<std::string>& ids,
                      const char* hint) {
    bool changed = false;
    ImGui::PushID(label);
    std::array<char, 128> buf{};
    copyBuf(buf, current);
    ImGui::SetNextItemWidth(160.f);
    if (ImGui::InputTextWithHint("##txt", hint, buf.data(), buf.size())) {
        current = buf.data();
        changed = true;
    }
    ImGui::SameLine();
    ImGui::SetNextItemWidth(28.f);
    if (ImGui::BeginCombo("##pick", "", ImGuiComboFlags_NoPreview)) {
        if (ImGui::Selectable("(aucun)", current.empty())) {
            current.clear();
            changed = true;
        }
        for (const auto& id : ids) {
            const bool selected = (current == id);
            if (ImGui::Selectable(id.c_str(), selected)) {
                current = id;
                changed = true;
            }
            if (selected) ImGui::SetItemDefaultFocus();
        }
        ImGui::EndCombo();
    }
    ImGui::SameLine();
    ImGui::TextUnformatted(label);
    ImGui::PopID();
    return changed;
}

sf::Color brighten(sf::Color c, int delta) {
    auto clampCh = [](int v) -> std::uint8_t {
        return static_cast<std::uint8_t>(std::clamp(v, 0, 255));
    };
    return sf::Color(clampCh(c.r + delta), clampCh(c.g + delta), clampCh(c.b + delta), c.a);
}

bool isOffensiveOrSpecialBox(win::Fighting::HitboxType type) {
    return type != win::Fighting::HitboxType::Hurtbox &&
           type != win::Fighting::HitboxType::Pushbox;
}

const char* fighterStateName(win::Fighting::FighterState state) {
    switch (state) {
    case win::Fighting::FighterState::Idle: return "Idle";
    case win::Fighting::FighterState::Moving: return "Moving";
    case win::Fighting::FighterState::Crouching: return "Crouching";
    case win::Fighting::FighterState::Jumping: return "Jumping";
    case win::Fighting::FighterState::Airborne: return "Airborne";
    case win::Fighting::FighterState::Attacking: return "Attacking";
    case win::Fighting::FighterState::Hitstun: return "Hitstun";
    case win::Fighting::FighterState::Blockstun: return "Blockstun";
    case win::Fighting::FighterState::KnockedDown: return "KnockedDown";
    case win::Fighting::FighterState::Grabbed: return "Grabbed";
    case win::Fighting::FighterState::SuperFreeze: return "SuperFreeze";
    case win::Fighting::FighterState::Victory: return "Victory";
    case win::Fighting::FighterState::Defeat: return "Defeat";
    default: return "Custom";
    }
}

sf::Color boxColor(win::Fighting::HitboxType type) {
    switch (type) {
    case win::Fighting::HitboxType::Hitbox:   return sf::Color(244, 67, 84, 235);   // Crimson
    case win::Fighting::HitboxType::Hurtbox:  return sf::Color(46, 204, 145, 225);  // Emerald
    case win::Fighting::HitboxType::Pushbox:  return sf::Color(79, 156, 249, 220);  // Slate sky
    case win::Fighting::HitboxType::Grabbox:  return sf::Color(245, 166, 35, 230);  // Warm amber
    case win::Fighting::HitboxType::Throwbox: return sf::Color(255, 128, 64, 230);  // Burnt orange
    case win::Fighting::HitboxType::Clashbox: return sf::Color(40, 210, 230, 230);  // Electric cyan
    case win::Fighting::HitboxType::Guardbox: return sf::Color(168, 120, 250, 230); // Soft violet
    case win::Fighting::HitboxType::Custom:   return sf::Color(176, 196, 214, 225); // Silver-teal
    }
    return sf::Color(176, 196, 214, 225);
}

void drawFighterSilhouette(sf::RenderWindow& window,
                           const sf::Vector2f& pos,
                           bool facingRight,
                           bool crouching,
                           sf::Color accent,
                           const char* stateLabel) {
    (void)stateLabel;
    const float dir = facingRight ? 1.f : -1.f;
    const float h = crouching ? 54.f : 86.f;
    sf::RectangleShape torso({32.f, h * 0.56f});
    torso.setOrigin({16.f, h * 0.56f});
    torso.setPosition({pos.x, pos.y - h * 0.24f});
    torso.setFillColor(sf::Color(accent.r, accent.g, accent.b, 180));
    torso.setOutlineThickness(1.5f);
    torso.setOutlineColor(sf::Color::White);
    window.draw(torso);

    sf::CircleShape head(12.f);
    head.setOrigin({12.f, 12.f});
    head.setPosition({pos.x + dir * 2.f, pos.y - h * 0.88f});
    head.setFillColor(sf::Color(230, 235, 245, 220));
    head.setOutlineThickness(1.5f);
    head.setOutlineColor(accent);
    window.draw(head);

    sf::RectangleShape legs({26.f, h * 0.28f});
    legs.setOrigin({13.f, h * 0.28f});
    legs.setPosition({pos.x, pos.y});
    legs.setFillColor(sf::Color(42, 52, 68, 220));
    window.draw(legs);

    // Facing visor arrow
    sf::RectangleShape visor({10.f, 4.f});
    visor.setPosition({pos.x + (facingRight ? 2.f : -12.f), pos.y - h * 0.90f});
    visor.setFillColor(accent);
    window.draw(visor);
}

win::Fighting::FighterCollider makeDefaultHurtbox() {
    win::Fighting::FighterCollider c;
    c.id = "body";
    c.type = win::Fighting::HitboxType::Hurtbox;
    c.offset = {-20.f, -84.f};
    c.bounds = sf::FloatRect({0.f, 0.f}, {40.f, 84.f});
    c.startFrame = 0;
    c.endFrame = 999;
    return c;
}

win::Fighting::FighterCollider makeDefaultPushbox() {
    win::Fighting::FighterCollider c;
    c.id = "push";
    c.type = win::Fighting::HitboxType::Pushbox;
    c.offset = {-22.f, -72.f};
    c.bounds = sf::FloatRect({0.f, 0.f}, {44.f, 72.f});
    c.startFrame = 0;
    c.endFrame = 999;
    return c;
}

} // namespace

FightingCharacterWorkspace::FightingCharacterWorkspace() {
    newCharacter();
}

void FightingCharacterWorkspace::bindConnectors(
    AudioConnectorWorkspace* audio,
    ParticleConnectorWorkspace* particles,
    win::AudioManager* audioManager) {
    m_audio = audio;
    m_particles = particles;
    m_audioManager = audioManager;
}

void FightingCharacterWorkspace::newCharacter() {
    exitLiveTest();
    m_character = {};
    m_character.id = "fighter";
    m_character.name = "Fighter";
    m_character.displayName = "FIGHTER";
    m_character.version = "1.0";
    m_character.spriteSize = {64, 96};
    m_character.origin = {32.f, 96.f};
    m_character.stats.health = 1000;
    m_character.stats.maxHealth = 1000;
    m_character.stats.meter = 0;
    m_character.stats.maxMeter = 300;
    m_character.stats.walkSpeed = 4.0f;
    m_character.stats.backWalkSpeed = 3.0f;
    m_character.stats.dashSpeed = 8.0f;
    m_character.stats.jumpSpeed = 12.0f;
    m_character.stats.gravity = 0.72f;

    m_path.clear();
    m_selectedMoveId.clear();
    m_selectedBoxList = BoxListKind::Hitbox;
    m_selectedBoxIndex = -1;
    m_selectedMotion = -1;
    m_currentFrame = 0;
    m_playing = false;
    m_dirty = false;
    m_hasPreviewClip = false;
    m_hasPreviewTexture = false;
    m_loadedPreviewPath.clear();
    rebuildMoveOrder();
    syncCharacterBuffers();
    syncMoveBuffers();
    syncMotionBuffers();
    m_history.clear();
    m_status = "Nouveau FightingCharacter vierge. Ajoutez vos coups ou utilisez '+ Pack exemple'.";
}

void FightingCharacterWorkspace::loadStarterTemplate() {
    exitLiveTest();
    m_character = {};
    m_character.id = "fighter_01";
    m_character.name = "Fighter";
    m_character.displayName = "FIGHTER";
    m_character.version = "1.0";
    m_character.spriteSize = {64, 96};
    m_character.origin = {32.f, 96.f};
    m_character.stats.health = 1000;
    m_character.stats.maxHealth = 1000;
    m_character.stats.meter = 100;
    m_character.stats.maxMeter = 300;
    m_character.stats.walkSpeed = 4.2f;
    m_character.stats.backWalkSpeed = 3.2f;
    m_character.stats.dashSpeed = 9.0f;
    m_character.stats.jumpSpeed = 13.0f;
    m_character.stats.gravity = 0.72f;

    // Starter Light Move
    win::Fighting::MoveData light;
    light.id = "light";
    light.name = "Light Strike";
    light.displayName = "5L";
    light.category = "normal";
    light.startupFrames = 5;
    light.activeFrames = 4;
    light.recoveryFrames = 9;
    light.totalFrames = 18;
    light.damage = 45;
    light.stun = 14;
    light.blockStun = 9;
    light.meterGain = 12;
    light.canCancel = true;
    light.cancelMoveId = "heavy";
    light.properties = win::Fighting::MoveProperty::Cancelable;
    win::Fighting::FighterCollider lhb;
    lhb.id = "fist";
    lhb.type = win::Fighting::HitboxType::Hitbox;
    lhb.offset = {18.f, -64.f};
    lhb.bounds = sf::FloatRect({0.f, 0.f}, {44.f, 22.f});
    lhb.startFrame = 5;
    lhb.endFrame = 8;
    lhb.damage = 45;
    lhb.stun = 14;
    lhb.blockStun = 9;
    lhb.pushback = 18.f;
    light.hitboxes.push_back(lhb);
    light.hurtboxes.push_back(makeDefaultHurtbox());
    light.pushboxes.push_back(makeDefaultPushbox());
    m_character.moves[light.id] = light;

    // Starter Heavy Move
    win::Fighting::MoveData heavy;
    heavy.id = "heavy";
    heavy.name = "Heavy Slash";
    heavy.displayName = "5H";
    heavy.category = "normal";
    heavy.startupFrames = 9;
    heavy.activeFrames = 5;
    heavy.recoveryFrames = 16;
    heavy.totalFrames = 30;
    heavy.damage = 95;
    heavy.guardDamage = 18;
    heavy.stun = 22;
    heavy.blockStun = 13;
    heavy.meterGain = 22;
    heavy.moveSpeed = 2.0f;
    heavy.canCancel = true;
    heavy.canSuperCancel = true;
    heavy.cancelMoveId = "special";
    win::Fighting::FighterCollider hhb;
    hhb.id = "blade";
    hhb.type = win::Fighting::HitboxType::Hitbox;
    hhb.offset = {20.f, -72.f};
    hhb.bounds = sf::FloatRect({0.f, 0.f}, {64.f, 30.f});
    hhb.startFrame = 9;
    hhb.endFrame = 13;
    hhb.damage = 95;
    hhb.stun = 22;
    hhb.blockStun = 13;
    hhb.pushback = 30.f;
    heavy.hitboxes.push_back(hhb);
    heavy.hurtboxes.push_back(makeDefaultHurtbox());
    heavy.pushboxes.push_back(makeDefaultPushbox());
    m_character.moves[heavy.id] = heavy;

    // Starter Special Move
    win::Fighting::MoveData sp;
    sp.id = "special";
    sp.name = "Rising Drive";
    sp.displayName = "236L";
    sp.category = "special";
    sp.startupFrames = 10;
    sp.activeFrames = 6;
    sp.recoveryFrames = 20;
    sp.totalFrames = 36;
    sp.damage = 135;
    sp.chipDamage = 18;
    sp.stun = 28;
    sp.blockStun = 15;
    sp.meterGain = 28;
    sp.moveSpeed = 4.5f;
    sp.properties = win::Fighting::MoveProperty::Launcher;
    win::Fighting::FighterCollider shb;
    shb.id = "wave";
    shb.type = win::Fighting::HitboxType::Hitbox;
    shb.offset = {16.f, -80.f};
    shb.bounds = sf::FloatRect({0.f, 0.f}, {72.f, 52.f});
    shb.startFrame = 10;
    shb.endFrame = 15;
    shb.damage = 135;
    shb.stun = 28;
    shb.blockStun = 15;
    shb.pushback = 42.f;
    shb.hitVelocity = {4.f, -6.f};
    sp.hitboxes.push_back(shb);
    sp.hurtboxes.push_back(makeDefaultHurtbox());
    sp.pushboxes.push_back(makeDefaultPushbox());
    m_character.moves[sp.id] = sp;

    win::Fighting::MotionInput qcf;
    qcf.type = win::Fighting::InputMotionType::DirectionSequence;
    qcf.directions = {2, 3, 6};
    qcf.buttons = {1};
    qcf.maxTime = 0.35f;
    qcf.resultMoveId = "special";
    qcf.priority = 10;
    m_character.motions.push_back(qcf);

    m_path.clear();
    m_selectedMoveId = "light";
    m_selectedBoxList = BoxListKind::Hitbox;
    m_selectedBoxIndex = 0;
    m_selectedMotion = 0;
    m_currentFrame = 5;
    m_playing = false;
    m_dirty = false;
    m_hasPreviewClip = false;
    m_hasPreviewTexture = false;
    m_loadedPreviewPath.clear();
    rebuildMoveOrder();
    syncCharacterBuffers();
    syncMoveBuffers();
    syncMotionBuffers();
    m_status = "Pack de départ ajouté (3 coups + motion 236 prêts pour Test Live).";
    m_dirty = true;
}

bool FightingCharacterWorkspace::loadFile(const std::filesystem::path& path, std::string* error) {
    exitLiveTest();
    win::Fighting::CharacterData loaded;
    if (!loaded.loadFromFile(path.u8string())) {
        if (error) *error = "Impossible de charger le combattant : " + path.u8string();
        m_status = "Échec de chargement : " + path.u8string();
        return false;
    }
    m_character = std::move(loaded);
    m_path = path;
    rebuildMoveOrder();
    m_selectedMoveId = m_moveOrder.empty() ? "" : m_moveOrder.front();
    m_selectedMotion = m_character.motions.empty() ? -1 : 0;
    m_selectedBoxIndex = -1;
    m_currentFrame = 0;
    m_dirty = false;
    syncCharacterBuffers();
    syncMoveBuffers();
    syncMotionBuffers();
    m_status = "Combattant chargé : " + path.filename().u8string();
    return true;
}

bool FightingCharacterWorkspace::saveFile(std::string* error) {
    if (m_path.empty()) {
        if (error) *error = "Utilisez 'Enregistrer sous...' pour sauvegarder ce combattant.";
        return false;
    }
    return saveFileAs(m_path, error);
}

bool FightingCharacterWorkspace::saveFileAs(const std::filesystem::path& path, std::string* error) {
    std::error_code ec;
    if (!path.parent_path().empty()) {
        std::filesystem::create_directories(path.parent_path(), ec);
    }
    if (!m_character.saveToFile(path.u8string())) {
        if (error) *error = "Impossible d'enregistrer le combattant : " + path.u8string();
        m_status = "Échec de sauvegarde : " + path.u8string();
        return false;
    }
    m_path = path;
    m_dirty = false;
    m_status = "Combattant enregistré : " + path.filename().u8string();
    return true;
}

void FightingCharacterWorkspace::rebuildMoveOrder() {
    m_moveOrder.clear();
    m_moveOrder.reserve(m_character.moves.size());
    for (const auto& [id, _] : m_character.moves) {
        m_moveOrder.push_back(id);
    }
    std::sort(m_moveOrder.begin(), m_moveOrder.end());
}

void FightingCharacterWorkspace::syncCharacterBuffers() {
    copyBuf(m_idBuf, m_character.id);
    copyBuf(m_nameBuf, m_character.name);
    copyBuf(m_displayNameBuf, m_character.displayName);
    copyBuf(m_authorBuf, m_character.author);
    copyBuf(m_sheetBuf, m_character.spriteSheet);
}

void FightingCharacterWorkspace::syncMoveBuffers() {
    if (auto* m = selectedMove()) {
        copyBuf(m_moveNameBuf, m->name);
        copyBuf(m_moveAnimBuf, m->animationId);
        copyBuf(m_moveCancelBuf, m->cancelMoveId);
        copyBuf(m_moveSuperCancelBuf, m->superCancelMoveId);
        copyBuf(m_moveNextBuf, m->nextMoveId);
        m_lastMoveSynced = m->id;
        loadPreviewClipIfNeeded(m->animationId);
    } else {
        m_lastMoveSynced.clear();
    }
}

void FightingCharacterWorkspace::syncMotionBuffers() {
    if (m_selectedMotion >= 0 &&
        m_selectedMotion < static_cast<int>(m_character.motions.size())) {
        const auto& mo = m_character.motions[static_cast<std::size_t>(m_selectedMotion)];
        copyBuf(m_motionDirsBuf, intsToString(mo.directions, false));
        copyBuf(m_motionBtnsBuf, intsToString(mo.buttons, true));
        copyBuf(m_motionResultBuf, mo.resultMoveId);
    }
}

void FightingCharacterWorkspace::loadPreviewClipIfNeeded(const std::string& pathOrId) {
    if (pathOrId == m_loadedPreviewPath) return;
    m_loadedPreviewPath = pathOrId;
    m_hasPreviewClip = false;
    m_hasPreviewTexture = false;
    if (pathOrId.empty()) return;

    std::filesystem::path p = std::filesystem::u8path(pathOrId);
    if (p.is_relative() && !m_path.empty()) {
        p = m_path.parent_path() / p;
    }
    if (!std::filesystem::exists(p)) return;

    win::AnimClip clip;
    std::string err;
    if (win::LoadAnimClip(p.u8string(), clip, &err)) {
        m_previewClip = std::move(clip);
        m_hasPreviewClip = !m_previewClip.frames.empty();
        if (!m_previewClip.sheet.empty()) {
            std::filesystem::path sheet = std::filesystem::u8path(m_previewClip.sheet);
            if (sheet.is_relative()) sheet = p.parent_path() / sheet;
            if (m_previewTexture.loadFromFile(sheet.string())) {
                m_hasPreviewTexture = true;
            }
        }
    }
}

win::Fighting::MoveData* FightingCharacterWorkspace::selectedMove() {
    auto it = m_character.moves.find(m_selectedMoveId);
    return it != m_character.moves.end() ? &it->second : nullptr;
}

const win::Fighting::MoveData* FightingCharacterWorkspace::selectedMove() const {
    auto it = m_character.moves.find(m_selectedMoveId);
    return it != m_character.moves.end() ? &it->second : nullptr;
}

std::vector<win::Fighting::FighterCollider>* FightingCharacterWorkspace::activeBoxVector(
    win::Fighting::MoveData& move) {
    switch (m_selectedBoxList) {
    case BoxListKind::Hitbox: return &move.hitboxes;
    case BoxListKind::Hurtbox: return &move.hurtboxes;
    case BoxListKind::Pushbox: return &move.pushboxes;
    }
    return &move.hitboxes;
}

win::Fighting::FighterCollider* FightingCharacterWorkspace::selectedBox() {
    auto* move = selectedMove();
    if (!move) return nullptr;
    auto* vec = activeBoxVector(*move);
    if (!vec || m_selectedBoxIndex < 0 ||
        m_selectedBoxIndex >= static_cast<int>(vec->size())) {
        return nullptr;
    }
    return &(*vec)[static_cast<std::size_t>(m_selectedBoxIndex)];
}

sf::FloatRect FightingCharacterWorkspace::previewBounds(const sf::RenderWindow& window) const {
    const sf::Vector2u ws = window.getSize();
    const ImVec2 ds = ImGui::GetIO().DisplaySize;
    const float sx = std::max(0.01f, static_cast<float>(ws.x) / std::max(1.f, ds.x));
    const float sy = std::max(0.01f, static_cast<float>(ws.y) / std::max(1.f, ds.y));
    const float left = 290.f * sx;
    const float right = 390.f * sx;
    const float topInset = m_topInset >= 0.f ? m_topInset : ImGui::GetFrameHeight();
    const float top = (topInset + 36.f) * sy;
    const float bottom = m_liveMode ? 24.f * sy : 108.f * sy;
    return sf::FloatRect(
        {left, top},
        {std::max(1.f, static_cast<float>(ws.x) - left - right),
         std::max(1.f, static_cast<float>(ws.y) - top - bottom)});
}

sf::Vector2f FightingCharacterWorkspace::previewViewSize(const sf::FloatRect& canvas) const {
    return {canvas.size.x / std::max(0.25f, m_zoom),
            canvas.size.y / std::max(0.25f, m_zoom)};
}

sf::Vector2f FightingCharacterWorkspace::previewViewCenter() const {
    return {m_pan.x, -48.f + m_pan.y};
}

sf::Vector2f FightingCharacterWorkspace::screenToWorld(
    sf::Vector2i pixel, const sf::FloatRect& canvas) const {
    const sf::Vector2f vs = previewViewSize(canvas);
    const sf::Vector2f vc = previewViewCenter();
    const float u = (static_cast<float>(pixel.x) - canvas.position.x) /
                    std::max(1.f, canvas.size.x);
    const float v = (static_cast<float>(pixel.y) - canvas.position.y) /
                    std::max(1.f, canvas.size.y);
    return {vc.x + (u - 0.5f) * vs.x, vc.y + (v - 0.5f) * vs.y};
}

void FightingCharacterWorkspace::enterLiveTest() {
    m_liveMode = true;
    m_livePaused = false;
    m_liveAccum = 0.f;
    m_dummyTimer = 0.f;
    m_liveLastEvent = "Test Live actif (FightingGameManager natif 60 Hz)";
    m_liveLastDamage = 0;
    m_liveLastHitstun = 0;
    m_liveLastBlockstun = 0;

    if (m_liveP1) m_liveManager.removeFighter(m_liveP1);
    if (m_liveP2) m_liveManager.removeFighter(m_liveP2);
    m_liveP1 = nullptr;
    m_liveP2 = nullptr;

    m_liveManager.setStageBounds(kStageLeft, kStageRight);
    m_liveManager.setSpawnPoints({-120.f, kGroundY}, {120.f, kGroundY});
    if (m_audioManager) {
        m_liveManager.setAudioManager(*m_audioManager);
    }

    auto p1Data = m_character;
    if (p1Data.id.empty()) p1Data.id = "live_p1";
    auto p2Data = p1Data;
    p2Data.id = p1Data.id + "_dummy";

    m_liveManager.registerCharacter(p1Data);
    m_liveManager.registerCharacter(p2Data);

    m_liveP1 = m_liveManager.createFighter(p1Data.id, m_liveP1Entity);
    m_liveP2 = m_liveManager.createFighter(p2Data.id, m_liveP2Entity);

    if (m_liveP1) {
        m_liveP1->setGroundY(kGroundY);
        if (m_audioManager) m_liveP1->setAudioManager(*m_audioManager);
        if (m_particles) m_liveP1->setParticleSystem(m_particles->getSystem());
        m_liveP1->setOnHitDealt([this](win::Fighting::FighterComponent&, const win::Fighting::HitResult& res) {
            m_liveLastDamage = res.damage;
            m_liveLastHitstun = res.stun;
            m_liveLastBlockstun = res.blockStun;
            m_liveLastEvent = res.blocked
                ? ("BLOQUÉ : " + res.moveId + "  (chip " + std::to_string(res.damage) + ", bStun " + std::to_string(res.blockStun) + "f)")
                : ("TOUCHÉ : " + res.moveId + (res.counter ? " [COUNTER]" : "") +
                   "  (dmg " + std::to_string(res.damage) + ", hStun " + std::to_string(res.stun) + "f)");
            if (m_particles && !res.hitEffect.empty()) {
                m_particles->triggerEffect(res.hitEffect, m_liveP2Entity.getPosition() + sf::Vector2f{0.f, -50.f});
            }
        });
    }
    if (m_liveP2) {
        m_liveP2->setGroundY(kGroundY);
        if (m_audioManager) m_liveP2->setAudioManager(*m_audioManager);
        if (m_particles) m_liveP2->setParticleSystem(m_particles->getSystem());
    }

    m_liveManager.startGame(99, 0.f);
    m_liveManager.startRound();
    m_liveSyncDirty = false;
    m_status = "Mode Test Live lancé sur WinEngine FightingGameManager.";
}

void FightingCharacterWorkspace::syncLiveCharacter(bool resetPositions) {
    if (!m_liveMode) return;
    const sf::Vector2f p1Pos = (!resetPositions && m_liveP1 && m_liveP1->getEntity())
        ? m_liveP1Entity.getPosition() : sf::Vector2f{-120.f, kGroundY};
    const sf::Vector2f p2Pos = (!resetPositions && m_liveP2 && m_liveP2->getEntity())
        ? m_liveP2Entity.getPosition() : sf::Vector2f{120.f, kGroundY};

    if (m_liveP1) m_liveManager.removeFighter(m_liveP1);
    if (m_liveP2) m_liveManager.removeFighter(m_liveP2);
    m_liveP1 = nullptr;
    m_liveP2 = nullptr;

    m_liveManager.setStageBounds(kStageLeft, kStageRight);
    m_liveManager.setSpawnPoints({-120.f, kGroundY}, {120.f, kGroundY});

    auto p1Data = m_character;
    if (p1Data.id.empty()) p1Data.id = "live_p1";
    auto p2Data = p1Data;
    p2Data.id = p1Data.id + "_dummy";

    m_liveManager.registerCharacter(p1Data);
    m_liveManager.registerCharacter(p2Data);

    m_liveP1 = m_liveManager.createFighter(p1Data.id, m_liveP1Entity);
    m_liveP2 = m_liveManager.createFighter(p2Data.id, m_liveP2Entity);

    if (m_liveP1) {
        m_liveP1->setGroundY(kGroundY);
        m_liveP1Entity.setPosition({p1Pos.x, kGroundY});
        if (m_audioManager) m_liveP1->setAudioManager(*m_audioManager);
        if (m_particles) m_liveP1->setParticleSystem(m_particles->getSystem());
        m_liveP1->setOnHitDealt([this](win::Fighting::FighterComponent&, const win::Fighting::HitResult& res) {
            m_liveLastDamage = res.damage;
            m_liveLastHitstun = res.stun;
            m_liveLastBlockstun = res.blockStun;
            m_liveLastEvent = res.blocked
                ? ("BLOQUÉ : " + res.moveId + "  (chip " + std::to_string(res.damage) + ", bStun " + std::to_string(res.blockStun) + "f)")
                : ("TOUCHÉ : " + res.moveId + (res.counter ? " [COUNTER]" : "") +
                   "  (dmg " + std::to_string(res.damage) + ", hStun " + std::to_string(res.stun) + "f)");
            if (m_particles && !res.hitEffect.empty()) {
                m_particles->triggerEffect(res.hitEffect, m_liveP2Entity.getPosition() + sf::Vector2f{0.f, -50.f});
            }
        });
    }
    if (m_liveP2) {
        m_liveP2->setGroundY(kGroundY);
        m_liveP2Entity.setPosition({p2Pos.x, kGroundY});
        if (m_audioManager) m_liveP2->setAudioManager(*m_audioManager);
        if (m_particles) m_liveP2->setParticleSystem(m_particles->getSystem());
    }
    m_liveSyncDirty = false;
    m_liveLastEvent = "Combattant synchronisé avec vos dernières modifications.";
    m_status = "Test Live actualisé.";
}

FightingCharacterWorkspace::Snapshot FightingCharacterWorkspace::captureSnapshot() const {
    return {m_character, m_selectedMoveId, m_selectedBoxList, m_selectedBoxIndex, m_currentFrame};
}

void FightingCharacterWorkspace::applySnapshot(const Snapshot& snap) {
    m_character = snap.character;
    rebuildMoveOrder();
    m_selectedMoveId = (m_character.moves.count(snap.selectedMoveId) > 0)
        ? snap.selectedMoveId
        : (m_moveOrder.empty() ? std::string{} : m_moveOrder.front());
    m_selectedBoxList = snap.selectedBoxList;
    m_selectedBoxIndex = snap.selectedBoxIndex;
    m_currentFrame = std::max(0, snap.currentFrame);
    m_dirty = true;
    m_liveSyncDirty = m_liveMode;
    syncCharacterBuffers();
    syncMoveBuffers();
    syncMotionBuffers();
    if (m_liveMode) syncLiveCharacter(false);
}

void FightingCharacterWorkspace::pushHistory(const char* label) {
    m_history.push(captureSnapshot(), label ? label : "Modification combattant");
    m_liveSyncDirty = m_liveMode;
}

void FightingCharacterWorkspace::undo() {
    Snapshot restored;
    if (m_history.undo(captureSnapshot(), restored)) {
        applySnapshot(restored);
        m_status = "Action combattant annulée.";
    }
}

void FightingCharacterWorkspace::redo() {
    Snapshot restored;
    if (m_history.redo(captureSnapshot(), restored)) {
        applySnapshot(restored);
        m_status = "Action combattant rétablie.";
    }
}

void FightingCharacterWorkspace::jumpToUndo(std::size_t idx) {
    Snapshot restored;
    if (m_history.jumpToUndo(idx, captureSnapshot(), restored)) {
        applySnapshot(restored);
        m_status = "Retour à l'étape combattant sélectionnée.";
    }
}

void FightingCharacterWorkspace::jumpToRedo(std::size_t idx) {
    Snapshot restored;
    if (m_history.jumpToRedo(idx, captureSnapshot(), restored)) {
        applySnapshot(restored);
        m_status = "Étape combattant rétablie.";
    }
}

void FightingCharacterWorkspace::deleteSelectedBox() {
    auto* move = selectedMove();
    if (!move) return;
    auto* vec = activeBoxVector(*move);
    if (!vec || m_selectedBoxIndex < 0 || m_selectedBoxIndex >= static_cast<int>(vec->size())) return;
    pushHistory("Suppression box");
    vec->erase(vec->begin() + m_selectedBoxIndex);
    m_selectedBoxIndex = vec->empty() ? -1 : std::min(m_selectedBoxIndex, static_cast<int>(vec->size()) - 1);
    m_dirty = true;
    m_liveSyncDirty = m_liveMode;
    m_status = "Box supprimée.";
}

void FightingCharacterWorkspace::exitLiveTest() {
    if (!m_liveMode) return;
    m_liveMode = false;
    m_liveManager.endGame();
    if (m_liveP1) m_liveManager.removeFighter(m_liveP1);
    if (m_liveP2) m_liveManager.removeFighter(m_liveP2);
    m_liveP1 = nullptr;
    m_liveP2 = nullptr;
    m_liveKeyLeft = m_liveKeyRight = m_liveKeyUp = m_liveKeyDown = false;
    m_status = "Retour en mode édition.";
}

void FightingCharacterWorkspace::stepLiveSimulation(float simDt) {
    if (!m_liveMode || !m_liveP1 || !m_liveP2) return;

    // P1 input
    if (!m_liveP1->isAttacking() && !m_liveP1->isInHitstun() && !m_liveP1->isInBlockstun()) {
        if (m_liveKeyDown) {
            m_liveP1->crouch();
        } else {
            m_liveP1->stand();
            if (m_liveKeyLeft) m_liveP1->moveLeft();
            else if (m_liveKeyRight) m_liveP1->moveRight();
            else m_liveP1->stopMoving();
        }
        if (m_liveKeyUp) {
            m_liveP1->jump();
            m_liveKeyUp = false;
        }
    }

    // P2 dummy behavior
    m_dummyTimer += simDt;
    const auto mode = static_cast<DummyMode>(m_dummyMode);
    m_liveP2->block(mode == DummyMode::Guard);
    if (mode == DummyMode::Crouch) {
        m_liveP2->crouch();
    } else {
        m_liveP2->stand();
        m_liveP2->stopMoving();
    }
    if (mode == DummyMode::Jump && m_dummyTimer >= 1.2f) {
        m_dummyTimer = 0.f;
        m_liveP2->jump();
    } else if (mode == DummyMode::RepeatSelectedMove && m_dummyTimer >= 1.5f) {
        m_dummyTimer = 0.f;
        if (!m_selectedMoveId.empty() && m_liveP2->hasMove(m_selectedMoveId)) {
            m_liveP2->executeMove(m_selectedMoveId);
        }
    }

    m_liveP1Entity.update(simDt);
    m_liveP2Entity.update(simDt);
    m_liveManager.update(simDt);
    if (m_particles) m_particles->update(simDt);
}

void FightingCharacterWorkspace::handleEvent(const sf::Event& event, const sf::RenderWindow& window) {
    m_lastCanvasBounds = previewBounds(window);

    if (m_liveMode) {
        if (const auto* key = event.getIf<sf::Event::KeyPressed>()) {
            if (ImGui::GetIO().WantTextInput) return;
            if (key->code == sf::Keyboard::Key::Left || key->code == sf::Keyboard::Key::A || key->code == sf::Keyboard::Key::Q)
                m_liveKeyLeft = true;
            else if (key->code == sf::Keyboard::Key::Right || key->code == sf::Keyboard::Key::D)
                m_liveKeyRight = true;
            else if (key->code == sf::Keyboard::Key::Up || key->code == sf::Keyboard::Key::W || key->code == sf::Keyboard::Key::Z)
                m_liveKeyUp = true;
            else if (key->code == sf::Keyboard::Key::Down || key->code == sf::Keyboard::Key::S)
                m_liveKeyDown = true;
            else if (key->code == sf::Keyboard::Key::J && m_liveP1) {
                if (m_liveP1->hasMove("light")) m_liveP1->executeMove("light");
                else if (!m_moveOrder.empty()) m_liveP1->executeMove(m_moveOrder[0]);
            } else if (key->code == sf::Keyboard::Key::K && m_liveP1) {
                if (m_liveP1->hasMove("heavy")) m_liveP1->executeMove("heavy");
                else if (m_moveOrder.size() > 1) m_liveP1->executeMove(m_moveOrder[1]);
            } else if (key->code == sf::Keyboard::Key::L && m_liveP1) {
                if (m_liveP1->hasMove("special")) m_liveP1->executeMove("special");
                else if (m_moveOrder.size() > 2) m_liveP1->executeMove(m_moveOrder[2]);
            } else if (key->code == sf::Keyboard::Key::Space) {
                if (m_liveP1 && !m_selectedMoveId.empty() && m_liveP1->hasMove(m_selectedMoveId)) {
                    m_liveP1->executeMove(m_selectedMoveId);
                }
            }
        } else if (const auto* key = event.getIf<sf::Event::KeyReleased>()) {
            if (key->code == sf::Keyboard::Key::Left || key->code == sf::Keyboard::Key::A || key->code == sf::Keyboard::Key::Q)
                m_liveKeyLeft = false;
            else if (key->code == sf::Keyboard::Key::Right || key->code == sf::Keyboard::Key::D)
                m_liveKeyRight = false;
            else if (key->code == sf::Keyboard::Key::Down || key->code == sf::Keyboard::Key::S)
                m_liveKeyDown = false;
        }
        return;
    }

    // Editor viewport mouse interaction (drag/resize boxes + pan + zoom)
    if (const auto* key = event.getIf<sf::Event::KeyPressed>()) {
        if (!ImGui::GetIO().WantTextInput) {
            if (key->code == sf::Keyboard::Key::Space) { m_spaceHeld = true; m_spaceUsed = false; }
            else if (key->code == sf::Keyboard::Key::Home) { resetEditorView(); }
            else if (key->code == sf::Keyboard::Key::Delete ||
                     key->code == sf::Keyboard::Key::Backspace) {
                deleteSelectedBox();
            }
            else if (key->code == sf::Keyboard::Key::Comma && m_currentFrame > 0) --m_currentFrame;
            else if (key->code == sf::Keyboard::Key::Period) {
                if (auto* m = selectedMove()) {
                    m_currentFrame = std::min(std::max(0, m->totalFrames - 1), m_currentFrame + 1);
                }
            }
        }
    }
    if (const auto* key = event.getIf<sf::Event::KeyReleased>()) {
        if (key->code == sf::Keyboard::Key::Space && m_spaceHeld) {
            m_spaceHeld = false;
            if (!m_spaceUsed) m_playing = !m_playing;
        }
    }
    if (event.is<sf::Event::FocusLost>()) { m_spaceHeld = false; m_dragMode = 0; }
    if (const auto* wheel = event.getIf<sf::Event::MouseWheelScrolled>()) {
        if (!ImGui::GetIO().WantCaptureMouse &&
            m_lastCanvasBounds.contains({static_cast<float>(wheel->position.x),
                                         static_cast<float>(wheel->position.y)})) {
            const sf::Vector2f worldBefore = screenToWorld(wheel->position, m_lastCanvasBounds);
            m_zoom = std::clamp(m_zoom * std::pow(1.15f, wheel->delta), 0.5f, 10.f);
            const sf::Vector2f worldAfter = screenToWorld(wheel->position, m_lastCanvasBounds);
            m_pan += (worldBefore - worldAfter);
        }
        return;
    }
    if (const auto* released = event.getIf<sf::Event::MouseButtonReleased>()) {
        if (released->button == sf::Mouse::Button::Middle ||
            released->button == sf::Mouse::Button::Right ||
            released->button == sf::Mouse::Button::Left) {
            if ((m_dragMode == 2 || m_dragMode == 3) && m_dragChanged) {
                m_history.push(m_dragStartSnapshot,
                               m_dragMode == 3 ? "Redimensionnement box" : "Déplacement box");
                m_liveSyncDirty = m_liveMode;
            }
            m_dragMode = 0;
            m_dragChanged = false;
        }
        return;
    }
    if (const auto* pressed = event.getIf<sf::Event::MouseButtonPressed>()) {
        if (ImGui::GetIO().WantCaptureMouse) return;
        const sf::Vector2f px{static_cast<float>(pressed->position.x),
                              static_cast<float>(pressed->position.y)};
        if (!m_lastCanvasBounds.contains(px)) return;

        if (pressed->button == sf::Mouse::Button::Middle ||
            pressed->button == sf::Mouse::Button::Right ||
            (pressed->button == sf::Mouse::Button::Left && m_spaceHeld)) {
            m_spaceUsed = true;
            m_dragMode = 1;
            m_lastPanMouse = pressed->position;
            return;
        }
        if (pressed->button == sf::Mouse::Button::Left) {
            const sf::Vector2f world = screenToWorld(pressed->position, m_lastCanvasBounds);
            if (auto* box = selectedBox()) {
                const sf::Vector2f o = box->offset;
                const sf::Vector2f e = o + box->bounds.size;
                const sf::Vector2f corners[] = {o, {e.x, o.y}, e, {o.x, e.y}};
                const float reach = 9.f / m_zoom;   // 9 px écran, quel que soit le zoom
                for (int handle = 0; handle < 4; ++handle) {
                    if (std::abs(world.x - corners[handle].x) <= reach &&
                        std::abs(world.y - corners[handle].y) <= reach) {
                        m_dragStartSnapshot = captureSnapshot();
                        m_dragChanged = false;
                        m_dragMode = 3;
                        m_resizeHandle = handle;
                        m_dragStartWorld = world;
                        m_dragStartOffset = box->offset;
                        m_dragStartSize = box->bounds.size;
                        return;
                    }
                }
                const sf::FloatRect r(box->offset, box->bounds.size);
                if (r.contains(world)) {
                    m_dragStartSnapshot = captureSnapshot();
                    m_dragChanged = false;
                    m_dragMode = 2;
                    m_dragStartWorld = world;
                    m_dragStartOffset = box->offset;
                    return;
                }
            }
            // Pick another box from current move (en ordre inverse = box au premier plan d'abord)
            if (auto* move = selectedMove()) {
                const auto tryPick = [&](BoxListKind kind,
                                         const std::vector<win::Fighting::FighterCollider>& list) {
                    for (std::size_t idx = list.size(); idx > 0; --idx) {
                        const std::size_t i = idx - 1;
                        const sf::FloatRect r(list[i].offset, list[i].bounds.size);
                        if (r.contains(world)) {
                            m_selectedBoxList = kind;
                            m_selectedBoxIndex = static_cast<int>(i);
                            m_dragStartSnapshot = captureSnapshot();
                            m_dragChanged = false;
                            m_dragMode = 2;
                            m_dragStartWorld = world;
                            m_dragStartOffset = list[i].offset;
                            return true;
                        }
                    }
                    return false;
                };
                if (!tryPick(BoxListKind::Hitbox, move->hitboxes) &&
                    !tryPick(BoxListKind::Hurtbox, move->hurtboxes)) {
                    tryPick(BoxListKind::Pushbox, move->pushboxes);
                }
            }
            // Clic gauche sur le vide : glisser déplace la vue.
            if (m_dragMode == 0) {
                m_dragMode = 1;
                m_lastPanMouse = pressed->position;
            }
        }
        return;
    }
    if (const auto* moved = event.getIf<sf::Event::MouseMoved>()) {
        if (m_dragMode == 1) {
            m_pan.x -= static_cast<float>(moved->position.x - m_lastPanMouse.x) / m_zoom;
            m_pan.y -= static_cast<float>(moved->position.y - m_lastPanMouse.y) / m_zoom;
            m_lastPanMouse = moved->position;
        } else if (m_dragMode == 2 || m_dragMode == 3) {
            if (auto* box = selectedBox()) {
                const sf::Vector2f world = screenToWorld(moved->position, m_lastCanvasBounds);
                const sf::Vector2f delta = world - m_dragStartWorld;
                if (m_dragMode == 2) {
                    box->offset = snapVectorToGrid(m_dragStartOffset + delta, m_snapEnabled, m_gridStep);
                } else {
                    const float step = m_snapEnabled ? m_gridStep : 0.f;
                    const sf::FloatRect resized = detail::resizeRectByCorner(
                        {m_dragStartOffset, m_dragStartSize}, m_resizeHandle, delta, step);
                    box->offset = resized.position;
                    box->bounds.size = resized.size;
                }
                m_dragChanged = true;
                m_dirty = true;
            }
        }
    }
}

void FightingCharacterWorkspace::update(float dt) {
    if (m_liveMode) {
        if (m_livePaused) return;
        m_liveAccum += std::min(dt, 0.05f);
        while (m_liveAccum >= kFixedDt) {
            m_liveAccum -= kFixedDt;
            stepLiveSimulation(kFixedDt);
        }
        return;
    }
    if (m_playing) {
        if (auto* move = selectedMove(); move && move->totalFrames > 0) {
            m_frameTimer += dt;
            while (m_frameTimer >= kFixedDt) {
                m_frameTimer -= kFixedDt;
                m_currentFrame = (m_currentFrame + 1) % move->totalFrames;
            }
        }
    }
}

void FightingCharacterWorkspace::renderPreview(sf::RenderWindow& window) {
    const sf::FloatRect canvas = previewBounds(window);
    m_lastCanvasBounds = canvas;
    if (m_liveMode) {
        renderLivePreview(window, canvas);
    } else {
        renderEditorPreview(window, canvas);
    }
}

void FightingCharacterWorkspace::renderEditorPreview(
    sf::RenderWindow& window, const sf::FloatRect& canvas) {
    const sf::Vector2u ws = window.getSize();
    const sf::Vector2f vs = previewViewSize(canvas);
    const sf::Vector2f vc = previewViewCenter();

    sf::View view;
    view.setCenter(vc);
    view.setSize(vs);
    view.setViewport(sf::FloatRect(
        {canvas.position.x / static_cast<float>(ws.x),
         canvas.position.y / static_cast<float>(ws.y)},
        {canvas.size.x / static_cast<float>(ws.x),
         canvas.size.y / static_cast<float>(ws.y)}));

    const sf::View prev = window.getView();
    window.setView(view);

    if (m_showGrid) {
        drawAdaptiveViewportGrid(window, view, canvas, m_gridStep, m_showOrigin);
    } else {
        sf::RectangleShape bg(vs);
        bg.setPosition({vc.x - vs.x * 0.5f, vc.y - vs.y * 0.5f});
        bg.setFillColor(sf::Color(21, 27, 36));
        window.draw(bg);
        if (m_showOrigin) {
            sf::RectangleShape ground({vs.x, 1.5f / m_zoom});
            ground.setPosition({vc.x - vs.x * 0.5f, 0.f});
            ground.setFillColor(sf::Color(220, 96, 96, 235));
            window.draw(ground);
            sf::RectangleShape yAxis({1.5f / m_zoom, vs.y});
            yAxis.setPosition({0.f, vc.y - vs.y * 0.5f});
            yAxis.setFillColor(sf::Color(92, 184, 220, 235));
            window.draw(yAxis);
        }
    }

    // Draw animation clip frame or silhouette
    if (m_hasPreviewClip && m_hasPreviewTexture && !m_previewClip.frames.empty()) {
        const std::size_t idx = static_cast<std::size_t>(m_currentFrame) % m_previewClip.frames.size();
        const auto& fr = m_previewClip.frames[idx];
        if (m_onionSkin) {
            for (const auto& ghost : detail::onionSkinFrames(
                     static_cast<int>(idx), static_cast<int>(m_previewClip.frames.size()), 1, 1, true)) {
                const auto& other = m_previewClip.frames[static_cast<std::size_t>(ghost.index)];
                sf::Sprite shadow(m_previewTexture);
                shadow.setTextureRect(sf::IntRect({other.x, other.y}, {other.w, other.h}));
                shadow.setOrigin({other.pivotX * other.w, other.pivotY * other.h});
                shadow.setColor(detail::onionSkinColor(ghost.offset, 0.4f));
                window.draw(shadow);
            }
        }
        sf::Sprite sp(m_previewTexture);
        sp.setTextureRect(sf::IntRect({fr.x, fr.y}, {fr.w, fr.h}));
        sp.setOrigin({fr.pivotX * fr.w, fr.pivotY * fr.h});
        sp.setPosition({0.f, 0.f});
        window.draw(sp);
    } else if (m_showSilhouette) {
        drawFighterSilhouette(window, {0.f, 0.f}, true, false,
                              sf::Color(70, 175, 235, 115), "Guide");
    }

    // Draw move boxes matching Fighting.cpp offset + size coordinates (selected drawn last on top)
    if (const auto* move = selectedMove()) {
        const auto drawOneBox = [&](const win::Fighting::FighterCollider& b, bool isSel) {
            const bool activeNow = b.active && (m_currentFrame >= b.startFrame && m_currentFrame <= b.endFrame);
            const sf::Color base = boxColor(b.type);
            const sf::Color stroke = isSel
                ? sf::Color(brighten(base, 55).r, brighten(base, 55).g, brighten(base, 55).b, activeNow ? 245 : 140)
                : sf::Color(base.r, base.g, base.b, activeNow ? 200 : 52);
            const sf::Color fill = activeNow
                ? sf::Color(base.r, base.g, base.b, isSel ? 42 : 20)
                : sf::Color(0, 0, 0, 0);

            sf::RectangleShape rect(b.bounds.size);
            rect.setPosition(b.offset);
            rect.setFillColor(fill);
            rect.setOutlineThickness((isSel ? 1.6f : (activeNow ? 1.2f : 1.0f)) / std::max(0.25f, m_zoom));
            rect.setOutlineColor(stroke);
            window.draw(rect);

            if (isSel) {
                const sf::Vector2f o = b.offset;
                const sf::Vector2f e = o + b.bounds.size;
                // Subtile croix centrale
                const sf::Vector2f center = (o + e) * 0.5f;
                const float dotR = 2.2f / std::max(0.25f, m_zoom);
                sf::CircleShape dot(dotR);
                dot.setOrigin({dotR, dotR});
                dot.setPosition(center);
                dot.setFillColor(sf::Color(255, 255, 255, 190));
                dot.setOutlineColor(sf::Color(15, 20, 28, 220));
                dot.setOutlineThickness(0.8f / std::max(0.25f, m_zoom));
                window.draw(dot);

                // 4 poignées fines (5 px écran) avec halo sombre pour un rendu précis et lisible
                const float side = 5.f / std::max(0.25f, m_zoom);
                const sf::Color handleFill = brighten(base, 70);
                for (const sf::Vector2f corner : {o, sf::Vector2f{e.x, o.y}, e, sf::Vector2f{o.x, e.y}}) {
                    sf::RectangleShape handle({side, side});
                    handle.setOrigin({side * 0.5f, side * 0.5f});
                    handle.setPosition(corner);
                    handle.setFillColor(sf::Color(handleFill.r, handleFill.g, handleFill.b, 245));
                    handle.setOutlineColor(sf::Color(15, 20, 28, 235));
                    handle.setOutlineThickness(1.f / std::max(0.25f, m_zoom));
                    window.draw(handle);
                }
            }
        };

        const win::Fighting::FighterCollider* deferredSel = nullptr;
        const auto drawList = [&](BoxListKind kind,
                                  const std::vector<win::Fighting::FighterCollider>& list) {
            for (std::size_t i = 0; i < list.size(); ++i) {
                const bool isSel = (m_selectedBoxList == kind && m_selectedBoxIndex == static_cast<int>(i));
                if (isSel) {
                    deferredSel = &list[i];
                } else {
                    drawOneBox(list[i], false);
                }
            }
        };
        drawList(BoxListKind::Pushbox, move->pushboxes);
        drawList(BoxListKind::Hurtbox, move->hurtboxes);
        drawList(BoxListKind::Hitbox, move->hitboxes);
        if (deferredSel) {
            drawOneBox(*deferredSel, true);
        }
    }

    window.setView(prev);
    if (m_showOrigin) {
        drawViewportOriginLabels(window, view, canvas, true);
    }
}

void FightingCharacterWorkspace::renderLivePreview(
    sf::RenderWindow& window, const sf::FloatRect& canvas) {
    const sf::Vector2u ws = window.getSize();
    sf::View view;
    view.setCenter({0.f, -90.f});
    const float worldW = 760.f;
    const float aspect = canvas.size.y / std::max(1.f, canvas.size.x);
    view.setSize({worldW, worldW * aspect});
    view.setViewport(sf::FloatRect(
        {canvas.position.x / static_cast<float>(ws.x),
         canvas.position.y / static_cast<float>(ws.y)},
        {canvas.size.x / static_cast<float>(ws.x),
         canvas.size.y / static_cast<float>(ws.y)}));

    const sf::View prev = window.getView();
    window.setView(view);

    drawAdaptiveViewportGrid(window, view, canvas, 32.f, true);

    // Stage floor & bounds (aligné avec le bas réel de la pushbox : y + m_liveGroundOffset)
    const float visualFloorY = kGroundY + m_liveGroundOffset;
    sf::RectangleShape floor({kStageRight - kStageLeft + 120.f, 14.f});
    floor.setPosition({kStageLeft - 60.f, visualFloorY});
    floor.setFillColor(sf::Color(44, 58, 78));
    floor.setOutlineThickness(1.5f);
    floor.setOutlineColor(sf::Color(110, 165, 220, 180));
    window.draw(floor);

    sf::RectangleShape wallL({4.f, 280.f});
    wallL.setPosition({kStageLeft, visualFloorY - 280.f});
    wallL.setFillColor(sf::Color(90, 120, 155, 160));
    window.draw(wallL);
    sf::RectangleShape wallR({4.f, 280.f});
    wallR.setPosition({kStageRight, visualFloorY - 280.f});
    wallR.setFillColor(sf::Color(90, 120, 155, 160));
    window.draw(wallR);

    const auto drawFighter = [&](win::Fighting::FighterComponent* fc, sf::Color col) {
        if (!fc || !fc->getEntity()) return;
        const auto pos = fc->getEntity()->getPosition();
        const bool right = fc->getFacing() == "right";
        const bool crouch = fc->getState() == win::Fighting::FighterState::Crouching;
        if (m_showSilhouette) {
            drawFighterSilhouette(window, {pos.x, pos.y + m_liveGroundOffset}, right, crouch,
                                  col, fighterStateName(fc->getState()));
        }

        if (m_liveShowBoxes) {
            const auto push = fc->getPushbox();
            sf::RectangleShape pr(push.size);
            pr.setPosition(push.position);
            pr.setFillColor(sf::Color(70, 150, 255, 25));
            pr.setOutlineThickness(1.5f);
            pr.setOutlineColor(sf::Color(75, 165, 255, 210));
            window.draw(pr);

            for (const auto& hurt : fc->getActiveHurtboxes()) {
                sf::RectangleShape hr(hurt.bounds.size);
                hr.setPosition(hurt.bounds.position);
                hr.setFillColor(sf::Color(65, 215, 145, 35));
                hr.setOutlineThickness(1.5f);
                hr.setOutlineColor(sf::Color(70, 220, 150, 220));
                window.draw(hr);
            }
            for (const auto& hit : fc->getActiveHitboxes()) {
                sf::RectangleShape htr(hit.bounds.size);
                htr.setPosition(hit.bounds.position);
                htr.setFillColor(sf::Color(255, 80, 70, 65));
                htr.setOutlineThickness(2.f);
                htr.setOutlineColor(sf::Color(255, 95, 85, 245));
                window.draw(htr);
            }
        }
    };

    drawFighter(m_liveP1, sf::Color(65, 185, 245));
    drawFighter(m_liveP2, sf::Color(240, 120, 80));

    if (m_particles) {
        m_particles->getSystem().render(window);
    }

    window.setView(prev);
    drawViewportOriginLabels(window, view, canvas, true);
}

void FightingCharacterWorkspace::triggerTestSound(const std::string& id) {
    if (m_audio && !id.empty()) {
        m_audio->playPreview(id);
    }
}

void FightingCharacterWorkspace::triggerTestEffect(const std::string& id) {
    if (m_particles && !id.empty()) {
        m_particles->triggerEffect(id, {0.f, -50.f});
    }
}

void FightingCharacterWorkspace::renderUi() {
    const float topInset = m_topInset >= 0.f ? m_topInset : ImGui::GetFrameHeight();
    const ImVec2 ds = ImGui::GetIO().DisplaySize;

    // Top context bar
    ImGui::SetNextWindowPos(ImVec2(0.f, topInset), ImGuiCond_Always);
    ImGui::SetNextWindowSize(ImVec2(ds.x, 36.f), ImGuiCond_Always);
    if (ImGui::Begin("##fighter-topbar", nullptr,
                     ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoMove |
                     ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse |
                     ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoSavedSettings)) {
        if (ImGui::Button("Nouveau")) newCharacter();
        ImGui::SameLine();
        if (ImGui::Button("Ouvrir...") && m_filePicker) {
            std::string err;
            if (auto p = m_filePicker(false, "character", m_path, &err)) {
                loadFile(*p, &err);
            } else if (!err.empty()) {
                m_status = err;
            }
        }
        ImGui::SameLine();
        if (ImGui::Button("Sauvegarder")) {
            std::string err;
            if (m_path.empty() && m_filePicker) {
                if (auto p = m_filePicker(true, "character",
                                          std::filesystem::path(m_character.id + ".fighter.json"), &err)) {
                    saveFileAs(*p, &err);
                }
            } else if (!saveFile(&err) && !err.empty()) {
                m_status = err;
            }
        }
        ImGui::SameLine();
        if (ImGui::Button("+ Pack exemple")) loadStarterTemplate();
        ImGui::SameLine();
        ImGui::Text("  |  %s%s", m_character.displayName.c_str(), m_dirty ? " *" : "");
        ImGui::SameLine(std::max(470.f, ds.x - (m_liveMode ? 350.f : 190.f)));
        if (!m_liveMode) {
            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.14f, 0.52f, 0.36f, 1.f));
            if (ImGui::Button("TEST LIVE (60 Hz)", ImVec2(170.f, 0.f))) enterLiveTest();
            ImGui::PopStyleColor();
        } else {
            if (ImGui::Button("Actualiser (Sync)", ImVec2(148.f, 0.f))) syncLiveCharacter(false);
            ImGui::SameLine();
            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.66f, 0.24f, 0.22f, 1.f));
            if (ImGui::Button("QUITTER TEST LIVE", ImVec2(170.f, 0.f))) exitLiveTest();
            ImGui::PopStyleColor();
        }
    }
    ImGui::End();

    if (m_liveMode) renderLivePanels();
    else renderEditorPanels();
}

void FightingCharacterWorkspace::renderEditorPanels() {
    const float topInset = m_topInset >= 0.f ? m_topInset : ImGui::GetFrameHeight();
    const float barBottom = topInset + 36.f;
    const ImVec2 ds = ImGui::GetIO().DisplaySize;
    const float sideH = std::max(160.f, ds.y - barBottom);
    const float timelineH = 108.f;

    // Left: Fighter identity + Moves list
    ImGui::SetNextWindowPos(ImVec2(0.f, barBottom), ImGuiCond_Always);
    ImGui::SetNextWindowSize(ImVec2(290.f, sideH), ImGuiCond_Always);
    if (ImGui::Begin("Combattant & Coups", nullptr,
                     ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize |
                     ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings)) {
        if (ImGui::CollapsingHeader("Identité", ImGuiTreeNodeFlags_DefaultOpen)) {
            if (ImGui::InputText("ID", m_idBuf.data(), m_idBuf.size())) {
                m_character.id = m_idBuf.data();
                m_dirty = true;
            }
            if (ImGui::InputText("Nom", m_nameBuf.data(), m_nameBuf.size())) {
                m_character.name = m_nameBuf.data();
                m_dirty = true;
            }
            if (ImGui::InputText("Affiché", m_displayNameBuf.data(), m_displayNameBuf.size())) {
                m_character.displayName = m_displayNameBuf.data();
                m_dirty = true;
            }
        }
        ImGui::Separator();
        ImGui::Text("Coups (%zu)", m_moveOrder.size());
        ImGui::SetNextItemWidth(-1.f);
        ImGui::InputTextWithHint("##mvfilter", "Filtrer coups...", m_moveFilter.data(), m_moveFilter.size());
        ImGui::SetNextItemWidth(170.f);
        ImGui::InputText("##newmv", m_newMoveId.data(), m_newMoveId.size());
        ImGui::SameLine();
        if (ImGui::Button("+ Coup") && m_newMoveId[0] != '\0') {
            std::string id = m_newMoveId.data();
            if (m_character.moves.find(id) == m_character.moves.end()) {
                win::Fighting::MoveData m;
                m.id = id;
                m.name = id;
                m.displayName = id;
                m.startupFrames = 6;
                m.activeFrames = 4;
                m.recoveryFrames = 10;
                m.totalFrames = 20;
                m.hurtboxes.push_back(makeDefaultHurtbox());
                m.pushboxes.push_back(makeDefaultPushbox());
                m_character.moves[id] = std::move(m);
                rebuildMoveOrder();
                m_selectedMoveId = id;
                m_currentFrame = 0;
                m_selectedBoxIndex = -1;
                syncMoveBuffers();
                m_dirty = true;
            }
        }
        const std::string needle = toLower(m_moveFilter.data());
        ImGui::BeginChild("moves-scroll", ImVec2(-1.f, std::max(100.f, sideH * 0.45f)), true);
        for (const auto& id : m_moveOrder) {
            if (!needle.empty() && toLower(id).find(needle) == std::string::npos) continue;
            const auto& mv = m_character.moves.at(id);
            const std::string label = id + "  (" + std::to_string(mv.startupFrames) + "/" +
                                      std::to_string(mv.activeFrames) + "/" +
                                      std::to_string(mv.recoveryFrames) + ")";
            if (ImGui::Selectable(label.c_str(), m_selectedMoveId == id)) {
                m_selectedMoveId = id;
                m_currentFrame = 0;
                m_selectedBoxIndex = -1;
                syncMoveBuffers();
            }
        }
        ImGui::EndChild();

        if (auto* mv = selectedMove()) {
            if (ImGui::Button("Dupliquer")) {
                std::string copyId = mv->id + "_copy";
                int n = 2;
                while (m_character.moves.count(copyId)) copyId = mv->id + "_copy" + std::to_string(n++);
                auto cloned = *mv;
                cloned.id = copyId;
                m_character.moves[copyId] = std::move(cloned);
                rebuildMoveOrder();
                m_selectedMoveId = copyId;
                syncMoveBuffers();
                m_dirty = true;
            }
            ImGui::SameLine();
            if (ImGui::Button("Supprimer coup")) {
                m_character.moves.erase(m_selectedMoveId);
                rebuildMoveOrder();
                m_selectedMoveId = m_moveOrder.empty() ? "" : m_moveOrder.front();
                m_selectedBoxIndex = -1;
                syncMoveBuffers();
                m_dirty = true;
            }
        }
        ImGui::Checkbox("Grille", &m_showGrid);
        ImGui::SameLine();
        ImGui::Checkbox("Axes", &m_showOrigin);
        ImGui::Checkbox("Silhouette guide (masquable)", &m_showSilhouette);
        drawSnapGridControls(m_snapEnabled, m_gridStep, "fight_snap");
        ImGui::Checkbox("Onion skin", &m_onionSkin);
        ImGui::SliderFloat("Zoom", &m_zoom, 0.5f, 10.f, "%.1fx");
        if (ImGui::Button("Centrer (Home)", ImVec2(-1.f, 0.f))) {
            resetEditorView();
        }
        ImGui::TextDisabled("%s", viewportNavigationHint());
        if (!m_status.empty()) {
            ImGui::Separator();
            ImGui::TextWrapped("%s", m_status.c_str());
        }
    }
    ImGui::End();

    // Bottom: Frame Data Scrubber Timeline
    ImGui::SetNextWindowPos(ImVec2(290.f, ds.y - timelineH), ImGuiCond_Always);
    ImGui::SetNextWindowSize(ImVec2(std::max(100.f, ds.x - 290.f - 390.f), timelineH), ImGuiCond_Always);
    if (ImGui::Begin("##fighter-timeline", nullptr,
                     ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoMove |
                     ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse |
                     ImGuiWindowFlags_NoSavedSettings)) {
        if (auto* move = selectedMove()) {
            const int maxFrame = std::max(1, move->totalFrames);
            if (ImGui::Button(m_playing ? "Pause" : "Lire")) m_playing = !m_playing;
            ImGui::SameLine();
            if (ImGui::Button("-1f")) m_currentFrame = std::max(0, m_currentFrame - 1);
            ImGui::SameLine();
            if (ImGui::Button("+1f")) m_currentFrame = std::min(maxFrame - 1, m_currentFrame + 1);
            ImGui::SameLine();
            ImGui::Text("Frame %d / %d   |   Startup: %d  Active: %d  Recovery: %d",
                        m_currentFrame, maxFrame,
                        move->startupFrames, move->activeFrames, move->recoveryFrames);

            // Color-coded Startup / Active / Recovery bar
            ImDrawList* dl = ImGui::GetWindowDrawList();
            const ImVec2 p0 = ImGui::GetCursorScreenPos();
            const float barW = std::max(100.f, ImGui::GetContentRegionAvail().x);
            const float barH = 28.f;
            dl->AddRectFilled(p0, ImVec2(p0.x + barW, p0.y + barH), IM_COL32(30, 36, 48, 255), 4.f);
            for (int f = 0; f < maxFrame; ++f) {
                const float x0 = p0.x + (barW * f) / maxFrame;
                const float x1 = p0.x + (barW * (f + 1)) / maxFrame;
                ImU32 col = IM_COL32(82, 96, 120, 220); // recovery
                if (f < move->startupFrames) col = IM_COL32(60, 145, 220, 235);
                else if (f < move->startupFrames + move->activeFrames) col = IM_COL32(235, 78, 70, 245);
                dl->AddRectFilled(ImVec2(x0 + 1.f, p0.y + 2.f), ImVec2(x1 - 1.f, p0.y + barH - 2.f), col, 2.f);
                if (f == m_currentFrame) {
                    dl->AddRect(ImVec2(x0, p0.y), ImVec2(x1, p0.y + barH), IM_COL32(255, 235, 90, 255), 2.f, 0, 2.5f);
                }
            }
            ImGui::InvisibleButton("##scrubber", ImVec2(barW, barH));
            if (ImGui::IsItemActive() || ImGui::IsItemClicked()) {
                const float rel = std::clamp((ImGui::GetIO().MousePos.x - p0.x) / barW, 0.f, 0.9999f);
                m_currentFrame = static_cast<int>(rel * maxFrame);
            }
        } else {
            ImGui::TextDisabled("Sélectionnez ou créez un coup.");
        }
    }
    ImGui::End();

    // Right: tabbed inspector
    ImGui::SetNextWindowPos(ImVec2(ds.x - 390.f, barBottom), ImGuiCond_Always);
    ImGui::SetNextWindowSize(ImVec2(390.f, sideH), ImGuiCond_Always);
    if (ImGui::Begin("Inspecteur Combattant", nullptr,
                     ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize |
                     ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings)) {
        if (ImGui::BeginTabBar("##fighter-tabs")) {
            if (auto* move = selectedMove()) {
                if (m_lastMoveSynced != move->id) syncMoveBuffers();
                if (ImGui::BeginTabItem("Frame Data")) {
                    renderFrameDataTab(*move);
                    ImGui::EndTabItem();
                }
                if (ImGui::BeginTabItem("Boxes")) {
                    renderBoxList(*move);
                    ImGui::EndTabItem();
                }
                if (ImGui::BeginTabItem("Audio/VFX")) {
                    renderAudioVfxTab(*move);
                    ImGui::EndTabItem();
                }
            }
            if (ImGui::BeginTabItem("Inputs")) {
                renderMotionsTab();
                ImGui::EndTabItem();
            }
            if (ImGui::BeginTabItem("Stats & IA")) {
                renderStatsAndAiTab();
                ImGui::EndTabItem();
            }
            ImGui::EndTabBar();
        }
    }
    ImGui::End();
}

void FightingCharacterWorkspace::renderFrameDataTab(win::Fighting::MoveData& move) {
    bool changed = false;
    if (ImGui::InputText("Nom coup", m_moveNameBuf.data(), m_moveNameBuf.size())) {
        move.name = m_moveNameBuf.data();
        changed = true;
    }
    if (ImGui::InputText("Animation (.anim.json)", m_moveAnimBuf.data(), m_moveAnimBuf.size())) {
        move.animationId = m_moveAnimBuf.data();
        changed = true;
    }
    if (ImGui::Button("Lier .anim.json...") && m_filePicker) {
        std::string err;
        if (auto p = m_filePicker(false, "animation", m_path.parent_path(), &err)) {
            move.animationId = p->u8string();
            copyBuf(m_moveAnimBuf, move.animationId);
            loadPreviewClipIfNeeded(move.animationId);
            changed = true;
        }
    }
    ImGui::Separator();
    bool timingChanged = false;
    timingChanged |= ImGui::DragInt("Startup (f)", &move.startupFrames, 1.f, 0, 120);
    timingChanged |= ImGui::DragInt("Active (f)", &move.activeFrames, 1.f, 0, 120);
    timingChanged |= ImGui::DragInt("Recovery (f)", &move.recoveryFrames, 1.f, 0, 120);
    if (timingChanged) {
        move.totalFrames = std::max(1, move.startupFrames + move.activeFrames + move.recoveryFrames);
        changed = true;
    }
    changed |= ImGui::DragInt("Total frames", &move.totalFrames, 1.f, 1, 300);

    ImGui::Separator();
    changed |= ImGui::DragInt("Dégâts", &move.damage, 1.f, 0, 1000);
    changed |= ImGui::DragInt("Guard damage", &move.guardDamage, 1.f, 0, 200);
    changed |= ImGui::DragInt("Chip damage", &move.chipDamage, 1.f, 0, 200);
    changed |= ImGui::DragInt("Hitstun (f)", &move.stun, 1.f, 0, 120);
    changed |= ImGui::DragInt("Blockstun (f)", &move.blockStun, 1.f, 0, 120);
    changed |= ImGui::DragInt("Meter gain", &move.meterGain, 1.f, 0, 300);
    changed |= ImGui::DragInt("Meter cost", &move.meterCost, 1.f, 0, 300);
    changed |= ImGui::DragFloat("Élan (moveSpeed)", &move.moveSpeed, 0.1f, -20.f, 20.f);

    int prio = static_cast<int>(move.priority);
    if (ImGui::Combo("Priorité", &prio, kPriorityNames, 6)) {
        move.priority = static_cast<win::Fighting::MovePriority>(prio);
        changed = true;
    }

    ImGui::Separator();
    ImGui::TextUnformatted("Cancels & Chaînages");
    changed |= ImGui::Checkbox("Can cancel", &move.canCancel);
    if (move.canCancel && ImGui::InputText("Cancel ->", m_moveCancelBuf.data(), m_moveCancelBuf.size())) {
        move.cancelMoveId = m_moveCancelBuf.data();
        changed = true;
    }
    changed |= ImGui::Checkbox("Can super cancel", &move.canSuperCancel);
    if (move.canSuperCancel && ImGui::InputText("Super ->", m_moveSuperCancelBuf.data(), m_moveSuperCancelBuf.size())) {
        move.superCancelMoveId = m_moveSuperCancelBuf.data();
        changed = true;
    }
    if (ImGui::InputText("Next move", m_moveNextBuf.data(), m_moveNextBuf.size())) {
        move.nextMoveId = m_moveNextBuf.data();
        changed = true;
    }

    ImGui::Separator();
    if (ImGui::CollapsingHeader("Propriétés (flags)")) {
        int mask = static_cast<int>(move.properties);
        for (const auto& prop : kMoveProperties) {
            bool set = (mask & static_cast<int>(prop.flag)) != 0;
            if (ImGui::Checkbox(prop.label, &set)) {
                if (set) mask |= static_cast<int>(prop.flag);
                else mask &= ~static_cast<int>(prop.flag);
                move.properties = static_cast<win::Fighting::MoveProperty>(mask);
                changed = true;
            }
        }
    }
    if (changed) m_dirty = true;
}

void FightingCharacterWorkspace::renderBoxList(win::Fighting::MoveData& move) {
    const auto audioIds = m_audio ? m_audio->getIds() : std::vector<std::string>{};
    const auto vfxIds = m_particles ? m_particles->getEmitterIds() : std::vector<std::string>{};

    int listIdx = static_cast<int>(m_selectedBoxList);
    if (ImGui::Combo("Type de liste", &listIdx, kBoxListNames, 3)) {
        m_selectedBoxList = static_cast<BoxListKind>(listIdx);
        m_selectedBoxIndex = -1;
        if (m_selectedBoxList == BoxListKind::Hurtbox) m_newBoxTypeIdx = static_cast<int>(win::Fighting::HitboxType::Hurtbox);
        else if (m_selectedBoxList == BoxListKind::Pushbox) m_newBoxTypeIdx = static_cast<int>(win::Fighting::HitboxType::Pushbox);
        else m_newBoxTypeIdx = static_cast<int>(win::Fighting::HitboxType::Hitbox);
    }
    auto* vec = activeBoxVector(move);
    if (!vec) return;

    ImGui::SetNextItemWidth(130.f);
    ImGui::Combo("##newboxtype", &m_newBoxTypeIdx, kHitboxTypeNames, kHitboxTypeCount);
    ImGui::SameLine();
    if (ImGui::Button("+ Ajouter Box")) {
        pushHistory("Ajout box");
        win::Fighting::FighterCollider b;
        const auto newType = static_cast<win::Fighting::HitboxType>(
            std::clamp(m_newBoxTypeIdx, 0, kHitboxTypeCount - 1));
        b.id = std::string(hitboxTypeName(newType)) + "_" + std::to_string(vec->size() + 1);
        b.type = newType;
        b.active = true;
        b.offset = isOffensiveOrSpecialBox(newType)
            ? sf::Vector2f{16.f, -64.f} : sf::Vector2f{-20.f, -80.f};
        b.bounds = sf::FloatRect({0.f, 0.f}, {42.f, 36.f});
        b.startFrame = isOffensiveOrSpecialBox(newType) ? move.startupFrames : 0;
        b.endFrame = isOffensiveOrSpecialBox(newType)
            ? (move.startupFrames + std::max(0, move.activeFrames - 1)) : 999;
        b.damage = isOffensiveOrSpecialBox(newType) ? move.damage : 0;
        b.guardDamage = isOffensiveOrSpecialBox(newType) ? move.guardDamage : 0;
        b.stun = move.stun;
        b.blockStun = move.blockStun;
        vec->push_back(std::move(b));
        m_selectedBoxIndex = static_cast<int>(vec->size()) - 1;
        m_dirty = true;
    }
    ImGui::Separator();

    for (std::size_t i = 0; i < vec->size(); ++i) {
        const auto& b = (*vec)[i];
        const sf::Color c = boxColor(b.type);
        ImGui::PushID(static_cast<int>(i));
        ImGui::ColorButton("##sw", ImVec4(c.r / 255.f, c.g / 255.f, c.b / 255.f, b.active ? 1.f : 0.35f),
                           ImGuiColorEditFlags_NoTooltip | ImGuiColorEditFlags_NoPicker, ImVec2(10.f, 10.f));
        ImGui::SameLine();
        const std::string label = b.id + "  [" + hitboxTypeName(b.type) + "]  [" +
                                  std::to_string(b.startFrame) + "-" +
                                  std::to_string(b.endFrame) + "]" +
                                  (b.active ? "" : " [OFF]");
        if (ImGui::Selectable(label.c_str(), m_selectedBoxIndex == static_cast<int>(i))) {
            m_selectedBoxIndex = static_cast<int>(i);
        }
        ImGui::PopID();
    }

    if (auto* b = selectedBox()) {
        ImGui::Separator();
        bool ch = false;
        std::array<char, 64> idBuf{};
        copyBuf(idBuf, b->id);
        if (ImGui::InputText("ID Box", idBuf.data(), idBuf.size())) {
            b->id = idBuf.data();
            ch = true;
        }
        int typeIdx = static_cast<int>(b->type);
        if (ImGui::Combo("Type (HitboxType)", &typeIdx, kHitboxTypeNames, kHitboxTypeCount)) {
            b->type = static_cast<win::Fighting::HitboxType>(typeIdx);
            ch = true;
        }
        ch |= ImGui::Checkbox("Active", &b->active);
        ImGui::SameLine();
        ImGui::SetNextItemWidth(100.f);
        ch |= ImGui::DragInt("Priorité box", &b->priority, 1.f, -20, 100);

        const float dragSpeed = m_snapEnabled ? m_gridStep : 0.5f;
        ch |= ImGui::DragFloat2("Offset (X,Y)", &b->offset.x, dragSpeed);
        ch |= ImGui::DragFloat2("Taille (W,H)", &b->bounds.size.x, dragSpeed, 2.f, 500.f);
        ch |= ImGui::DragInt("Frame début", &b->startFrame, 1.f, 0, 300);
        ch |= ImGui::DragInt("Frame fin", &b->endFrame, 1.f, 0, 999);

        if (isOffensiveOrSpecialBox(b->type)) {
            ImGui::Separator();
            ImGui::TextUnformatted("Impact (IKEMEN / Fighter Factory)");
            ch |= ImGui::DragInt("Dégâts box", &b->damage, 1.f, 0, 1000);
            ch |= ImGui::DragInt("Guard damage box", &b->guardDamage, 1.f, 0, 500);
            ch |= ImGui::DragInt("Hitstun box", &b->stun, 1.f, 0, 120);
            ch |= ImGui::DragInt("Blockstun box", &b->blockStun, 1.f, 0, 120);
            ch |= ImGui::DragFloat("Pushback", &b->pushback, 1.f, 0.f, 200.f);
            ch |= ImGui::DragFloat2("Hit velocity", &b->hitVelocity.x, 0.25f);

            ImGui::Separator();
            ch |= comboOrTextField("hitSpark", b->hitSpark, vfxIds, "ex: spark_heavy");
            ch |= comboOrTextField("hitSound", b->hitSound, audioIds, "ex: sfx_hit_hard");
            ch |= comboOrTextField("hitEffect", b->hitEffect, vfxIds, "ex: fx_slash");
            if (ImGui::SmallButton("Test son")) triggerTestSound(b->hitSound);
            ImGui::SameLine();
            if (ImGui::SmallButton("Test spark")) triggerTestEffect(b->hitSpark);
            ImGui::SameLine();
            if (ImGui::SmallButton("Test effect")) triggerTestEffect(b->hitEffect);
        }

        if (ImGui::CollapsingHeader("Propriétés box (flags)")) {
            int mask = static_cast<int>(b->properties);
            for (const auto& prop : kMoveProperties) {
                bool set = (mask & static_cast<int>(prop.flag)) != 0;
                if (ImGui::Checkbox((std::string(prop.label) + "##bprop").c_str(), &set)) {
                    if (set) mask |= static_cast<int>(prop.flag);
                    else mask &= ~static_cast<int>(prop.flag);
                    b->properties = static_cast<win::Fighting::MoveProperty>(mask);
                    ch = true;
                }
            }
        }

        if (ImGui::CollapsingHeader("Custom Data box (clé / valeur)")) {
            ImGui::SetNextItemWidth(110.f);
            ImGui::InputTextWithHint("##bck", "clé", m_boxCustomKey.data(), m_boxCustomKey.size());
            ImGui::SameLine();
            ImGui::SetNextItemWidth(130.f);
            ImGui::InputTextWithHint("##bcv", "valeur", m_boxCustomVal.data(), m_boxCustomVal.size());
            ImGui::SameLine();
            if (ImGui::Button("+##bcustom") && m_boxCustomKey[0] != '\0') {
                b->customData[m_boxCustomKey.data()] = m_boxCustomVal.data();
                ch = true;
            }
            std::vector<std::string> keys;
            keys.reserve(b->customData.size());
            for (const auto& [k, _] : b->customData) keys.push_back(k);
            std::sort(keys.begin(), keys.end());
            std::string eraseKey;
            for (const auto& k : keys) {
                ImGui::PushID(("bcd_" + k).c_str());
                ImGui::Text("%s", k.c_str());
                ImGui::SameLine(110.f);
                std::array<char, 128> vbuf{};
                copyBuf(vbuf, b->customData[k]);
                ImGui::SetNextItemWidth(170.f);
                if (ImGui::InputText("##val", vbuf.data(), vbuf.size())) {
                    b->customData[k] = vbuf.data();
                    ch = true;
                }
                ImGui::SameLine();
                if (ImGui::SmallButton("X")) eraseKey = k;
                ImGui::PopID();
            }
            if (!eraseKey.empty()) {
                b->customData.erase(eraseKey);
                ch = true;
            }
        }

        ImGui::Spacing();
        if (ImGui::Button("Supprimer cette box (Suppr)")) {
            pushHistory("Suppression box");
            vec->erase(vec->begin() + m_selectedBoxIndex);
            m_selectedBoxIndex = -1;
            ch = true;
        }
        if (ch) m_dirty = true;
    }
    ImGui::Spacing();
    ImGui::TextDisabled("Astuce : glissez une box pour la déplacer, tirez ses 4 coins\nfins pour la redimensionner (snap grille actif si coché).");
}

void FightingCharacterWorkspace::renderAudioVfxTab(win::Fighting::MoveData& move) {
    const auto audioIds = m_audio ? m_audio->getIds() : std::vector<std::string>{};
    const auto vfxIds = m_particles ? m_particles->getEmitterIds() : std::vector<std::string>{};

    bool ch = false;
    ImGui::TextUnformatted("Sons du coup (AudioManager)");
    auto soundRow = [&](const char* label, std::string& field) {
        ImGui::PushID(label);
        ImGui::SetNextItemWidth(200.f);
        ch |= comboFromIds(label, field, audioIds);
        ImGui::SameLine();
        if (ImGui::SmallButton("Test")) triggerTestSound(field);
        ImGui::PopID();
    };
    soundRow("startSound", move.startSound);
    soundRow("hitSound", move.hitSound);
    soundRow("blockSound", move.blockSound);
    soundRow("whiffSound", move.whiffSound);
    soundRow("endSound", move.endSound);

    ImGui::Separator();
    ImGui::TextUnformatted("Particules / VFX du coup (ParticleSystem)");
    auto vfxRow = [&](const char* label, std::string& field) {
        ImGui::PushID(label);
        ImGui::SetNextItemWidth(200.f);
        ch |= comboFromIds(label, field, vfxIds);
        ImGui::SameLine();
        if (ImGui::SmallButton("Test")) triggerTestEffect(field);
        ImGui::PopID();
    };
    vfxRow("startEffect", move.startEffect);
    vfxRow("hitEffect", move.hitEffect);
    vfxRow("blockEffect", move.blockEffect);
    vfxRow("endEffect", move.endEffect);
    ImGui::TextDisabled("Le hitSpark par impact se configure par box dans l'onglet Boxes.");

    ImGui::Separator();
    if (ImGui::CollapsingHeader("Données custom du coup (IKEMEN / FF)")) {
        ImGui::TextUnformatted("Strings (customData)");
        ImGui::SetNextItemWidth(110.f);
        ImGui::InputTextWithHint("##mck", "clé", m_moveCustomKey.data(), m_moveCustomKey.size());
        ImGui::SameLine();
        ImGui::SetNextItemWidth(130.f);
        ImGui::InputTextWithHint("##mcv", "valeur", m_moveCustomVal.data(), m_moveCustomVal.size());
        ImGui::SameLine();
        if (ImGui::Button("+##mcustom") && m_moveCustomKey[0] != '\0') {
            move.customData[m_moveCustomKey.data()] = m_moveCustomVal.data();
            ch = true;
        }
        {
            std::vector<std::string> keys;
            keys.reserve(move.customData.size());
            for (const auto& [k, _] : move.customData) keys.push_back(k);
            std::sort(keys.begin(), keys.end());
            std::string eraseKey;
            for (const auto& k : keys) {
                ImGui::PushID(("mcd_" + k).c_str());
                ImGui::Text("%s", k.c_str());
                ImGui::SameLine(110.f);
                std::array<char, 128> vbuf{};
                copyBuf(vbuf, move.customData[k]);
                ImGui::SetNextItemWidth(170.f);
                if (ImGui::InputText("##val", vbuf.data(), vbuf.size())) {
                    move.customData[k] = vbuf.data();
                    ch = true;
                }
                ImGui::SameLine();
                if (ImGui::SmallButton("X")) eraseKey = k;
                ImGui::PopID();
            }
            if (!eraseKey.empty()) {
                move.customData.erase(eraseKey);
                ch = true;
            }
        }

        ImGui::Separator();
        ImGui::TextUnformatted("Floats (customFloats)");
        ImGui::SetNextItemWidth(110.f);
        ImGui::InputTextWithHint("##mfk", "clé", m_moveFloatKey.data(), m_moveFloatKey.size());
        ImGui::SameLine();
        ImGui::SetNextItemWidth(130.f);
        ImGui::DragFloat("##mfv", &m_moveFloatVal, 0.1f);
        ImGui::SameLine();
        if (ImGui::Button("+##mfloat") && m_moveFloatKey[0] != '\0') {
            move.customFloats[m_moveFloatKey.data()] = m_moveFloatVal;
            ch = true;
        }
        {
            std::vector<std::string> keys;
            keys.reserve(move.customFloats.size());
            for (const auto& [k, _] : move.customFloats) keys.push_back(k);
            std::sort(keys.begin(), keys.end());
            std::string eraseKey;
            for (const auto& k : keys) {
                ImGui::PushID(("mcf_" + k).c_str());
                ImGui::Text("%s", k.c_str());
                ImGui::SameLine(110.f);
                ImGui::SetNextItemWidth(170.f);
                ch |= ImGui::DragFloat("##val", &move.customFloats[k], 0.1f);
                ImGui::SameLine();
                if (ImGui::SmallButton("X")) eraseKey = k;
                ImGui::PopID();
            }
            if (!eraseKey.empty()) {
                move.customFloats.erase(eraseKey);
                ch = true;
            }
        }

        ImGui::Separator();
        ImGui::TextUnformatted("Ints (customInts)");
        ImGui::SetNextItemWidth(110.f);
        ImGui::InputTextWithHint("##mik", "clé", m_moveIntKey.data(), m_moveIntKey.size());
        ImGui::SameLine();
        ImGui::SetNextItemWidth(130.f);
        ImGui::DragInt("##miv", &m_moveIntVal, 1.f);
        ImGui::SameLine();
        if (ImGui::Button("+##mint") && m_moveIntKey[0] != '\0') {
            move.customInts[m_moveIntKey.data()] = m_moveIntVal;
            ch = true;
        }
        {
            std::vector<std::string> keys;
            keys.reserve(move.customInts.size());
            for (const auto& [k, _] : move.customInts) keys.push_back(k);
            std::sort(keys.begin(), keys.end());
            std::string eraseKey;
            for (const auto& k : keys) {
                ImGui::PushID(("mci_" + k).c_str());
                ImGui::Text("%s", k.c_str());
                ImGui::SameLine(110.f);
                ImGui::SetNextItemWidth(170.f);
                ch |= ImGui::DragInt("##val", &move.customInts[k], 1.f);
                ImGui::SameLine();
                if (ImGui::SmallButton("X")) eraseKey = k;
                ImGui::PopID();
            }
            if (!eraseKey.empty()) {
                move.customInts.erase(eraseKey);
                ch = true;
            }
        }
    }

    ImGui::Separator();
    if (ImGui::CollapsingHeader("Table globale sons du personnage")) {
        ImGui::SetNextItemWidth(130.f);
        ImGui::InputText("Clé##csnd", m_charSoundKey.data(), m_charSoundKey.size());
        ImGui::SameLine();
        if (ImGui::Button("+##csnd") && m_charSoundKey[0] != '\0') {
            m_character.sounds.emplace(m_charSoundKey.data(), audioIds.empty() ? "" : audioIds.front());
            ch = true;
        }
        for (auto& [k, v] : m_character.sounds) {
            ImGui::PushID(("g_s_" + k).c_str());
            ImGui::Text("%s", k.c_str());
            ImGui::SameLine(100.f);
            ImGui::SetNextItemWidth(180.f);
            ch |= comboFromIds("##val", v, audioIds);
            ImGui::PopID();
        }
    }
    if (ch) m_dirty = true;
}

void FightingCharacterWorkspace::renderMotionsTab() {
    if (ImGui::Button("+ Ajouter Input Motion")) {
        win::Fighting::MotionInput mi;
        mi.type = win::Fighting::InputMotionType::DirectionSequence;
        mi.directions = {2, 3, 6};
        mi.buttons = {1};
        mi.resultMoveId = m_selectedMoveId;
        m_character.motions.push_back(std::move(mi));
        m_selectedMotion = static_cast<int>(m_character.motions.size()) - 1;
        syncMotionBuffers();
        m_dirty = true;
    }
    ImGui::Separator();
    for (std::size_t i = 0; i < m_character.motions.size(); ++i) {
        const auto& m = m_character.motions[i];
        const std::string label = intsToString(m.directions, false) + " + " +
                                  intsToString(m.buttons, false) + " -> " + m.resultMoveId;
        if (ImGui::Selectable(label.c_str(), m_selectedMotion == static_cast<int>(i))) {
            m_selectedMotion = static_cast<int>(i);
            syncMotionBuffers();
        }
    }
    if (m_selectedMotion >= 0 &&
        m_selectedMotion < static_cast<int>(m_character.motions.size())) {
        auto& mo = m_character.motions[static_cast<std::size_t>(m_selectedMotion)];
        ImGui::Separator();
        int t = static_cast<int>(mo.type);
        if (ImGui::Combo("Type", &t, kMotionTypeNames, 8)) {
            mo.type = static_cast<win::Fighting::InputMotionType>(t);
            m_dirty = true;
        }
        if (ImGui::InputText("Directions (numpad)", m_motionDirsBuf.data(), m_motionDirsBuf.size())) {
            mo.directions = parseDigits(m_motionDirsBuf.data());
            m_dirty = true;
        }
        if (ImGui::InputText("Boutons (1,2,3...)", m_motionBtnsBuf.data(), m_motionBtnsBuf.size())) {
            mo.buttons = parseDigits(m_motionBtnsBuf.data());
            m_dirty = true;
        }
        if (comboFromIds("Coup cible", mo.resultMoveId, m_moveOrder)) {
            m_dirty = true;
        }
        if (ImGui::DragFloat("Fenêtre (s)", &mo.maxTime, 0.01f, 0.05f, 2.f)) m_dirty = true;
        if (ImGui::DragInt("Priorité", &mo.priority, 1.f, -10, 100)) m_dirty = true;
        if (ImGui::Button("Supprimer motion")) {
            m_character.motions.erase(m_character.motions.begin() + m_selectedMotion);
            m_selectedMotion = m_character.motions.empty() ? -1 : 0;
            syncMotionBuffers();
            m_dirty = true;
        }
    }
}

void FightingCharacterWorkspace::renderStatsAndAiTab() {
    auto& s = m_character.stats;
    bool ch = false;
    if (ImGui::DragInt("Max HP", &s.maxHealth, 10.f, 100, 10000)) {
        s.health = s.maxHealth;
        ch = true;
    }
    ch |= ImGui::DragInt("Max Meter", &s.maxMeter, 10.f, 50, 1000);
    ch |= ImGui::DragFloat("Walk speed", &s.walkSpeed, 0.1f, 0.5f, 20.f);
    ch |= ImGui::DragFloat("Back walk speed", &s.backWalkSpeed, 0.1f, 0.5f, 20.f);
    ch |= ImGui::DragFloat("Dash speed", &s.dashSpeed, 0.1f, 1.f, 30.f);
    ch |= ImGui::DragFloat("Jump speed", &s.jumpSpeed, 0.1f, 1.f, 30.f);
    ch |= ImGui::DragFloat("Gravity", &s.gravity, 0.02f, 0.1f, 3.f);
    ch |= ImGui::DragInt("Air jumps", &s.maxAirJumps, 1.f, 0, 5);
    ch |= ImGui::DragInt("Air dashes", &s.maxAirDashes, 1.f, 0, 5);
    ch |= ImGui::Checkbox("Air block", &s.canAirBlock);
    ch |= ImGui::Checkbox("Tech roll", &s.canTechRoll);

    ImGui::Separator();
    if (ImGui::CollapsingHeader("IA (AIConfig)", ImGuiTreeNodeFlags_DefaultOpen)) {
        ch |= ImGui::Checkbox("IA activée", &m_character.ai.enabled);
        ch |= ImGui::SliderInt("Difficulté", &m_character.ai.difficulty, 1, 10);
        ch |= ImGui::DragFloat("Temps de réaction (s)", &m_character.ai.reactionTime, 0.01f, 0.01f, 1.f);
    }
    if (ch) m_dirty = true;
}

void FightingCharacterWorkspace::renderLivePanels() {
    const float topInset = m_topInset >= 0.f ? m_topInset : ImGui::GetFrameHeight();
    const float barBottom = topInset + 36.f;
    const ImVec2 ds = ImGui::GetIO().DisplaySize;
    const float sideH = std::max(160.f, ds.y - barBottom);

    // Left: controls & quick move trigger buttons
    ImGui::SetNextWindowPos(ImVec2(0.f, barBottom), ImGuiCond_Always);
    ImGui::SetNextWindowSize(ImVec2(290.f, sideH), ImGuiCond_Always);
    if (ImGui::Begin("Contrôles Test Live", nullptr,
                     ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize |
                     ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings)) {
        if (ImGui::Button(m_livePaused ? "Reprendre" : "Pause", ImVec2(120.f, 0.f))) {
            m_livePaused = !m_livePaused;
        }
        ImGui::SameLine();
        if (ImGui::Button("+1 Frame", ImVec2(120.f, 0.f))) {
            m_livePaused = true;
            stepLiveSimulation(kFixedDt);
        }
        if (ImGui::Button("Actualiser modifs (Sync)", ImVec2(-1.f, 0.f))) {
            syncLiveCharacter(false);
        }
        if (ImGui::Button("Reset Round", ImVec2(-1.f, 0.f))) {
            syncLiveCharacter(true);
            m_liveManager.resetRound();
            m_liveLastEvent = "Round réinitialisé avec vos dernières modifications.";
        }
        ImGui::Checkbox("Afficher Hit/Hurt/Pushbox", &m_liveShowBoxes);
        ImGui::Checkbox("Afficher silhouette guide", &m_showSilhouette);
        ImGui::SliderFloat("Décalage sol (px)", &m_liveGroundOffset, -20.f, 40.f, "%.0f px");
        ImGui::Combo("Mannequin P2", &m_dummyMode, kDummyModeNames, 5);
        ImGui::Separator();
        ImGui::TextDisabled("Clavier P1 :");
        ImGui::TextWrapped("Q/A/D ou Flèches : bouger\nZ/W/Haut : sauter\nS/Bas : s'accroupir\nJ / K / L : coups\nEspace : coup sélectionné");
        ImGui::Separator();
        ImGui::TextUnformatted("Déclencher un coup (P1)");
        for (const auto& id : m_moveOrder) {
            if (ImGui::Button(id.c_str(), ImVec2(-1.f, 0.f)) && m_liveP1) {
                m_liveP1->executeMove(id);
            }
        }
    }
    ImGui::End();

    // Right: real-time WinEngine combat telemetry
    ImGui::SetNextWindowPos(ImVec2(ds.x - 390.f, barBottom), ImGuiCond_Always);
    ImGui::SetNextWindowSize(ImVec2(390.f, sideH), ImGuiCond_Always);
    if (ImGui::Begin("État Combat (Live)", nullptr,
                     ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize |
                     ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings)) {
        if (m_liveP1 && m_liveP2) {
            ImGui::TextUnformatted("P1 (Votre Combattant)");
            ImGui::ProgressBar(m_liveP1->getHealthPercent(), ImVec2(-1.f, 20.f),
                               (std::to_string(m_liveP1->getHealth()) + " / " +
                                std::to_string(m_liveP1->getMaxHealth())).c_str());
            ImGui::Text("État : %s  |  Meter : %d  |  Combo : %d",
                        fighterStateName(m_liveP1->getState()),
                        m_liveP1->getMeter(), m_liveP1->getComboCount());

            ImGui::Separator();
            ImGui::TextUnformatted("P2 (Mannequin)");
            ImGui::ProgressBar(m_liveP2->getHealthPercent(), ImVec2(-1.f, 20.f),
                               (std::to_string(m_liveP2->getHealth()) + " / " +
                                std::to_string(m_liveP2->getMaxHealth())).c_str());
            ImGui::Text("État : %s  |  Hitstun : %s  |  Blockstun : %s",
                        fighterStateName(m_liveP2->getState()),
                        m_liveP2->isInHitstun() ? "OUI" : "non",
                        m_liveP2->isInBlockstun() ? "OUI" : "non");

            ImGui::Separator();
            ImGui::TextUnformatted("Dernier impact");
            ImGui::TextWrapped("%s", m_liveLastEvent.c_str());
            ImGui::Text("Dégâts : %d  |  Hitstun : %df  |  Blockstun : %df",
                        m_liveLastDamage, m_liveLastHitstun, m_liveLastBlockstun);
        }
    }
    ImGui::End();
}

} // namespace win::tools
