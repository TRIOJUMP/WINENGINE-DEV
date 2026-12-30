#include "EntityWorkspace.hpp"
#include "WinToolsViewportGrid.hpp"

#include <imgui.h>
#include <nlohmann/json.hpp>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>

namespace win::tools {
namespace {

template <std::size_t N>
void copyBuf(std::array<char, N>& buf, const std::string& val) {
    std::snprintf(buf.data(), buf.size(), "%s", val.c_str());
}

bool setErr(std::string* error, const std::string& msg) {
    if (error) *error = msg;
    return false;
}

std::string makeRelativeIfPossible(const std::filesystem::path& target,
                                   const std::filesystem::path& docPath) {
    if (docPath.empty() || target.empty()) {
        return target.u8string();
    }
    std::error_code ec;
    const auto rel = std::filesystem::relative(target, docPath.parent_path(), ec);
    return (!ec && !rel.empty()) ? rel.u8string() : target.u8string();
}

std::filesystem::path resolveRelative(const std::string& ref,
                                      const std::filesystem::path& docPath) {
    std::filesystem::path p = std::filesystem::u8path(ref);
    if (p.is_relative() && !docPath.empty()) {
        return docPath.parent_path() / p;
    }
    return p;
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
            if (selected) {
                ImGui::SetItemDefaultFocus();
            }
        }
        ImGui::EndCombo();
    }
    return changed;
}

} // namespace

const char* EntityCollider::shapeName(EntityColliderShape shape) {
    switch (shape) {
        case EntityColliderShape::Box: return "box";
        case EntityColliderShape::Circle: return "circle";
        case EntityColliderShape::Capsule: return "capsule";
        case EntityColliderShape::Polygon: return "polygon";
        case EntityColliderShape::Line: return "line";
        case EntityColliderShape::Point: return "point";
    }
    return "box";
}

bool EntityCollider::shapeFromName(const std::string& name, EntityColliderShape& out) {
    static const EntityColliderShape all[] = {
        EntityColliderShape::Box, EntityColliderShape::Circle, EntityColliderShape::Capsule,
        EntityColliderShape::Polygon, EntityColliderShape::Line, EntityColliderShape::Point};
    for (auto shape : all) {
        if (name == shapeName(shape)) { out = shape; return true; }
    }
    return false;
}

bool EntityCollider::validate(std::string* error) const {
    const float values[] = {offsetX, offsetY, rotation, width, height, radius};
    for (float v : values) {
        if (!std::isfinite(v)) return setErr(error, "Collider '" + name + "': non-finite value");
    }
    for (const auto& p : points) {
        if (!std::isfinite(p[0]) || !std::isfinite(p[1])) {
            return setErr(error, "Collider '" + name + "': non-finite vertex");
        }
    }
    switch (shape) {
        case EntityColliderShape::Box:
            if (width <= 0.f || height <= 0.f) return setErr(error, "Collider '" + name + "': box size must be > 0");
            break;
        case EntityColliderShape::Circle:
            if (radius <= 0.f) return setErr(error, "Collider '" + name + "': radius must be > 0");
            break;
        case EntityColliderShape::Capsule:
            if (radius <= 0.f || height < radius * 2.f) {
                return setErr(error, "Collider '" + name + "': capsule needs radius > 0 and height >= 2*radius");
            }
            break;
        case EntityColliderShape::Polygon:
            if (points.size() < 3) return setErr(error, "Collider '" + name + "': polygon needs at least 3 vertices");
            break;
        case EntityColliderShape::Line:
            if (points.size() != 2) return setErr(error, "Collider '" + name + "': line needs exactly 2 points");
            break;
        case EntityColliderShape::Point:
            break;
    }
    return true;
}

std::vector<std::array<float, 2>> EntityCollider::outline() const {
    std::vector<std::array<float, 2>> local;
    constexpr float kPi = 3.14159265358979f;
    switch (shape) {
        case EntityColliderShape::Box: {
            const float hw = width * 0.5f, hh = height * 0.5f;
            local = {{-hw, -hh}, {hw, -hh}, {hw, hh}, {-hw, hh}};
            break;
        }
        case EntityColliderShape::Circle:
        case EntityColliderShape::Point: {
            const float r = shape == EntityColliderShape::Point ? 2.f : radius;
            for (int i = 0; i < 32; ++i) {
                const float a = 2.f * kPi * static_cast<float>(i) / 32.f;
                local.push_back({std::cos(a) * r, std::sin(a) * r});
            }
            break;
        }
        case EntityColliderShape::Capsule: {
            const float half = std::max(0.f, height * 0.5f - radius);
            for (int i = 0; i <= 16; ++i) {   // demi-cercle haut
                const float a = kPi + kPi * static_cast<float>(i) / 16.f;
                local.push_back({std::cos(a) * radius, -half + std::sin(a) * radius});
            }
            for (int i = 0; i <= 16; ++i) {   // demi-cercle bas
                const float a = kPi * static_cast<float>(i) / 16.f;
                local.push_back({std::cos(a) * radius, half + std::sin(a) * radius});
            }
            break;
        }
        case EntityColliderShape::Polygon:
        case EntityColliderShape::Line:
            local = points;
            break;
    }
    const float rad = rotation * kPi / 180.f;
    const float c = std::cos(rad), sn = std::sin(rad);
    for (auto& p : local) {
        const float x = p[0] * c - p[1] * sn;
        const float y = p[0] * sn + p[1] * c;
        p = {x + offsetX, y + offsetY};
    }
    return local;
}

bool EntityProfile::validate(std::string* error) const {
    for (const auto& collider : colliders) {
        if (!collider.validate(error)) return false;
    }
    if (name.empty()) {
        return setErr(error, "Entity name cannot be empty");
    }
    return true;
}

void EntityProfile::applyArchetype(int archetypeIdx) {
    static constexpr const char* kKeys[] = {
        "prop", "npc", "enemy_platformer", "pickup_chest", "platform", "trigger_zone"
    };
    const int idx = std::clamp(archetypeIdx, 0, 5);
    properties["archetype"] = kKeys[idx];
    if (idx == 0) {
        properties["destructible"] = "false";
        if (colliders.empty()) {
            EntityCollider collider;
            collider.name = "solid_body";
            collider.shape = EntityColliderShape::Box;
            collider.semantic = "platform_collision";
            collider.width = 32.f;
            collider.height = 32.f;
            collider.offsetY = -16.f;
            colliders.push_back(collider);
        }
    } else if (idx == 1) {
        properties["dialogue_id"] = "intro_01";
        properties["interactable"] = "true";
        sounds.try_emplace("interact", "");
        EntityCollider zone;
        zone.name = "talk_zone";
        zone.shape = EntityColliderShape::Circle;
        zone.semantic = "interactive_zone";
        zone.isTrigger = true;
        zone.radius = 40.f;
        zone.offsetY = -20.f;
        colliders.push_back(zone);
    } else if (idx == 2) {
        properties["hp"] = "50";
        properties["speed"] = "80";
        properties["ai"] = "patrol";
        sounds.try_emplace("hurt", "");
        sounds.try_emplace("death", "");
        effects.try_emplace("death_vfx", "");
        EntityCollider body;
        body.name = "body_capsule";
        body.shape = EntityColliderShape::Capsule;
        body.semantic = "hurtbox";
        body.radius = 12.f;
        body.height = 44.f;
        body.offsetY = -22.f;
        colliders.push_back(body);
    } else if (idx == 3) {
        properties["loot_table"] = "common";
        properties["opened"] = "false";
        sounds.try_emplace("open", "");
        effects.try_emplace("sparkle", "");
        EntityCollider trigger;
        trigger.name = "pickup_zone";
        trigger.shape = EntityColliderShape::Circle;
        trigger.semantic = "interactive_zone";
        trigger.isTrigger = true;
        trigger.radius = 24.f;
        trigger.offsetY = -12.f;
        colliders.push_back(trigger);
    } else if (idx == 4) {
        properties["one_way"] = "true";
        properties["move_speed"] = "0";
        EntityCollider platform;
        platform.name = "surface";
        platform.shape = EntityColliderShape::Box;
        platform.semantic = "platform_collision";
        platform.width = 96.f;
        platform.height = 16.f;
        platform.offsetY = -8.f;
        colliders.push_back(platform);
    } else {
        properties["event"] = "on_enter";
        properties["once"] = "true";
        EntityCollider trigger;
        trigger.name = "trigger_area";
        trigger.shape = EntityColliderShape::Box;
        trigger.semantic = "interactive_zone";
        trigger.isTrigger = true;
        trigger.width = 64.f;
        trigger.height = 64.f;
        trigger.offsetY = -32.f;
        colliders.push_back(trigger);
    }
}

nlohmann::json EntityProfile::toJson() const {
    // Keeps format/version/keys compatible with win::tools::EntityDocument
    nlohmann::json j = {
        {"format", "wintools.entity"},
        {"version", CurrentVersion},
        {"name", name},
        {"animation_project", animationProject},
        {"default_clip", defaultClip}
    };
    if (!fightingCharacter.empty()) j["fighting_character"] = fightingCharacter;
    if (!sounds.empty()) j["sounds"] = sounds;
    if (!effects.empty()) j["effects"] = effects;
    if (!properties.empty()) j["properties"] = properties;
    if (!colliders.empty()) {
        nlohmann::json list = nlohmann::json::array();
        for (const auto& c : colliders) {
            nlohmann::json cj = {
                {"name", c.name}, {"shape", EntityCollider::shapeName(c.shape)},
                {"semantic", c.semantic}, {"is_trigger", c.isTrigger},
                {"offset", {c.offsetX, c.offsetY}}, {"rotation", c.rotation}};
            switch (c.shape) {
                case EntityColliderShape::Box: cj["size"] = {c.width, c.height}; break;
                case EntityColliderShape::Circle: cj["radius"] = c.radius; break;
                case EntityColliderShape::Capsule: cj["radius"] = c.radius; cj["height"] = c.height; break;
                case EntityColliderShape::Polygon:
                case EntityColliderShape::Line: cj["points"] = c.points; break;
                case EntityColliderShape::Point: break;
            }
            list.push_back(std::move(cj));
        }
        j["colliders"] = std::move(list);
    }
    return j;
}

bool EntityProfile::fromJson(const nlohmann::json& j, std::string* error) {
    try {
        if (j.at("format").get<std::string>() != "wintools.entity") {
            return setErr(error, "Unsupported entity document format");
        }
        if (j.at("version").get<int>() != CurrentVersion) {
            return setErr(error, "Unsupported entity document version");
        }
        EntityProfile parsed;
        parsed.name = j.at("name").get<std::string>();
        parsed.animationProject = j.value("animation_project", std::string{});
        parsed.defaultClip = j.value("default_clip", std::string{});
        parsed.fightingCharacter = j.value("fighting_character", std::string{});
        if (j.contains("sounds") && j["sounds"].is_object()) {
            for (const auto& [k, v] : j["sounds"].items()) {
                if (v.is_string()) parsed.sounds[k] = v.get<std::string>();
            }
        }
        if (j.contains("effects") && j["effects"].is_object()) {
            for (const auto& [k, v] : j["effects"].items()) {
                if (v.is_string()) parsed.effects[k] = v.get<std::string>();
            }
        }
        if (j.contains("properties") && j["properties"].is_object()) {
            for (const auto& [k, v] : j["properties"].items()) {
                if (v.is_string()) parsed.properties[k] = v.get<std::string>();
            }
        }
        if (j.contains("colliders") && j["colliders"].is_array()) {
            for (const auto& cj : j["colliders"]) {
                EntityCollider c;
                c.name = cj.value("name", std::string("collider"));
                if (!EntityCollider::shapeFromName(cj.value("shape", std::string("box")), c.shape)) {
                    return setErr(error, "Collider '" + c.name + "': unknown shape");
                }
                c.semantic = cj.value("semantic", std::string("hitbox"));
                c.isTrigger = cj.value("is_trigger", false);
                c.rotation = cj.value("rotation", 0.f);
                if (cj.contains("offset") && cj["offset"].is_array() && cj["offset"].size() == 2) {
                    c.offsetX = cj["offset"][0].get<float>();
                    c.offsetY = cj["offset"][1].get<float>();
                }
                if (cj.contains("size") && cj["size"].is_array() && cj["size"].size() == 2) {
                    c.width = cj["size"][0].get<float>();
                    c.height = cj["size"][1].get<float>();
                }
                c.radius = cj.value("radius", c.radius);
                if (c.shape == EntityColliderShape::Capsule) c.height = cj.value("height", c.height);
                if (cj.contains("points") && cj["points"].is_array()) {
                    for (const auto& pt : cj["points"]) {
                        if (pt.is_array() && pt.size() == 2) {
                            c.points.push_back({pt[0].get<float>(), pt[1].get<float>()});
                        }
                    }
                }
                parsed.colliders.push_back(std::move(c));
            }
        }
        if (!parsed.validate(error)) {
            return false;
        }
        *this = std::move(parsed);
        return true;
    } catch (const std::exception& ex) {
        return setErr(error, std::string("Invalid entity document: ") + ex.what());
    }
}

bool EntityProfile::load(const std::filesystem::path& path, std::string* error) {
    if (error) error->clear();
    std::ifstream in(path);
    if (!in) {
        return setErr(error, "Cannot open entity document: " + path.u8string());
    }
    try {
        nlohmann::json j;
        in >> j;
        return fromJson(j, error);
    } catch (const std::exception& ex) {
        return setErr(error, std::string("Cannot parse entity document: ") + ex.what());
    }
}

bool EntityProfile::save(const std::filesystem::path& path, std::string* error) const {
    if (error) error->clear();
    if (!validate(error)) {
        return false;
    }
    std::error_code ec;
    if (!path.parent_path().empty()) {
        std::filesystem::create_directories(path.parent_path(), ec);
    }
    std::ofstream out(path);
    if (!out) {
        return setErr(error, "Cannot create entity document: " + path.u8string());
    }
    out << toJson().dump(2) << '\n';
    if (!out) {
        return setErr(error, "Failed while writing entity document: " + path.u8string());
    }
    return true;
}

// =========================================================================
// EntityWorkspace
// =========================================================================

EntityWorkspace::EntityWorkspace() {
    syncBuffers();
}

void EntityWorkspace::bindConnectors(
    AudioConnectorWorkspace* audio, ParticleConnectorWorkspace* particles) {
    m_audio = audio;
    m_particles = particles;
}

void EntityWorkspace::newEntity() {
    m_selectedCollider = -1;
    resetView();
    m_profile = {};
    m_profile.name = "Entity";
    m_path.clear();
    m_hasPreviewClip = false;
    m_hasPreviewTexture = false;
    m_previewFrame = 0;
    m_previewTimer = 0.f;
    m_dirty = false;
    syncBuffers();
    m_status = "Nouvelle entité prête à être connectée.";
}

bool EntityWorkspace::loadFile(const std::filesystem::path& path, std::string* error) {
    EntityProfile loaded;
    if (!loaded.load(path, error)) {
        m_status = error ? *error : "Impossible de charger l'entité.";
        return false;
    }
    m_profile = std::move(loaded);
    m_path = path;
    m_dirty = false;
    syncBuffers();
    refreshAnimationPreview();
    m_status = "Entité chargée : " + path.filename().u8string();
    return true;
}

bool EntityWorkspace::saveFile(std::string* error) {
    if (m_path.empty()) {
        return setErr(error, "Utilisez 'Enregistrer sous...' pour sauvegarder cette entité.");
    }
    return saveFileAs(m_path, error);
}

bool EntityWorkspace::saveFileAs(const std::filesystem::path& path, std::string* error) {
    if (!m_profile.save(path, error)) {
        m_status = error ? *error : "Échec de sauvegarde de l'entité.";
        return false;
    }
    m_path = path;
    m_dirty = false;
    m_status = "Entité enregistrée : " + path.filename().u8string();
    return true;
}

void EntityWorkspace::syncBuffers() {
    copyBuf(m_nameBuf, m_profile.name);
    copyBuf(m_animProjBuf, m_profile.animationProject);
    copyBuf(m_defaultClipBuf, m_profile.defaultClip);
    copyBuf(m_fighterBuf, m_profile.fightingCharacter);
}

void EntityWorkspace::refreshAnimationPreview() {
    m_hasPreviewClip = false;
    m_hasPreviewTexture = false;
    m_previewFrame = 0;
    m_previewTimer = 0.f;
    if (m_profile.animationProject.empty()) {
        return;
    }
    const auto resolved = resolveRelative(m_profile.animationProject, m_path);
    std::string err;
    win::AnimClip clip;
    if (win::LoadAnimClip(resolved.u8string(), clip, &err)) {
        m_previewClip = std::move(clip);
        m_hasPreviewClip = !m_previewClip.frames.empty();
        if (!m_previewClip.sheet.empty()) {
            std::filesystem::path sheet = std::filesystem::u8path(m_previewClip.sheet);
            if (sheet.is_relative()) {
                sheet = resolved.parent_path() / sheet;
            }
            if (m_previewTexture.loadFromFile(sheet.string())) {
                m_hasPreviewTexture = true;
            }
        }
    }
}

void EntityWorkspace::update(float dt) {
    if (!m_playing || !m_hasPreviewClip || m_previewClip.frames.empty()) {
        return;
    }
    const auto& frame = m_previewClip.frames[static_cast<std::size_t>(m_previewFrame)];
    const float dur = frame.duration > 0.001f ? frame.duration : (1.f / 12.f);
    m_previewTimer += dt;
    while (m_previewTimer >= dur) {
        m_previewTimer -= dur;
        m_previewFrame = (m_previewFrame + 1) % static_cast<int>(m_previewClip.frames.size());
    }
}

sf::FloatRect EntityWorkspace::previewBounds(const sf::RenderWindow& window) const {
    const sf::Vector2u ws = window.getSize();
    const ImVec2 ds = ImGui::GetIO().DisplaySize;
    const float sx = std::max(0.01f, static_cast<float>(ws.x) / std::max(1.f, ds.x));
    const float sy = std::max(0.01f, static_cast<float>(ws.y) / std::max(1.f, ds.y));
    const float left = 340.f * sx;
    const float right = 380.f * sx;
    const float top = (m_topInset >= 0.f ? m_topInset : ImGui::GetFrameHeight()) * sy;
    return sf::FloatRect(
        {left, top},
        {std::max(1.f, static_cast<float>(ws.x) - left - right),
         std::max(1.f, static_cast<float>(ws.y) - top)});
}

void EntityWorkspace::applySnapshot(const Snapshot& snap) {
    m_profile = snap.profile;
    m_selectedCollider = m_profile.colliders.empty()
        ? -1
        : std::clamp(snap.selectedCollider, -1, static_cast<int>(m_profile.colliders.size()) - 1);
    m_dirty = true;
    syncBuffers();
    refreshAnimationPreview();
}

void EntityWorkspace::pushHistory(const char* label) {
    m_history.push(captureSnapshot(), label ? label : "Modification entité");
}

void EntityWorkspace::undo() {
    Snapshot restored;
    if (m_history.undo(captureSnapshot(), restored)) {
        applySnapshot(restored);
        m_status = "Action entité annulée.";
    }
}

void EntityWorkspace::redo() {
    Snapshot restored;
    if (m_history.redo(captureSnapshot(), restored)) {
        applySnapshot(restored);
        m_status = "Action entité rétablie.";
    }
}

void EntityWorkspace::jumpToUndo(std::size_t idx) {
    Snapshot restored;
    if (m_history.jumpToUndo(idx, captureSnapshot(), restored)) {
        applySnapshot(restored);
        m_status = "Retour à l'étape entité sélectionnée.";
    }
}

void EntityWorkspace::jumpToRedo(std::size_t idx) {
    Snapshot restored;
    if (m_history.jumpToRedo(idx, captureSnapshot(), restored)) {
        applySnapshot(restored);
        m_status = "Étape entité rétablie.";
    }
}

void EntityWorkspace::applyArchetypeTemplate(int archetypeIdx) {
    pushHistory("Appliquer archétype entité");
    static constexpr const char* kKeys[] = {
        "prop", "npc", "enemy_platformer", "pickup_chest", "platform", "trigger_zone"
    };
    const int idx = std::clamp(archetypeIdx, 0, 5);
    m_profile.applyArchetype(idx);
    m_selectedCollider = m_profile.colliders.empty()
        ? -1
        : static_cast<int>(m_profile.colliders.size()) - 1;
    m_dirty = true;
    m_status = std::string("Modèle appliqué : ") + kKeys[idx];
}

void EntityWorkspace::updatePreviewNavigation(const sf::FloatRect& canvas, const sf::Vector2u& ws) {
    ImGuiIO& io = ImGui::GetIO();
    const float sx = static_cast<float>(ws.x) / std::max(1.f, io.DisplaySize.x);
    const float sy = static_cast<float>(ws.y) / std::max(1.f, io.DisplaySize.y);
    const sf::Vector2f mouse{io.MousePos.x * sx, io.MousePos.y * sy};
    const bool over = mouse.x >= canvas.position.x && mouse.y >= canvas.position.y &&
                      mouse.x < canvas.position.x + canvas.size.x &&
                      mouse.y < canvas.position.y + canvas.size.y;
    const sf::Vector2f c{canvas.position.x + canvas.size.x * 0.5f,
                         canvas.position.y + canvas.size.y * 0.5f};
    const float perPixel = 0.5f / std::max(0.05f, m_viewZoom);
    const sf::Vector2f worldMouse{
        m_viewCenter.x + (mouse.x - c.x) * perPixel,
        m_viewCenter.y + (mouse.y - c.y) * perPixel
    };

    if (!io.WantTextInput && ImGui::IsKeyPressed(ImGuiKey_Home)) {
        resetView();
    }

    if (over && !io.WantCaptureMouse && io.MouseWheel != 0.f) {
        const float before = 0.5f / std::max(0.05f, m_viewZoom);
        const sf::Vector2f anchor{m_viewCenter.x + (mouse.x - c.x) * before,
                                  m_viewCenter.y + (mouse.y - c.y) * before};
        m_viewZoom = std::clamp(m_viewZoom * std::pow(1.15f, io.MouseWheel), 0.1f, 16.f);
        const float after = 0.5f / std::max(0.05f, m_viewZoom);
        m_viewCenter = {anchor.x - (mouse.x - c.x) * after, anchor.y - (mouse.y - c.y) * after};
    }

    // Drag d'un collider (clic gauche sur son centre/contour) avec snap grille
    if (m_colliderDragging) {
        if (!ImGui::IsMouseDown(ImGuiMouseButton_Left) ||
            m_selectedCollider < 0 ||
            m_selectedCollider >= static_cast<int>(m_profile.colliders.size())) {
            if (m_colliderDragMoved) {
                m_history.push(m_dragStartSnapshot, "Déplacement collider");
            }
            m_colliderDragging = false;
            m_colliderDragMoved = false;
        } else {
            auto& col = m_profile.colliders[static_cast<std::size_t>(m_selectedCollider)];
            const sf::Vector2f target = snapVectorToGrid(
                worldMouse + m_colliderDragOffset, m_snapEnabled, m_gridStep);
            if (std::abs(col.offsetX - target.x) > 0.001f ||
                std::abs(col.offsetY - target.y) > 0.001f) {
                col.offsetX = target.x;
                col.offsetY = target.y;
                m_colliderDragMoved = true;
                m_dirty = true;
            }
            return;
        }
    }

    const bool panHeld = ImGui::IsMouseDown(ImGuiMouseButton_Middle) ||
        ImGui::IsMouseDown(ImGuiMouseButton_Right) ||
        (!io.WantTextInput && ImGui::IsKeyDown(ImGuiKey_Space) &&
         ImGui::IsMouseDown(ImGuiMouseButton_Left));

    if (!panHeld && over && !io.WantCaptureMouse &&
        ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
        const float pickR = 14.f * perPixel;
        for (std::size_t i = m_profile.colliders.size(); i > 0; --i) {
            const auto& col = m_profile.colliders[i - 1];
            const float dx = worldMouse.x - col.offsetX;
            const float dy = worldMouse.y - col.offsetY;
            bool hit = (dx * dx + dy * dy <= pickR * pickR);
            if (!hit && col.shape == EntityColliderShape::Box) {
                hit = std::abs(dx) <= col.width * 0.5f && std::abs(dy) <= col.height * 0.5f;
            } else if (!hit && col.shape == EntityColliderShape::Circle) {
                hit = (dx * dx + dy * dy <= col.radius * col.radius);
            }
            if (hit) {
                m_selectedCollider = static_cast<int>(i - 1);
                m_dragStartSnapshot = captureSnapshot();
                m_colliderDragMoved = false;
                m_colliderDragging = true;
                m_colliderDragOffset = {col.offsetX - worldMouse.x, col.offsetY - worldMouse.y};
                return;
            }
        }
    }

    if (!panHeld) {
        m_viewDragging = false;
    } else if (!m_viewDragging && over && !io.WantCaptureMouse) {
        m_viewDragging = true;
    }
    if (m_viewDragging) {
        m_viewCenter.x -= io.MouseDelta.x * sx * perPixel;
        m_viewCenter.y -= io.MouseDelta.y * sy * perPixel;
    }
}

namespace {
sf::Color colliderColor(const std::string& semantic) {
    if (semantic == "hitbox") return sf::Color(255, 85, 75);
    if (semantic == "hurtbox") return sf::Color(70, 200, 140);
    if (semantic == "pushbox") return sf::Color(240, 200, 70);
    if (semantic == "platform_collision") return sf::Color(80, 170, 255);
    if (semantic == "interactive_zone") return sf::Color(190, 110, 255);
    return sf::Color(210, 210, 210);
}
} // namespace

void EntityWorkspace::renderColliders(sf::RenderWindow& window) const {
    const float invZ = 0.5f / std::max(0.05f, m_viewZoom);
    for (std::size_t i = 0; i < m_profile.colliders.size(); ++i) {
        const auto& collider = m_profile.colliders[i];
        const auto pts = collider.outline();
        if (pts.size() < 2) continue;
        const bool sel = static_cast<int>(i) == m_selectedCollider;
        sf::Color color = colliderColor(collider.semantic);
        const bool closed = collider.shape != EntityColliderShape::Line;
        const bool fillable = collider.shape == EntityColliderShape::Box ||
                              collider.shape == EntityColliderShape::Circle ||
                              collider.shape == EntityColliderShape::Capsule ||
                              collider.shape == EntityColliderShape::Polygon ||
                              collider.shape == EntityColliderShape::Point;
        if (fillable) {
            sf::ConvexShape fill(pts.size());
            for (std::size_t k = 0; k < pts.size(); ++k) fill.setPoint(k, {pts[k][0], pts[k][1]});
            fill.setFillColor(sf::Color(color.r, color.g, color.b,
                                        sel ? (collider.isTrigger ? 38 : 68) : (collider.isTrigger ? 18 : 38)));
            window.draw(fill);
        }
        sf::VertexArray lines(sf::PrimitiveType::LineStrip);
        const sf::Color lineCol = sel ? sf::Color(245, 248, 255) : color;
        for (const auto& p : pts) lines.append(sf::Vertex{{p[0], p[1]}, lineCol});
        if (closed) lines.append(sf::Vertex{{pts.front()[0], pts.front()[1]}, lineCol});
        window.draw(lines);

        // Poignée centrale discrète pour déplacer le collider
        const float r = (sel ? 4.5f : 3.f) * invZ;
        sf::CircleShape dot(r);
        dot.setOrigin({r, r});
        dot.setPosition({collider.offsetX, collider.offsetY});
        dot.setFillColor(sel ? sf::Color(255, 255, 255, 240) : sf::Color(color.r, color.g, color.b, 200));
        dot.setOutlineColor(color);
        dot.setOutlineThickness(1.f * invZ);
        window.draw(dot);
    }
}

void EntityWorkspace::renderPreview(sf::RenderWindow& window) {
    const sf::FloatRect canvas = previewBounds(window);
    const sf::Vector2u ws = window.getSize();
    updatePreviewNavigation(canvas, ws);
    sf::View view;
    view.setCenter(m_viewCenter);
    view.setSize({canvas.size.x * 0.5f / m_viewZoom, canvas.size.y * 0.5f / m_viewZoom});
    view.setViewport(sf::FloatRect(
        {canvas.position.x / static_cast<float>(ws.x),
         canvas.position.y / static_cast<float>(ws.y)},
        {canvas.size.x / static_cast<float>(ws.x),
         canvas.size.y / static_cast<float>(ws.y)}));

    const sf::View prev = window.getView();
    window.setView(view);

    if (m_showGrid) {
        drawAdaptiveViewportGrid(window, view, canvas, m_gridStep, true);
    } else {
        const sf::Vector2f vs = view.getSize();
        sf::RectangleShape bg(vs);
        bg.setPosition({view.getCenter().x - vs.x * 0.5f, view.getCenter().y - vs.y * 0.5f});
        bg.setFillColor(sf::Color(21, 27, 36));
        window.draw(bg);
    }

    if (m_hasPreviewClip && m_hasPreviewTexture && !m_previewClip.frames.empty()) {
        const auto& frame = m_previewClip.frames[static_cast<std::size_t>(m_previewFrame)];
        sf::Sprite sprite(m_previewTexture);
        sprite.setTextureRect(sf::IntRect({frame.x, frame.y}, {frame.w, frame.h}));
        sprite.setOrigin({frame.pivotX * frame.w, frame.pivotY * frame.h});
        sprite.setPosition({0.f, 0.f});
        window.draw(sprite);

        for (const auto& box : frame.boxes) {
            sf::RectangleShape rect({static_cast<float>(box.w), static_cast<float>(box.h)});
            rect.setPosition({static_cast<float>(box.x), static_cast<float>(box.y)});
            sf::Color c = (box.type == win::AnimBoxType::Hit)
                ? sf::Color(255, 85, 75, 220)
                : (box.type == win::AnimBoxType::Hurt)
                    ? sf::Color(70, 200, 140, 220)
                    : sf::Color(80, 170, 255, 220);
            rect.setFillColor(sf::Color(c.r, c.g, c.b, 40));
            rect.setOutlineThickness(1.f);
            rect.setOutlineColor(c);
            window.draw(rect);
        }
    }
    // Sans animation liee : uniquement la grille et le repere (0,0), pas de silhouette.

    renderColliders(window);

    window.setView(prev);
    if (m_showGrid) {
        drawViewportOriginLabels(window, view, canvas, true);
    }
}

void EntityWorkspace::renderCollidersUi() {
    static const char* shapeNames[] = {"Box", "Circle", "Capsule", "Polygon", "Line", "Point"};
    static const char* semantics[] = {"hitbox", "hurtbox", "pushbox", "platform_collision",
                                      "interactive_zone", "custom"};
    if (!ImGui::CollapsingHeader("Colliders custom")) return;
    if (ImGui::Button("+ Collider")) {
        pushHistory("Ajout collider");
        EntityCollider c;
        c.name = "collider_" + std::to_string(m_profile.colliders.size() + 1);
        m_profile.colliders.push_back(c);
        m_selectedCollider = static_cast<int>(m_profile.colliders.size()) - 1;
        m_dirty = true;
    }
    int removeIndex = -1;
    for (std::size_t i = 0; i < m_profile.colliders.size(); ++i) {
        auto& c = m_profile.colliders[i];
        ImGui::PushID(static_cast<int>(i));
        const bool selected = static_cast<int>(i) == m_selectedCollider;
        if (ImGui::Selectable((c.name + "  [" + EntityCollider::shapeName(c.shape) + "]").c_str(), selected)) {
            m_selectedCollider = static_cast<int>(i);
        }
        if (selected) {
            char nameBuf[128];
            std::snprintf(nameBuf, sizeof(nameBuf), "%s", c.name.c_str());
            if (ImGui::InputText("Nom", nameBuf, sizeof(nameBuf))) { c.name = nameBuf; m_dirty = true; }
            int shape = static_cast<int>(c.shape);
            if (ImGui::Combo("Forme", &shape, shapeNames, 6)) {
                c.shape = static_cast<EntityColliderShape>(shape);
                if (c.shape == EntityColliderShape::Polygon && c.points.size() < 3) {
                    c.points = {{-8.f, -8.f}, {8.f, -8.f}, {0.f, 8.f}};
                } else if (c.shape == EntityColliderShape::Line && c.points.size() != 2) {
                    c.points = {{-8.f, 0.f}, {8.f, 0.f}};
                } else if (c.shape == EntityColliderShape::Capsule && c.height < c.radius * 2.f) {
                    c.height = c.radius * 2.f;
                }
                m_dirty = true;
            }
            int sem = 5;
            for (int k = 0; k < 6; ++k) if (c.semantic == semantics[k]) sem = k;
            if (ImGui::Combo("Sémantique", &sem, semantics, 6)) { c.semantic = semantics[sem]; m_dirty = true; }
            if (ImGui::Checkbox("Trigger", &c.isTrigger)) m_dirty = true;
            float offset[2] = {c.offsetX, c.offsetY};
            if (ImGui::DragFloat2("Offset", offset, 0.5f)) { c.offsetX = offset[0]; c.offsetY = offset[1]; m_dirty = true; }
            if (ImGui::DragFloat("Rotation", &c.rotation, 0.5f, -360.f, 360.f)) m_dirty = true;
            switch (c.shape) {
                case EntityColliderShape::Box: {
                    float size[2] = {c.width, c.height};
                    if (ImGui::DragFloat2("Taille", size, 0.5f, 0.1f, 4096.f)) { c.width = std::max(0.1f, size[0]); c.height = std::max(0.1f, size[1]); m_dirty = true; }
                    break;
                }
                case EntityColliderShape::Circle:
                    if (ImGui::DragFloat("Rayon", &c.radius, 0.5f, 0.1f, 4096.f)) { c.radius = std::max(0.1f, c.radius); m_dirty = true; }
                    break;
                case EntityColliderShape::Capsule:
                    if (ImGui::DragFloat("Rayon", &c.radius, 0.5f, 0.1f, 4096.f)) { c.radius = std::max(0.1f, c.radius); c.height = std::max(c.height, c.radius * 2.f); m_dirty = true; }
                    if (ImGui::DragFloat("Hauteur", &c.height, 0.5f, 0.2f, 4096.f)) { c.height = std::max(c.height, c.radius * 2.f); m_dirty = true; }
                    break;
                case EntityColliderShape::Polygon:
                case EntityColliderShape::Line: {
                    int removeVertex = -1;
                    for (std::size_t v = 0; v < c.points.size(); ++v) {
                        ImGui::PushID(1000 + static_cast<int>(v));
                        if (ImGui::DragFloat2("Sommet", c.points[v].data(), 0.5f)) m_dirty = true;
                        if (c.shape == EntityColliderShape::Polygon && c.points.size() > 3) {
                            ImGui::SameLine();
                            if (ImGui::SmallButton("x")) removeVertex = static_cast<int>(v);
                        }
                        ImGui::PopID();
                    }
                    if (removeVertex >= 0) { c.points.erase(c.points.begin() + removeVertex); m_dirty = true; }
                    if (c.shape == EntityColliderShape::Polygon && ImGui::SmallButton("+ Sommet")) {
                        c.points.push_back(c.points.empty() ? std::array<float, 2>{0.f, 0.f} : c.points.back());
                        m_dirty = true;
                    }
                    break;
                }
                case EntityColliderShape::Point: break;
            }
            if (ImGui::Button("Supprimer ce collider")) removeIndex = static_cast<int>(i);
        }
        ImGui::PopID();
    }
    if (removeIndex >= 0) {
        pushHistory("Suppression collider");
        m_profile.colliders.erase(m_profile.colliders.begin() + removeIndex);
        m_selectedCollider = -1;
        m_dirty = true;
    }
}

void EntityWorkspace::renderUi() {
    const float topInset = m_topInset >= 0.f ? m_topInset : ImGui::GetFrameHeight();
    const ImVec2 ds = ImGui::GetIO().DisplaySize;
    const float panelH = std::max(160.f, ds.y - topInset);

    // Left panel: identity & asset links
    ImGui::SetNextWindowPos(ImVec2(0.f, topInset), ImGuiCond_Always);
    ImGui::SetNextWindowSize(ImVec2(340.f, panelH), ImGuiCond_Always);
    if (ImGui::Begin("Entité  |  Objets du Monde & RPG", nullptr,
                     ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize |
                     ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings)) {
        ImGui::TextWrapped("Objets hors combat de jeu de baston : PNJ, coffres, décors, "
                           "plateformes, ennemis plateforme/RPG et zones déclenchables (.wtentity.json).");
        ImGui::TextDisabled("Astuce : pour les moves, frame data et combos -> FightingCharacter.");
        ImGui::Separator();
        if (ImGui::Button("Nouvelle")) newEntity();
        ImGui::SameLine();
        if (ImGui::Button("Ouvrir...") && m_filePicker) {
            std::string err;
            if (auto p = m_filePicker(false, "entity", m_path, &err)) {
                loadFile(*p, &err);
            } else if (!err.empty()) {
                m_status = err;
            }
        }
        ImGui::SameLine();
        if (ImGui::Button("Sauvegarder")) {
            std::string err;
            if (m_path.empty() && m_filePicker) {
                if (auto p = m_filePicker(true, "entity",
                                          std::filesystem::path(m_profile.name + ".wtentity.json"), &err)) {
                    saveFileAs(*p, &err);
                }
            } else if (!saveFile(&err) && !err.empty()) {
                m_status = err;
            }
        }
        ImGui::Separator();

        if (ImGui::InputText("Nom", m_nameBuf.data(), m_nameBuf.size())) {
            m_profile.name = m_nameBuf.data();
            m_dirty = true;
        }
        static const char* kArchetypes[] = {
            "Décor / Prop", "PNJ / Dialogue", "Ennemi (plateforme/RPG)",
            "Coffre / Collectable", "Plateforme / Mécanisme", "Déclencheur / Zone"
        };
        ImGui::SetNextItemWidth(190.f);
        ImGui::Combo("##arch", &m_archetypeIdx, kArchetypes, 6);
        ImGui::SameLine();
        if (ImGui::SmallButton("Appliquer modèle")) {
            applyArchetypeTemplate(m_archetypeIdx);
        }

        ImGui::Separator();
        ImGui::TextUnformatted("Animation liée");
        if (ImGui::InputText("Fichier", m_animProjBuf.data(), m_animProjBuf.size())) {
            m_profile.animationProject = m_animProjBuf.data();
            m_dirty = true;
        }
        if (ImGui::Button("Choisir animation...") && m_filePicker) {
            std::string err;
            if (auto p = m_filePicker(false, "animation", m_path.parent_path(), &err)) {
                m_profile.animationProject = makeRelativeIfPossible(*p, m_path);
                syncBuffers();
                refreshAnimationPreview();
                m_dirty = true;
            }
        }
        ImGui::SameLine();
        if (ImGui::Button("Recharger aperçu")) {
            refreshAnimationPreview();
        }
        if (ImGui::InputText("Clip par défaut", m_defaultClipBuf.data(), m_defaultClipBuf.size())) {
            m_profile.defaultClip = m_defaultClipBuf.data();
            m_dirty = true;
        }
        if (m_hasPreviewClip) {
            ImGui::Checkbox("Lecture aperçu", &m_playing);
            ImGui::SameLine();
            ImGui::Text("Frame %d / %zu", m_previewFrame + 1, m_previewClip.frames.size());
        }

        ImGui::Separator();
        renderCollidersUi();
        ImGui::Separator();
        if (ImGui::CollapsingHeader("Pont optionnel vers FightingCharacter")) {
            ImGui::TextDisabled("Uniquement si cette entité embarque un combattant.");
            if (ImGui::InputText("Combattant", m_fighterBuf.data(), m_fighterBuf.size())) {
                m_profile.fightingCharacter = m_fighterBuf.data();
                m_dirty = true;
            }
            if (ImGui::Button("Lier combattant...") && m_filePicker) {
                std::string err;
                if (auto p = m_filePicker(false, "character", m_path.parent_path(), &err)) {
                    m_profile.fightingCharacter = makeRelativeIfPossible(*p, m_path);
                    syncBuffers();
                    m_dirty = true;
                }
            }
            if (!m_profile.fightingCharacter.empty() && m_onOpenCharacter) {
                ImGui::SameLine();
                if (ImGui::Button("Ouvrir dans Studio")) {
                    m_onOpenCharacter(resolveRelative(m_profile.fightingCharacter, m_path));
                }
            }
        }

        ImGui::Separator();
        ImGui::Checkbox("Grille & axes (0,0)", &m_showGrid);
        ImGui::SameLine();
        if (ImGui::SmallButton("Centrer (Home)")) resetView();
        drawSnapGridControls(m_snapEnabled, m_gridStep, "ent_snap");
        ImGui::TextDisabled("Glisser un collider : déplacer | %s", viewportNavigationHint());
        if (!m_status.empty()) {
            ImGui::Separator();
            ImGui::TextWrapped("%s", m_status.c_str());
        }
    }
    ImGui::End();

    // Right panel: Audio, Particles & Custom Properties connectors
    ImGui::SetNextWindowPos(ImVec2(ds.x - 380.f, topInset), ImGuiCond_Always);
    ImGui::SetNextWindowSize(ImVec2(380.f, panelH), ImGuiCond_Always);
    if (ImGui::Begin("Connecteurs  |  Audio, VFX & Props", nullptr,
                     ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize |
                     ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings)) {
        const auto audioIds = m_audio ? m_audio->getIds() : std::vector<std::string>{};
        const auto vfxIds = m_particles ? m_particles->getEmitterIds() : std::vector<std::string>{};

        if (ImGui::CollapsingHeader("Sons liés (AudioManager)", ImGuiTreeNodeFlags_DefaultOpen)) {
            ImGui::SetNextItemWidth(160.f);
            ImGui::InputText("Slot##snd", m_newSoundSlot.data(), m_newSoundSlot.size());
            ImGui::SameLine();
            if (ImGui::Button("+ Ajouter son") && m_newSoundSlot[0] != '\0') {
                m_profile.sounds.emplace(m_newSoundSlot.data(), audioIds.empty() ? "" : audioIds.front());
                m_dirty = true;
            }
            if (audioIds.empty()) {
                ImGui::TextDisabled("Astuce : ajoutez des sons dans 'Banque Audio' pour les sélectionner ici.");
            }
            std::string removeKey;
            for (auto& [slot, id] : m_profile.sounds) {
                ImGui::PushID(("snd_" + slot).c_str());
                ImGui::Text("%s", slot.c_str());
                ImGui::SameLine(100.f);
                ImGui::SetNextItemWidth(160.f);
                if (comboFromIds("##id", id, audioIds)) {
                    m_dirty = true;
                }
                ImGui::SameLine();
                if (ImGui::SmallButton("Test") && m_audio && !id.empty()) {
                    m_audio->playPreview(id);
                }
                ImGui::SameLine();
                if (ImGui::SmallButton("X")) {
                    removeKey = slot;
                }
                ImGui::PopID();
            }
            if (!removeKey.empty()) {
                m_profile.sounds.erase(removeKey);
                m_dirty = true;
            }
        }

        if (ImGui::CollapsingHeader("Particules / VFX liés (ParticleSystem)", ImGuiTreeNodeFlags_DefaultOpen)) {
            ImGui::SetNextItemWidth(160.f);
            ImGui::InputText("Slot##vfx", m_newEffectSlot.data(), m_newEffectSlot.size());
            ImGui::SameLine();
            if (ImGui::Button("+ Ajouter VFX") && m_newEffectSlot[0] != '\0') {
                m_profile.effects.emplace(m_newEffectSlot.data(), vfxIds.empty() ? "" : vfxIds.front());
                m_dirty = true;
            }
            std::string removeKey;
            for (auto& [slot, id] : m_profile.effects) {
                ImGui::PushID(("vfx_" + slot).c_str());
                ImGui::Text("%s", slot.c_str());
                ImGui::SameLine(100.f);
                ImGui::SetNextItemWidth(190.f);
                if (comboFromIds("##id", id, vfxIds)) {
                    m_dirty = true;
                }
                ImGui::SameLine();
                if (ImGui::SmallButton("X")) {
                    removeKey = slot;
                }
                ImGui::PopID();
            }
            if (!removeKey.empty()) {
                m_profile.effects.erase(removeKey);
                m_dirty = true;
            }
        }

        if (ImGui::CollapsingHeader("Propriétés custom", ImGuiTreeNodeFlags_DefaultOpen)) {
            ImGui::SetNextItemWidth(110.f);
            ImGui::InputText("Clé", m_newPropKey.data(), m_newPropKey.size());
            ImGui::SameLine();
            ImGui::SetNextItemWidth(130.f);
            ImGui::InputText("Valeur", m_newPropVal.data(), m_newPropVal.size());
            ImGui::SameLine();
            if (ImGui::Button("+##prop") && m_newPropKey[0] != '\0') {
                m_profile.properties[m_newPropKey.data()] = m_newPropVal.data();
                m_dirty = true;
            }
            std::string removeKey;
            for (auto& [k, v] : m_profile.properties) {
                ImGui::PushID(("prop_" + k).c_str());
                std::array<char, 128> valBuf{};
                copyBuf(valBuf, v);
                ImGui::Text("%s", k.c_str());
                ImGui::SameLine(120.f);
                ImGui::SetNextItemWidth(190.f);
                if (ImGui::InputText("##val", valBuf.data(), valBuf.size())) {
                    v = valBuf.data();
                    m_dirty = true;
                }
                ImGui::SameLine();
                if (ImGui::SmallButton("X")) {
                    removeKey = k;
                }
                ImGui::PopID();
            }
            if (!removeKey.empty()) {
                m_profile.properties.erase(removeKey);
                m_dirty = true;
            }
        }
    }
    ImGui::End();
}

} // namespace win::tools
