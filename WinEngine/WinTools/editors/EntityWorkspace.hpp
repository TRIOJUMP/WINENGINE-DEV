#pragma once

#include "AudioConnector.hpp"
#include "ParticleConnector.hpp"
#include "WinToolsHistory.hpp"

#include <win/Animation/AnimFormat.hpp>
#include <win/Tools/WinToolsAssets.hpp>

#include <SFML/Graphics.hpp>
#include <nlohmann/json.hpp>
#include <array>
#include <cstddef>
#include <filesystem>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace win::tools {

// Collider custom d'une entite (formes alignees sur win::Physics::CollisionShape).
enum class EntityColliderShape { Box, Circle, Capsule, Polygon, Line, Point };

struct EntityCollider {
    std::string name = "collider";
    EntityColliderShape shape = EntityColliderShape::Box;
    // hitbox, hurtbox, pushbox, platform_collision, interactive_zone, custom
    std::string semantic = "hitbox";
    bool isTrigger = false;
    float offsetX = 0.f;
    float offsetY = 0.f;
    float rotation = 0.f;   // degres
    float width = 16.f;     // Box
    float height = 16.f;    // Box, Capsule (hauteur totale)
    float radius = 8.f;     // Circle, Capsule
    std::vector<std::array<float, 2>> points;  // Polygon (>=3), Line (2)

    static const char* shapeName(EntityColliderShape shape);
    static bool shapeFromName(const std::string& name, EntityColliderShape& out);
    bool validate(std::string* error = nullptr) const;
    // Contour monde (offset + rotation appliques) pour le rendu / les tests.
    std::vector<std::array<float, 2>> outline() const;
};

struct EntityProfile {
    static constexpr int CurrentVersion = 1;

    std::string name = "Entity";
    std::string animationProject;
    std::string defaultClip;
    std::string fightingCharacter;
    std::map<std::string, std::string> sounds;
    std::map<std::string, std::string> effects;
    std::map<std::string, std::string> properties;
    std::vector<EntityCollider> colliders;

    void applyArchetype(int index);
    bool validate(std::string* error = nullptr) const;
    nlohmann::json toJson() const;
    bool fromJson(const nlohmann::json& j, std::string* error = nullptr);
    bool load(const std::filesystem::path& path, std::string* error = nullptr);
    bool save(const std::filesystem::path& path, std::string* error = nullptr) const;
};

using EntityFilePickCallback = std::function<std::optional<std::filesystem::path>(
    bool save, const char* kind, const std::filesystem::path& initialPath, std::string* error)>;

class EntityWorkspace {
public:
    EntityWorkspace();

    void bindConnectors(AudioConnectorWorkspace* audio, ParticleConnectorWorkspace* particles);
    void setFilePicker(EntityFilePickCallback picker) { m_filePicker = std::move(picker); }
    void setTopInset(float inset) noexcept { m_topInset = inset; }
    void setOnOpenCharacter(std::function<void(const std::filesystem::path&)> cb) {
        m_onOpenCharacter = std::move(cb);
    }

    void newEntity();
    bool loadFile(const std::filesystem::path& path, std::string* error = nullptr);
    bool saveFile(std::string* error = nullptr);
    bool saveFileAs(const std::filesystem::path& path, std::string* error = nullptr);

    void update(float dt);
    void renderPreview(sf::RenderWindow& window);
    void renderUi();
    void resetView() noexcept { m_viewCenter = {0.f, -32.f}; m_viewZoom = 1.f; }
    float getViewZoom() const noexcept { return m_viewZoom; }

    const EntityProfile& getProfile() const { return m_profile; }
    const std::filesystem::path& getPath() const { return m_path; }
    bool isDirty() const { return m_dirty; }
    const std::string& getStatus() const { return m_status; }

    // Historique (Undo / Redo)
    void undo();
    void redo();
    void jumpToUndo(std::size_t idx);
    void jumpToRedo(std::size_t idx);
    void clearHistory() { m_history.clear(); }
    WorkspaceHistoryView historyView() const { return m_history.makeView("Entite"); }

private:
    EntityProfile m_profile;
    std::filesystem::path m_path;
    AudioConnectorWorkspace* m_audio = nullptr;
    ParticleConnectorWorkspace* m_particles = nullptr;
    EntityFilePickCallback m_filePicker;
    std::function<void(const std::filesystem::path&)> m_onOpenCharacter;

    win::AnimClip m_previewClip;
    sf::Texture m_previewTexture;
    bool m_hasPreviewClip = false;
    bool m_hasPreviewTexture = false;
    int m_previewFrame = 0;
    float m_previewTimer = 0.f;
    bool m_playing = true;

    std::array<char, 128> m_nameBuf{};
    std::array<char, 512> m_animProjBuf{};
    std::array<char, 128> m_defaultClipBuf{};
    std::array<char, 512> m_fighterBuf{};
    std::array<char, 64> m_newSoundSlot{"hit"};
    std::array<char, 64> m_newEffectSlot{"spawn"};
    std::array<char, 64> m_newPropKey{"tag"};
    std::array<char, 128> m_newPropVal{""};

    bool m_dirty = false;
    bool m_showGrid = true;
    bool m_snapEnabled = true;
    float m_gridStep = 8.f;
    int m_archetypeIdx = 0;
    sf::Vector2f m_viewCenter{0.f, -32.f};
    float m_viewZoom = 1.f;
    bool m_viewDragging = false;
    int m_selectedCollider = -1;
    bool m_colliderDragging = false;
    sf::Vector2f m_colliderDragOffset{0.f, 0.f};
    float m_topInset = -1.f;
    std::string m_status;

    struct Snapshot {
        EntityProfile profile;
        int selectedCollider = -1;
    };
    LabeledHistory<Snapshot> m_history;
    Snapshot m_dragStartSnapshot;
    bool m_colliderDragMoved = false;

    Snapshot captureSnapshot() const { return {m_profile, m_selectedCollider}; }
    void applySnapshot(const Snapshot& snap);
    void pushHistory(const char* label);

    void applyArchetypeTemplate(int archetypeIdx);
    void updatePreviewNavigation(const sf::FloatRect& canvas, const sf::Vector2u& windowSize);
    void renderColliders(sf::RenderWindow& window) const;
    void renderCollidersUi();
    void syncBuffers();
    void refreshAnimationPreview();
    sf::FloatRect previewBounds(const sf::RenderWindow& window) const;
};

} // namespace win::tools

