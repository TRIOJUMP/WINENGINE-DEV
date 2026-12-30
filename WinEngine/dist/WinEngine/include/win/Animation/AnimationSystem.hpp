// win/Animation/AnimationSystem.hpp
#pragma once

#include <SFML/Graphics.hpp>
#include <SFML/Audio.hpp>
#include <vector>
#include <string>
#include <unordered_map>
#include <functional>
#include <memory>
#include <chrono>
#include <random>
#include <queue>
#include <deque>
#include <unordered_set>
#include <mutex>
#include <atomic>
#include <algorithm>
#include <cmath>
#include <fstream>
#include <sstream>
#include <iomanip>
#include <cstdarg>
#include <nlohmann/json.hpp>
#include <SimpleIni.h>
#include <sol/sol.hpp>
#include "win/Physics/CollisionSystem.hpp"

#ifdef WINENGINE_ENABLE_SPINE
#include <spine/spine.h>
#endif

namespace win {

// Forward declarations
class AnimationSystem;
#ifdef WINENGINE_ENABLE_SPINE
class SpineSkeleton;
#endif
class SpriteSheetCutter;

// =========================================================
// �NUM�RATIONS COMPL�TES
// =========================================================

enum class AnimationType {
    Spritesheet, Frames,
    PopIn, PopOut, Bounce, Elastic,
    ScaleIn, ScaleOut, ScalePulse,
    SlideInLeft, SlideInRight, SlideInTop, SlideInBottom,
    SlideOutLeft, SlideOutRight, SlideOutTop, SlideOutBottom,
    RotateIn, RotateOut, Spin,
    FadeIn, FadeOut,
    Shake, Wobble,
#ifdef WINENGINE_ENABLE_SPINE
    Spine,
#endif
    Procedural,
    Custom
};

enum class AnimationDirection { Forward, Backward, PingPong };
enum class AnimationTransitionType { CrossFade, Cut, Blend, Additive, Override, Smooth };
enum class AnimationEventType { Start, Complete, Loop, Frame, Sound, Effect, Callback, Custom };
enum class BlendMode { Normal, Additive, Multiply, Screen, Overlay };
enum class IKMode { CCD, FABRIK, TwoBone, FullBody };
enum class AnimationQuality {
    Low,    // IK réduit (0.4x itérations), sans squash/stretch ni effets shake/tint
    Medium, // IK 0.7x itérations, squash/stretch + effets actifs
    High,   // Qualité standard 1.0x
    Ultra   // IK haute précision 1.5x itérations
};

// =========================================================
// SQUASH & STRETCH
// =========================================================

struct SquashStretchConfig {
    bool enabled = false;
    float squashFactor = 0.7f;
    float stretchFactor = 1.3f;
    float speed = 12.f;
    float bounceBack = 0.8f;
    bool autoDetectImpact = true;
    float impactThreshold = 5.f;
    bool preserveVolume = true;

    nlohmann::json toJson() const;
    void fromJson(const nlohmann::json& j);
    void toIni(CSimpleIniA& ini, const std::string& section) const;
    void fromIni(CSimpleIniA& ini, const std::string& section);
};

struct SquashStretchState {
    float currentScaleX = 1.f;
    float currentScaleY = 1.f;
    float targetScaleX = 1.f;
    float targetScaleY = 1.f;
    float velocity = 0.f;
    sf::Vector2f lastPosition;
    float lastVelocity = 0.f;
    // Echelle de base du sprite (celle de l'utilisateur) et derniere echelle ecrite : le squash/stretch
    // se MULTIPLIE a l'echelle de l'utilisateur au lieu de l'ecraser (flip, zoom...).
    sf::Vector2f baseScale = {1.f, 1.f};
    sf::Vector2f lastWritten = {1.f, 1.f};
    bool hasBase = false;
};

// =========================================================
// INVERSE KINEMATICS 2D
// =========================================================

struct IKBone2D {
    std::string name;
    sf::Vector2f position;
    float length = 20.f;
    float angle = 0.f;
    float minAngle = -180.f;
    float maxAngle = 180.f;
    float weight = 1.f;
    IKBone2D* parent = nullptr;
    std::vector<IKBone2D*> children;

    sf::Vector2f getEndPosition() const;
    void setAngle(float newAngle);
    void rotate(float delta);

    nlohmann::json toJson() const;
    void fromJson(const nlohmann::json& j);
};

struct IKChain2D {
    std::string name;
    std::vector<IKBone2D*> bones;
    sf::Vector2f target;
    sf::Vector2f poleVector = {0.f, -1.f};   // direction vers laquelle le coude/genou se plie (TwoBone)
    int iterations = 10;
    float tolerance = 0.01f;
    bool enabled = true;
    bool useFABRIK = true;
    float stiffness = 0.5f;

    IKMode mode = IKMode::FABRIK;

    bool enableAngleConstraints = true;
    bool relativeAngleConstraints = true;   // min/maxAngle relatifs à l'os parent (false = ancien comportement)
    bool enableStretch = false;
    float maxStretch = 1.2f;

    void solveCCD();
    void solveFABRIK();
    void solveTwoBone();
    void solveFullBody();
    void solve();
    void setBoneAngle(IKBone2D* bone, float degrees) const;   // respecte enableAngleConstraints

    nlohmann::json toJson() const;
    void fromJson(const nlohmann::json& j);
    void toIni(CSimpleIniA& ini, const std::string& section) const;
    void fromIni(CSimpleIniA& ini, const std::string& section);
};

// =========================================================
// TRANSITION D'ANIMATION
// =========================================================

struct AnimationTransition {
    std::string fromAnimation;
    std::string toAnimation;
    AnimationTransitionType type = AnimationTransitionType::CrossFade;
    float duration = 0.2f;
    float delay = 0.f;
    std::string condition;   // machine d'etat : "finished", "param>0.5", "param", "!param", "trigger"... (vide = animation terminee)
    std::function<float(float)> easing = nullptr;
    std::function<void()> onStart;
    std::function<void()> onComplete;

    nlohmann::json toJson() const;
    void fromJson(const nlohmann::json& j);
    void toIni(CSimpleIniA& ini, const std::string& section) const;
    void fromIni(CSimpleIniA& ini, const std::string& section);
};

// =========================================================
// BLENDING CURVES
// =========================================================

struct BlendCurve {
    enum class CurveType { Linear, EaseIn, EaseOut, EaseInOut, Custom };
    CurveType type = CurveType::Linear;
    std::vector<sf::Vector2f> controlPoints;
    std::function<float(float)> customFunc;

    float evaluate(float t) const;
    nlohmann::json toJson() const;
    void fromJson(const nlohmann::json& j);
};

// =========================================================
// ANIMATION LAYER
// =========================================================

struct AnimationLayer {
    std::string name;
    int weight = 100;
    float currentWeight = 100.f;
    float targetWeight = 100.f;
    float blendSpeed = 5.f;
    bool additive = false;
    bool enabled = true;
    BlendMode blendMode = BlendMode::Normal;
    std::vector<std::string> masks;
    std::string currentAnimation;
    float timeScale = 1.f;
    float timeOffset = 0.f;

    nlohmann::json toJson() const;
    void fromJson(const nlohmann::json& j);
};

// =========================================================
// FRAME EVENT
// =========================================================

struct FrameEvent {
    int frameIndex = 0;
    std::string eventName;
    std::string soundId;
    float soundVolume = 1.f;
    std::string effectId;
    std::function<void()> callback;
    bool once = true;
    bool triggered = false;
    float delay = 0.f;

    nlohmann::json toJson() const;
    void fromJson(const nlohmann::json& j);
};

// =========================================================
// ANIMATION MARKER
// =========================================================

struct AnimationMarker {
    std::string name;
    float time = 0.f;
    int frame = 0;
    std::string event;
    nlohmann::json data;

    nlohmann::json toJson() const;
    void fromJson(const nlohmann::json& j);
};

// =========================================================
// SPRITESHEET CUTTER CONFIG & FRAME
// =========================================================

struct SpriteSheetCutterConfig {
    int frameWidth = 0;
    int frameHeight = 0;
    int rows = 0;
    int cols = 0;
    int margin = 0;
    int padding = 0;
    int offsetX = 0;
    int offsetY = 0;

    bool autoDetectByColor = false;
    sf::Color cutColor = sf::Color::Magenta;
    int tolerance = 10;

    bool autoDetectByAlpha = true;
    uint8_t alphaThreshold = 10;

    bool removeEmptyFrames = true;
    bool sortByPosition = true;
    int minFrameSize = 4;

    enum class CutMode { Grid, RowByRow, ColumnByColumn, Free, ConnectedComponents };
    CutMode mode = CutMode::Grid;

    bool generateMetadata = true;
    std::string metadataFile = "";

    nlohmann::json toJson() const;
    void fromJson(const nlohmann::json& j);
    void toIni(CSimpleIniA& ini, const std::string& section) const;
    void fromIni(CSimpleIniA& ini, const std::string& section);
};

struct SpriteFrame {
    sf::IntRect rect;
    std::string name;
    int index = 0;
    int row = 0;
    int col = 0;
    bool trimmed = false;
    sf::IntRect sourceSize;
    sf::Vector2f pivot = {0.5f, 0.5f};
    float duration = 0.f;

    nlohmann::json toJson() const;
    void fromJson(const nlohmann::json& j);
};

struct AnimationFrameCollider {
    std::string name;
    std::string semantic;
    Physics::CollisionShapeData shape;
};

// =========================================================
// SPRITE SHEET CUTTER
// =========================================================

class SpriteSheetCutter {
private:
    sf::Texture m_texture;
    std::vector<SpriteFrame> m_frames;
    SpriteSheetCutterConfig m_config;

    std::vector<sf::IntRect> detectGrid();
    std::vector<sf::IntRect> detectRowByRow();
    std::vector<sf::IntRect> detectColumnByColumn();
    std::vector<sf::IntRect> detectFree();
    std::vector<sf::IntRect> detectByColor();
    std::vector<sf::IntRect> detectByAlpha();
    std::vector<sf::IntRect> detectConnectedComponents();
    sf::IntRect findFrameBounds(int startX, int startY, std::vector<std::vector<bool>>& visited);
    sf::IntRect findFrameBounds(const sf::Image& image, int startX, int startY, std::vector<std::vector<bool>>& visited);
    bool isPixelSolid(const sf::Image& image, int x, int y);
    bool isPixelCutColor(const sf::Image& image, int x, int y);

public:
    SpriteSheetCutter() = default;

    bool loadFromFile(const std::string& filePath);
    bool loadFromTexture(const sf::Texture& texture);
    void setConfig(const SpriteSheetCutterConfig& config);
    const SpriteSheetCutterConfig& getConfig() const;
    const sf::Texture& getTexture() const { return m_texture; }

    void cut();
    const std::vector<SpriteFrame>& getFrames() const { return m_frames; }
    std::vector<sf::IntRect> getFrameRects() const;
    int getFrameCount() const { return (int)m_frames.size(); }

    void exportToJson(const std::string& filePath);
    bool importFromJson(const std::string& filePath);

    void generateAnimation(AnimationSystem& animSystem, const std::string& animName, float fps);
};


// =========================================================
// STRUCTURE ANIMATION COMPL�TE
// =========================================================

struct Animation {
    std::string name;
    std::vector<std::string> tags;
    AnimationType type = AnimationType::Spritesheet;

    std::shared_ptr<sf::Texture> texture; // Added for spritesheet automatic management

    int frameWidth = 0;
    int frameHeight = 0;
    int row = 0;
    sf::IntRect textureRect;

    SpriteSheetCutterConfig cutterConfig;
    std::vector<SpriteFrame> cutFrames;
    bool useAutoCut = false;

    std::vector<std::shared_ptr<sf::Texture>> frames; // Using smart pointers to prevent memory leaks
    std::vector<std::string> frameTextureIds;
    std::vector<float> customFrameTimes;
    std::vector<std::vector<AnimationFrameCollider>> frameColliders;

    std::string texturePath;                 // chemin de la texture (spritesheet) : permet la serialisation
    std::vector<sf::IntRect> frameRects;     // spritesheet decoupee : une seule texture + un rectangle par frame
    bool tintApplied = false;                // interne : la teinte a ete appliquee au sprite
    unsigned instanceId = 0;                 // interne : identifie une instance jouee
    std::function<void()> onceCallback;      // interne : callback de playOnce()/file d'attente (une seule fois)

    int frameCount = 0;
    float frameTime = 0.f;
    float elapsed = 0.f;
    int currentFrame = 0;

    bool repeat = true;
    AnimationDirection direction = AnimationDirection::Forward;
    int pingPongDir = 1;
    float speed = 1.f;
    float timeScale = 1.f;

    bool playing = true;
    bool paused = false;
    bool finished = false;

    std::function<void()> onStart;
    std::function<void()> onComplete;
    std::function<void(int)> onFrameChange;
    std::function<void(int)> onLoop;
    std::function<void(const AnimationMarker&)> onMarker;

    std::vector<FrameEvent> frameEvents;
    std::unordered_map<std::string, std::function<void()>> customEvents;
    std::vector<AnimationMarker> markers;

    std::vector<AnimationTransition> transitions;
    float blendWeight = 1.f;
    float blendTarget = 1.f;
    BlendCurve blendCurve;

    SquashStretchConfig squashStretch;

    std::string soundId;
    float soundVolume = 1.f;
    int soundFrame = 0;
    bool loopSound = false;

    sf::Color tintColor = sf::Color::White;
    sf::Vector2f shakeIntensity = {0.f, 0.f};
    int shakeFrames = 0;
    int currentShakeFrame = 0;
    sf::Vector2f lastShakeOffset = {0.f, 0.f}; // Fix for additive drift
    bool enableGlow = false;
    float glowIntensity = 0.5f;

    std::vector<std::pair<int, std::string>> particleEvents;

    bool procedural = false;
    std::function<void(float, float, sf::Sprite&)> proceduralFunc;

    int loopCount = 0;
    float totalTime = 0.f;
    float duration = 0.f;
    std::vector<std::pair<float, std::function<void()>>> delayedActions;   // événements avec delay

    void reset();
    float getCurrentFrameTime() const;
    float getProgress() const;
    int getFrameAtTime(float time) const;
    float getTotalDuration() const;   // duree d'un cycle complet (vitesse 1)

    nlohmann::json toJson() const;
    void fromJson(const nlohmann::json& j);
    void toIni(CSimpleIniA& ini, const std::string& section) const;
    void fromIni(CSimpleIniA& ini, const std::string& section);
};

// =========================================================
// ANIMATION STATE MACHINE
// =========================================================

struct AnimationStateMachine {
    std::string name;
    std::string initialState;
    std::unordered_map<std::string, std::vector<AnimationTransition>> transitions;
    std::unordered_map<std::string, std::string> stateAnimations;
    std::string currentState;
    std::string previousState;
    std::string target = "default";                    // cible animee par cette machine
    std::unordered_map<std::string, float> params;      // parametres (bool = 0/1)
    std::unordered_set<std::string> triggers;           // declencheurs consommes par une transition

    void setParam(const std::string& name, float value) { params[name] = value; }
    float getParam(const std::string& name) const { auto it = params.find(name); return it != params.end() ? it->second : 0.f; }
    void setTrigger(const std::string& name) { triggers.insert(name); }
    bool evaluateCondition(const std::string& condition, AnimationSystem& animSystem, bool consume);

    void addState(const std::string& state, const std::string& animation);
    void addTransition(const std::string& from, const std::string& to,
                       const std::string& condition, float duration = 0.2f);
    void update(float dt, AnimationSystem& animSystem);
    void setState(const std::string& state);

    nlohmann::json toJson() const;
    void fromJson(const nlohmann::json& j);
};

// =========================================================
// QUEUED ANIMATION
// =========================================================

struct QueuedAnimation {
    std::string name;
    bool loop = false;
    float blendTime = 0.f;
    std::function<void()> onComplete;
    int priority = 0;
};


#ifdef WINENGINE_ENABLE_SPINE
// =========================================================
// SPINE INTEGRATION
// =========================================================

class SpineTextureLoader : public spine::TextureLoader {
private:
    std::unordered_map<std::string, std::unique_ptr<sf::Texture>> m_textures;
    std::function<sf::Texture*(const std::string&)> m_customLoader;

public:
    SpineTextureLoader() = default;
    void setCustomLoader(std::function<sf::Texture*(const std::string&)> loader);
    void load(spine::AtlasPage& page, const spine::String& path) override;
    void unload(void* texture) override;
};

struct SpineSkinSlot {
    std::string slotName;
    std::string attachmentName;
    sf::Vector2f offset;
    float rotation = 0.f;
    sf::Vector2f scale = {1.f, 1.f};
};

class SpineSkeleton {
private:
    std::unique_ptr<spine::Skeleton> m_skeleton;
    std::unique_ptr<spine::AnimationState> m_animationState;
    std::unique_ptr<spine::SkeletonRenderer> m_renderer;
    std::unique_ptr<spine::Atlas> m_atlas;
    std::unique_ptr<SpineTextureLoader> m_textureLoader;

    sf::VertexArray m_vertexArray;
    sf::RenderStates m_renderStates;

    sf::Vector2f m_position = {0.f, 0.f};
    sf::Vector2f m_scale = {1.f, 1.f};
    float m_rotation = 0.f;
    bool m_flipX = false;
    bool m_flipY = false;
    bool m_debug = false;

    std::string m_currentAnimation;
    std::unordered_map<std::string, float> m_mixDurations;
    std::unordered_map<std::string, SpineSkinSlot> m_customAttachments;

    std::function<void(const std::string&)> m_onStart;
    std::function<void(const std::string&)> m_onComplete;
    std::function<void(const std::string&, const std::string&)> m_onEvent;
    std::function<void(const std::string&, const std::string&)> m_onTrackEnd;
    std::function<void(const std::string&, int)> m_onDrawOrderChanged;

    void updateVertexArray();

public:
    SpineSkeleton();
    ~SpineSkeleton();

    bool load(const std::string& atlasPath, const std::string& skeletonPath);
    bool loadFromMemory(const std::string& atlasData, const std::string& skeletonData);
    void unload();
    bool isLoaded() const;

    void setPosition(float x, float y) { m_position = {x, y}; }
    void setPosition(const sf::Vector2f& pos) { m_position = pos; }
    void setScale(float x, float y) { m_scale = {x, y}; }
    void setRotation(float angle) { m_rotation = angle; }
    void setFlip(bool flipX, bool flipY) { m_flipX = flipX; m_flipY = flipY; }
    void setDebug(bool debug) { m_debug = debug; }

    sf::Vector2f getPosition() const { return m_position; }
    sf::Vector2f getScale() const { return m_scale; }
    float getRotation() const { return m_rotation; }

    void setAnimation(int track, const std::string& name, bool loop, float delay = 0.f);
    void addAnimation(int track, const std::string& name, bool loop, float delay);
    void setEmptyAnimation(int track, float mixDuration);
    void setSkin(const std::string& skinName);
    void setAttachment(const std::string& slotName, const std::string& attachmentName);
    void setCustomAttachment(const std::string& slotName, const std::string& attachmentName,
                            const sf::Vector2f& offset = {0,0}, float rotation = 0.f);
    void setMix(const std::string& from, const std::string& to, float duration);

    void setTimeScale(float scale);
    float getTimeScale() const;
    void setTrackTime(int track, float time);
    float getTrackTime(int track) const;

    std::string getCurrentAnimation(int track = 0) const;
    bool isAnimationComplete(int track = 0) const;
    float getAnimationProgress(int track = 0) const;

    spine::Bone* findBone(const std::string& name);
    spine::Slot* findSlot(const std::string& name);
    sf::Vector2f getBoneWorldPosition(const std::string& boneName);
    float getBoneWorldRotation(const std::string& boneName);

    spine::Skeleton* getSkeleton() { return m_skeleton.get(); }
    spine::AnimationState* getAnimationState() { return m_animationState.get(); }

    void update(float dt);
    void render(sf::RenderWindow& window);

    void setOnStart(std::function<void(const std::string&)> cb) { m_onStart = cb; }
    void setOnComplete(std::function<void(const std::string&)> cb) { m_onComplete = cb; }
    void setOnEvent(std::function<void(const std::string&, const std::string&)> cb) { m_onEvent = cb; }
    void setOnTrackEnd(std::function<void(const std::string&, const std::string&)> cb) { m_onTrackEnd = cb; }

    nlohmann::json toJson() const;
    void fromJson(const nlohmann::json& j);
};
#endif

// =========================================================
// ANIMATION SYSTEM COMPLET (MULTI-ENTIT� SUPPORT�)
// =========================================================

class AnimationSystem {
private:
    std::unordered_map<std::string, Animation> m_animations; // Templates

    // Multi-entity mapping : target -> running animation state
    std::unordered_map<std::string, Animation> m_activeAnimations;

    std::unordered_map<std::string, SquashStretchState> m_squashStretchStates; // mapped by target

    std::unordered_map<std::string, IKChain2D> m_ikChains;
    std::unordered_map<std::string, std::vector<std::unique_ptr<IKBone2D>>> m_ikBonesStorage;

    std::unordered_map<std::string, AnimationLayer> m_layers;
    std::vector<std::string> m_layerOrder;
    std::unordered_map<std::string, std::string> m_layerAnimations;
    std::unordered_map<std::string, float> m_layerTimers;
    std::unordered_map<std::string, Animation> m_layerInstances;   // une instance par calque (le modele n'est jamais modifie)

    std::unordered_map<std::string, AnimationTransition> m_transitions;

    // Transitions keyed by target
    std::unordered_map<std::string, float> m_transitionTimers;
    std::unordered_map<std::string, std::string> m_transitionTargets;
    std::unordered_map<std::string, float> m_transitionProgress;
    std::unordered_map<std::string, Animation> m_transitionInstances;
    std::unordered_map<std::string, QueuedAnimation> m_transitionQueued;   // reglages d'une animation de file lancee via transition

    // Queues keyed by target
    std::unordered_map<std::string, std::deque<QueuedAnimation>> m_animationQueues;
    std::unordered_map<std::string, bool> m_queueProcessing;

    std::unordered_map<std::string, AnimationStateMachine> m_stateMachines;
    std::string m_activeStateMachine;

    std::unordered_map<std::string, std::unique_ptr<SpriteSheetCutter>> m_cutters;

#ifdef WINENGINE_ENABLE_SPINE
    std::unordered_map<std::string, std::unique_ptr<SpineSkeleton>> m_spineSkeletons;
    std::string m_activeSpine;
#endif

    float m_globalTime = 0.f;
    float m_globalSpeed = 1.f;
    float m_deltaTime = 0.f;

    // Options de qualité & performance
    AnimationQuality m_quality = AnimationQuality::High;
    float m_resolutionScale = 1.0f;
    float m_ikIterationsMultiplier = 1.0f;
    bool  m_squashStretchEnabled = true;
    bool  m_effectsEnabled = true;

    // Cache de textures (un chemin = une seule texture partagee)
    std::unordered_map<std::string, std::shared_ptr<sf::Texture>> m_textureCache;
    std::function<sf::Texture*(const std::string&)> m_textureProvider;   // pour addFramesWithIds

    // Callbacks d'evenements d'image (son / effet / particule / personnalise)
    std::function<void(const std::string&, float)> m_onSoundEvent;
    std::function<void(const std::string&)> m_onEffectEvent;
    std::function<void(const std::string&)> m_onParticleEvent;
    std::function<void(const std::string&, const std::string&)> m_onCustomEvent;

    // Les callbacks peuvent appeler stop()/removeAnimation()/clear() pendant update() : ces appels sont differes
    int m_updateDepth = 0;
    unsigned m_nextInstanceId = 0;

    struct UpdateScope {
        AnimationSystem& s;
        explicit UpdateScope(AnimationSystem& x) : s(x) { ++s.m_updateDepth; }
        ~UpdateScope() { if (--s.m_updateDepth == 0) s.executePending(); }
    };

    mutable std::mutex m_mutex;
    std::atomic<bool> m_isUpdating{false};
    std::vector<std::function<void()>> m_pendingOperations;

    std::function<void(const std::string&)> m_onAnimationStart;
    std::function<void(const std::string&)> m_onAnimationComplete;
    std::function<void(const std::string&, int)> m_onFrameChange;
#ifdef WINENGINE_ENABLE_SPINE
    std::function<void(const std::string&, const std::string&)> m_onSpineEvent;
#endif
    std::function<void(const std::string&, const AnimationMarker&)> m_onMarker;

    void updateAnimation(Animation& anim, float dt, const std::string& target);
    void updateTransitions(float dt);
    void updateLayers(float dt);
    void processFrameEvents(Animation& anim, int oldFrame, int newFrame);
    void processMarkers(Animation& anim, float oldTime, float newTime);
    void applyShake(Animation& anim, sf::Sprite& sprite);
    void applyTint(Animation& anim, sf::Sprite& sprite);
    void processQueue(const std::string& target);
    void executePending();
    void runOrDefer(std::function<void()> op);
    void stopNow(const std::string& target);
    void updateTransitionFor(const std::string& target, float dt);
    void clearTransitionState(const std::string& target);
    void applyFrame(Animation& anim, sf::Sprite& sprite);
    std::shared_ptr<sf::Texture> loadTextureCached(const std::string& path);

public:
    AnimationSystem();
    ~AnimationSystem();

    // SpriteSheet Cutter
    SpriteSheetCutter& createCutter(const std::string& name, const std::string& imagePath);
    SpriteSheetCutter* getCutter(const std::string& name);
    bool cutSpriteSheet(const std::string& cutterName, const SpriteSheetCutterConfig& config = {});
    bool loadSpriteSheetFrames(const std::string& cutterName, const std::string& jsonPath);
    void addAnimationFromCutter(const std::string& animName, const std::string& cutterName, int startFrame = -1, int endFrame = -1, float fps = 12.f);
    void addAnimationFromCutterWithConfig(const std::string& animName, const std::string& cutterName, const SpriteSheetCutterConfig& config, float fps = 12.f);

    // Ajout d'animations
    void addSpritesheet(const std::string& name, int frameWidth, int frameHeight, int frameCount, float fps, int row = 0, bool repeat = true, AnimationDirection direction = AnimationDirection::Forward); // Legacy
    void addSpritesheet(const std::string& name, const std::string& texturePath, int frameWidth, int frameHeight, int frameCount, float fps, int row = 0, bool repeat = true, AnimationDirection direction = AnimationDirection::Forward); // Corrig�e

    void addSpritesheetAuto(const std::string& name, const std::string& texturePath, const SpriteSheetCutterConfig& config, float fps = 12.f);

    void addFrames(const std::string& name, std::vector<sf::Texture*> frames, float fps, bool repeat = true, AnimationDirection direction = AnimationDirection::Forward); // Legacy safe (no leak)
    void addFrames(const std::string& name, std::vector<std::shared_ptr<sf::Texture>> frames, float fps, bool repeat = true, AnimationDirection direction = AnimationDirection::Forward);

    void addFramesWithIds(const std::string& name, const std::vector<std::string>& textureIds, float fps, bool repeat = true, AnimationDirection direction = AnimationDirection::Forward);
    void addFramesWithTimes(const std::string& name, std::vector<sf::Texture*> frames, std::vector<float> frameTimes, bool repeat = true, AnimationDirection direction = AnimationDirection::Forward);
    void addProceduralAnimation(const std::string& name, int frameCount, float duration, std::function<void(float, float, sf::Sprite&)> func, bool repeat = true);
    void addAnimation(const Animation& anim);
    void removeAnimation(const std::string& name);
    bool hasAnimation(const std::string& name) const;
    Animation& getAnimation(const std::string& name);

    // Squash & Stretch (Multi-target)
    void enableSquashStretch(const std::string& animName, const SquashStretchConfig& config = {});
    void disableSquashStretch(const std::string& animName);
    void applySquashStretch(sf::Sprite& sprite, float velocity = 0.f, const std::string& target = "default");
    void applyImpact(sf::Sprite& sprite, float force = 1.f, const std::string& target = "default");
    void updateSquashStretch(float dt);

    // Inverse Kinematics
    IKChain2D& createIKChain(const std::string& name, const sf::Vector2f& start, float boneLength, int boneCount);
    void addIKBone(const std::string& chainName, float length, float minAngle = -180.f, float maxAngle = 180.f);
    void setIKTarget(const std::string& chainName, const sf::Vector2f& target);
    void setIKPoleVector(const std::string& chainName, const sf::Vector2f& pole);
    void setIKEnabled(const std::string& chainName, bool enabled);
    void setIKMode(const std::string& chainName, IKMode mode);
    void updateIK(const std::string& chainName);
    void updateAllIK(float dt);
    IKChain2D* getIKChain(const std::string& name);

    // Layers
    void addLayer(const std::string& name, int weight = 100, bool additive = false);
    void removeLayer(const std::string& name);
    void setLayerWeight(const std::string& name, int weight);
    void setLayerBlendSpeed(const std::string& name, float speed);
    void setLayerEnabled(const std::string& name, bool enabled);
    void setLayerBlendMode(const std::string& name, BlendMode mode);
    void playOnLayer(const std::string& layerName, const std::string& animName, bool loop = true);
    void setLayerMask(const std::string& layerName, const std::vector<std::string>& boneNames);
    AnimationLayer* getLayer(const std::string& name);

    // Transitions
    void addTransition(const std::string& fromAnim, const std::string& toAnim, AnimationTransitionType type = AnimationTransitionType::CrossFade, float duration = 0.2f);
    void addTransitionWithEasing(const std::string& fromAnim, const std::string& toAnim, float duration, std::function<float(float)> easing);
    void addTransition(const AnimationTransition& transition);
    void removeTransition(const std::string& fromAnim, const std::string& toAnim);
    void playWithTransition(const std::string& name, float blendTime = 0.2f, const std::string& target = "default");
    void setTransitionCallback(const std::string& fromAnim, const std::string& toAnim, std::function<void()> onStart, std::function<void()> onComplete);

    // File d'attente
    void queueAnimation(const std::string& name, bool loop = false, float blendTime = 0.f, std::function<void()> onComplete = nullptr, int priority = 0, const std::string& target = "default");
    void queueAnimations(const std::vector<QueuedAnimation>& animations, const std::string& target = "default");
    void clearQueue(const std::string& target = "default");
    void skipToNextInQueue(const std::string& target = "default");
    bool isQueueEmpty(const std::string& target = "default") const;

    // Machine d'�tat
    void addStateMachine(const std::string& name, const AnimationStateMachine& sm);
    void setActiveStateMachine(const std::string& name);
    void setStateMachineState(const std::string& state);
    std::string getStateMachineState() const;
    void updateStateMachine(float dt);

    // �v�nements
    void addFrameEvent(const std::string& animName, int frameIndex, std::function<void()> callback, bool once = true, float delay = 0.f);
    void addSoundEvent(const std::string& animName, int frameIndex, const std::string& soundId, float volume = 1.f, float delay = 0.f);
    void addEffectEvent(const std::string& animName, int frameIndex, const std::string& effectId, float delay = 0.f);
    void addParticleEvent(const std::string& animName, int frameIndex, const std::string& particleId);
    void addCustomEvent(const std::string& animName, int frameIndex, const std::string& eventName, float delay = 0.f);
    void addMarker(const std::string& animName, const std::string& markerName, float time);
    void clearFrameEvents(const std::string& animName);

    void setOnStart(const std::string& name, std::function<void()> callback);
    void setOnComplete(const std::string& name, std::function<void()> callback);
    void setOnLoop(const std::string& name, std::function<void(int)> callback);
    void setOnFrameChange(const std::string& name, std::function<void(int)> callback);
    void setOnMarker(const std::string& name, std::function<void(const AnimationMarker&)> callback);

    // Contr�le (Support Multi-target ajout� pour casser l'architecture mono-entit�)
    void play(const std::string& name, const std::string& target = "default");
    void playLoop(const std::string& name, const std::string& target = "default");
    void playOnce(const std::string& name, std::function<void()> onComplete = nullptr, const std::string& target = "default");
    void stop(const std::string& target = "default");
    void pause(const std::string& target = "default");
    void resume(const std::string& target = "default");
    void restart(const std::string& target = "default");
    void setFrame(int frame, const std::string& target = "default");
    int getCurrentFrame(const std::string& target = "default") const;
    void setSpeed(const std::string& name, float speed);
    float getSpeed(const std::string& name) const;
    void setDirection(const std::string& name, AnimationDirection direction);
    AnimationDirection getDirection(const std::string& name) const;
    void setGlobalSpeed(float speed);
    float getGlobalSpeed() const;
    void setTimeScale(float scale);
    float getTimeScale() const;

    void setTint(const std::string& name, const sf::Color& color);
    void setShake(const std::string& name, const sf::Vector2f& intensity, int frames);
    void setGlow(const std::string& name, bool enable, float intensity = 0.5f);

#ifdef WINENGINE_ENABLE_SPINE
    // Spine
    bool loadSpine(const std::string& name, const std::string& atlasPath, const std::string& skeletonPath);
    bool loadSpineFromMemory(const std::string& name, const std::string& atlasData, const std::string& skeletonData);
    void unloadSpine(const std::string& name);
    bool hasSpine(const std::string& name) const;
    SpineSkeleton& getSpine(const std::string& name);
    void setActiveSpine(const std::string& name);
    SpineSkeleton* getActiveSpine();

    void playSpineAnimation(const std::string& animName, bool loop = true, int track = 0);
    void addSpineAnimation(const std::string& animName, bool loop = true, float delay = 0.f, int track = 0);
    void setSpineSkin(const std::string& skinName);
    void setSpineAttachment(const std::string& slotName, const std::string& attachmentName);
    void setSpineMix(const std::string& from, const std::string& to, float duration);
    void setSpineTimeScale(float scale);
    void setSpinePosition(const sf::Vector2f& pos);
    void setSpineScale(const sf::Vector2f& scale);
    void setSpineRotation(float angle);
    void setSpineFlip(bool flipX, bool flipY);
#endif

    // Options de qualité & performance
    void setQuality(AnimationQuality quality);
    AnimationQuality getQuality() const { return m_quality; }
    void setResolutionScale(float scale);
    float getResolutionScale() const { return m_resolutionScale; }
    void setSquashStretchEnabled(bool enabled) { m_squashStretchEnabled = enabled; }
    bool isSquashStretchEnabled() const { return m_squashStretchEnabled; }
    void setEffectsEnabled(bool enabled) { m_effectsEnabled = enabled; }
    bool isEffectsEnabled() const { return m_effectsEnabled; }
    void setIKIterationsMultiplier(float mult);
    float getIKIterationsMultiplier() const { return m_ikIterationsMultiplier; }

    // Update & Render (Multi-target)
    void update(float dt);
    void update(float dt, sf::Sprite& sprite, const std::string& target = "default");
    void applyToSprite(sf::Sprite& sprite, const std::string& target = "default");
    void updateLayered(float dt, sf::Sprite& sprite);
    void render(sf::RenderWindow& window);
#ifdef WINENGINE_ENABLE_SPINE
    void renderSpine(sf::RenderWindow& window);
#endif

    // �tat
    const std::string& getCurrent(const std::string& target = "default") const;
    bool isPlaying(const std::string& target = "default") const;
    bool isPaused(const std::string& target = "default") const;
    bool isFinished(const std::string& target = "default") const;
    float getProgress(const std::string& target = "default") const;
    float getRemainingTime(const std::string& target = "default") const;
    int getLoopCount(const std::string& target = "default") const;
    float getGlobalTime() const { return m_globalTime; }

    // S�rialisation JSON
    nlohmann::json toJson() const;
    bool fromJson(const nlohmann::json& j);
    bool loadFromJsonFile(const std::string& filePath);
    bool saveToJsonFile(const std::string& filePath);
    std::string exportToJsonString() const;
    bool importFromJsonString(const std::string& jsonString);

    // S�rialisation INI
    void toIni(CSimpleIniA& ini, const std::string& section = "Animations") const;
    bool fromIni(CSimpleIniA& ini, const std::string& section = "Animations");
    bool loadFromIniFile(const std::string& filePath);
    bool saveToIniFile(const std::string& filePath);

    // S�rialisation BINAIRE
    bool saveToBinary(const std::string& filePath);
    bool loadFromBinary(const std::string& filePath);

    // Export PACK
    bool exportToPack(const std::string& filePath);
    bool importFromPack(const std::string& filePath);

    // Lua Bindings
    void bindToLua(sol::state& lua);

    // Utilitaires
    void clear();
    void reset();
    void printStats() const;
    std::vector<std::string> getAnimationNames() const;
    void preloadTextures(const std::vector<std::string>& texturePaths);

    void setOnAnimationStart(std::function<void(const std::string&)> cb) { m_onAnimationStart = cb; }
    void setOnAnimationComplete(std::function<void(const std::string&)> cb) { m_onAnimationComplete = cb; }
    void setOnFrameChange(std::function<void(const std::string&, int)> cb) { m_onFrameChange = cb; }
#ifdef WINENGINE_ENABLE_SPINE
    void setOnSpineEvent(std::function<void(const std::string&, const std::string&)> cb) { m_onSpineEvent = cb; }
#endif
    void setOnMarker(std::function<void(const std::string&, const AnimationMarker&)> cb) { m_onMarker = cb; }

    // Evenements d'image : le moteur ne joue pas les sons lui-meme, il previent le jeu
    void setOnSoundEvent(std::function<void(const std::string& soundId, float volume)> cb) { m_onSoundEvent = cb; }
    void setOnEffectEvent(std::function<void(const std::string& effectId)> cb) { m_onEffectEvent = cb; }
    void setOnParticleEvent(std::function<void(const std::string& particleId)> cb) { m_onParticleEvent = cb; }
    void setOnCustomEvent(std::function<void(const std::string& animName, const std::string& eventName)> cb) { m_onCustomEvent = cb; }
    // Pour les animations creees avec addFramesWithIds : id de texture -> texture
    void setTextureProvider(std::function<sf::Texture*(const std::string&)> provider) { m_textureProvider = provider; }

    // Transitions (une seule sprite : le jeu peut s'en servir pour fondre l'ancienne animation)
    void renderBlended(sf::RenderTarget& target, sf::Sprite& sprite, const std::string& animTarget = "default");
    void renderLayers(sf::RenderTarget& target, sf::Sprite& sprite);
    bool isTransitioning(const std::string& target = "default") const;
    float getTransitionProgress(const std::string& target = "default") const;
    float getBlendWeight(const std::string& target = "default") const;

    // Machine d'etat : parametres et declencheurs evalues par les conditions des transitions
    void setStateMachineParam(const std::string& name, float value);
    void setStateMachineBool(const std::string& name, bool value) { setStateMachineParam(name, value ? 1.f : 0.f); }
    void setStateMachineTrigger(const std::string& name);
    float getStateMachineParam(const std::string& name) const;

    bool has(const std::string& name) const {
        return m_animations.find(name) != m_animations.end();
    }
};

} // namespace win