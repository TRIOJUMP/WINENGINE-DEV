// win/Gameplay/DialogueSystem.hpp
#pragma once

#include <SFML/Graphics.hpp>
#include <SFML/Audio.hpp>
#include <nlohmann/json.hpp>
#include <SimpleIni.h>
#include <functional>
#include <unordered_map>
#include <vector>
#include <string>
#include <memory>
#include <queue>
#include <chrono>
#include <random>

namespace win {

// Forward declarations
class AnimationSystem;
class AudioManager;
class TimerManager;
class ResourceManager;
class HUD;
class EntityManager;

namespace Effects {
    class TextEffect;
    enum class TextEffectType;
}

namespace Inventory {
    class Inventory;
}

namespace Quest {
    class QuestManager;
}

namespace Dialogue {

// =========================================================
// Ã‰NUMÃ‰RATIONS
// =========================================================

enum class NodeType {
    Root, Say, Choice, Condition, Action, Goto, Random, End
};

enum class ConditionType {
    None, Variable, Random, And, Or, Not, Timer, Flag, Custom,
    HasItem, HasQuest, QuestCompleted, Level, Gold, Reputation
};

enum class ActionType {
    None, SetVariable, PlaySound, PlayMusic, StopMusic, FadeMusic,
    Wait, SetFlag, ClearFlag, ShowImage, HideImage, ShowPortrait,
    HidePortrait, SetEmotion, PlayAnimation, StopAnimation, Custom,
    GiveItem, RemoveItem, GiveGold, RemoveGold, StartQuest, CompleteQuest,
    Teleport, SpawnEntity,
    AddVariable, SetString
};

enum class Emotion {
    Neutral, Happy, Sad, Angry, Surprised, Scared, Thinking, Laughing, Crying, Blush, Sleepy
};

enum class PortraitType {
    Static, Animated, SpriteSheet, AnimationSystem, None
};

// =========================================================
// STRUCTURES (conservÃ©es)
// =========================================================

struct ImageData {
    std::string textureId;
    sf::Texture* texture = nullptr;
    sf::IntRect textureRect;
    sf::Vector2f position = {0, 0};
    sf::Vector2f size = {0, 0};
    sf::Color color = sf::Color::White;
    float duration = 0.f;
    bool visible = true;
    int zOrder = 0;
    std::string animationId;

    ImageData() : textureRect({0, 0}, {0, 0}) {}

    // MÃ©thodes de confort
    ImageData& withPosition(float x, float y) { position = {x, y}; return *this; }
    ImageData& withSize(float w, float h) { size = {w, h}; return *this; }
    ImageData& withColor(const sf::Color& c) { color = c; return *this; }
    ImageData& withDuration(float sec) { duration = sec; return *this; }
};

struct BackgroundData {
    std::string textureId;
    sf::Texture* texture = nullptr;
    sf::Color color = sf::Color::White;
    bool tile = false;
    sf::Vector2f parallaxSpeed = {0, 0};
    float brightness = 1.f;
};

struct PortraitAnimationData {
    std::string id;
    std::string type;

    std::string spriteSheetId;
    int frameWidth = 0;
    int frameHeight = 0;
    int frameCount = 0;
    float fps = 10.f;
    int row = 0;
    bool loop = true;

    std::vector<std::string> frameTextureIds;

    std::function<void(sf::Sprite&, float)> customUpdate;
};

struct PortraitData {
    std::string id;
    PortraitType type = PortraitType::Static;

    std::string textureId;
    sf::Texture* texture = nullptr;
    sf::IntRect textureRect;

    std::vector<std::string> frameTextureIds;
    std::vector<sf::Texture*> frames;
    float animationSpeed = 0.1f;
    bool loop = true;

    sf::Vector2f position = {100, 400};
    sf::Vector2f size = {150, 150};
    sf::Color color = sf::Color::White;
    bool flipX = false;
    bool flipY = false;

    std::unordered_map<Emotion, std::string> emotionTextureIds;
    std::unordered_map<Emotion, sf::Texture*> emotionTextures;
    Emotion defaultEmotion = Emotion::Neutral;

    std::string defaultAnimationId;
    std::unordered_map<std::string, PortraitAnimationData> animations;

    bool visible = true;
    int zOrder = 0;

    PortraitData() : textureRect({0, 0}, {0, 0}) {}

    // MÃ©thodes de confort
    PortraitData& withPosition(float x, float y) { position = {x, y}; return *this; }
    PortraitData& withSize(float w, float h) { size = {w, h}; return *this; }
    PortraitData& withColor(const sf::Color& c) { color = c; return *this; }
    PortraitData& withFlip(bool x, bool y) { flipX = x; flipY = y; return *this; }
    PortraitData& withEmotionTexture(Emotion e, const std::string& texId) { emotionTextureIds[e] = texId; return *this; }
};

enum class CompareOp { GreaterEqual, Greater, Equal, NotEqual, Less, LessEqual };   // défaut = ancien comportement

struct Condition {
    ConditionType type = ConditionType::None;
    std::string target;
    int intValue = 0;
    float floatValue = 0.f;
    std::vector<Condition> children;
    CompareOp op = CompareOp::GreaterEqual;
    std::string strValue;   // Variable : si non vide, compare la variable texte
    std::function<bool()> customCheck;

    bool evaluate() const;
};

struct Action {
    ActionType type = ActionType::None;
    std::string target;
    int intValue = 1;
    float floatValue = 0.f;
    float delay = 0.f;
    sf::Vector2f position;
    std::string strValue;   // SetString
    std::function<void()> customAction;

    void execute() const;
};

struct DialogueChoice {
    std::string text;
    std::string nextNodeId;
    Condition condition;
    Action onSelect;
    ImageData icon;
    sf::Color textColor = sf::Color::White;
    bool enabled = true;
    bool visible = true;
};

struct DialogueNode {
    std::string id;
    NodeType type = NodeType::Say;
    std::string speaker;
    std::string text;
    Emotion emotion = Emotion::Neutral;
    std::vector<DialogueChoice> choices;
    std::vector<std::string> nextNodes;

    Condition condition;
    Action onEnter;
    Action onExit;

    float textDelay = 0.05f;
    float autoAdvance = 0.f;
    std::string typeSound;
    std::string backgroundMusic;
    std::string backgroundImage;

    std::vector<ImageData> images;
    std::string portraitId;
    std::string portraitAnimationId;

    int textEffectType = 0;
    float textEffectSpeed = 1.f;

    nlohmann::json toJson() const;
    static DialogueNode fromJson(const nlohmann::json& j);
    void toIni(CSimpleIniA& ini, const std::string& section) const;
    static DialogueNode fromIni(CSimpleIniA& ini, const std::string& section);

    // MÃ©thodes de confort
    DialogueNode& withSpeaker(const std::string& s) { speaker = s; return *this; }
    DialogueNode& withText(const std::string& t) { text = t; return *this; }
    DialogueNode& withEmotion(Emotion e) { emotion = e; return *this; }
    DialogueNode& withNext(const std::string& nextId) { nextNodes.push_back(nextId); return *this; }
    DialogueNode& withTextDelay(float delay) { textDelay = delay; return *this; }
    DialogueNode& withAutoAdvance(float sec) { autoAdvance = sec; return *this; }
    DialogueNode& withTypeSound(const std::string& sound) { typeSound = sound; return *this; }
    DialogueNode& withBackgroundMusic(const std::string& music) { backgroundMusic = music; return *this; }
    DialogueNode& withPortrait(const std::string& pid) { portraitId = pid; return *this; }
    DialogueNode& withPortraitAnimation(const std::string& animId) { portraitAnimationId = animId; return *this; }
    DialogueNode& withTextEffect(int type, float speed = 1.f) { textEffectType = type; textEffectSpeed = speed; return *this; }
    DialogueNode& addImage(const ImageData& img) { images.push_back(img); return *this; }
    DialogueNode& addChoice(const DialogueChoice& choice) { choices.push_back(choice); return *this; }
    DialogueNode& addChoice(const std::string& choiceText, const std::string& nextNodeId);
};

struct DialogueStyle {
    sf::Color backgroundColor = sf::Color(0, 0, 0, 220);
    sf::Color borderColor = sf::Color::White;
    sf::Color speakerColor = sf::Color::Cyan;
    sf::Color textColor = sf::Color::White;
    sf::Color choiceColor = sf::Color(220, 220, 220);
    sf::Color choiceHoverColor = sf::Color::Yellow;
    sf::Color choiceSelectedColor = sf::Color::Green;

    float borderThickness = 2.f;
    float cornerRadius = 10.f;
    sf::Vector2f size = {800, 200};
    sf::Vector2f boxPosition = {-1.f, -1.f}; // <0 => centre en bas de l'ecran
    sf::Vector2f padding = {20, 15};

    int speakerFontSize = 24;
    int textFontSize = 18;
    int choiceFontSize = 16;
    sf::Font* font = nullptr;
    std::string fontId;

    bool usePortrait = true;
    sf::Vector2f portraitPosition = {100, 400};
    sf::Vector2f portraitSize = {150, 150};
    sf::Vector2f textOffset = {200, 420};

    float typingSpeed = 0.05f;
    bool showNameTag = true;
    bool showContinueIndicator = true;
    sf::Color continueIndicatorColor = sf::Color(200, 200, 200);

    sf::Vector2f imageDefaultPosition = {0, 0};
    sf::Vector2f imageDefaultSize = {200, 200};

    std::string defaultTypeSound = "dialogue_type";
    std::string defaultChoiceSound = "dialogue_choice";
    std::string defaultConfirmSound = "dialogue_confirm";

    int defaultTextEffectType = 1;
    float defaultTextEffectSpeed = 1.f;
    bool enableTextEffect = true;
};

// =========================================================
// VARIABLES GLOBALES
// =========================================================

class DialogueVariables {
private:
    std::unordered_map<std::string, bool> m_bools;
    std::unordered_map<std::string, int> m_ints;
    std::unordered_map<std::string, float> m_floats;
    std::unordered_map<std::string, std::string> m_strings;
    std::unordered_map<std::string, std::chrono::steady_clock::time_point> m_timers;

public:
    void setBool(const std::string& key, bool value) { m_bools[key] = value; }
    bool getBool(const std::string& key, bool defaultValue = false) const;

    void setInt(const std::string& key, int value) { m_ints[key] = value; }
    int getInt(const std::string& key, int defaultValue = 0) const;

    void setFloat(const std::string& key, float value) { m_floats[key] = value; }
    float getFloat(const std::string& key, float defaultValue = 0.f) const;

    void setString(const std::string& key, const std::string& value) { m_strings[key] = value; }
    std::string getString(const std::string& key, const std::string& defaultValue = "") const;
    bool hasBool(const std::string& key) const { return m_bools.count(key) > 0; }
    bool hasInt(const std::string& key) const { return m_ints.count(key) > 0; }
    bool hasFloat(const std::string& key) const { return m_floats.count(key) > 0; }
    bool hasString(const std::string& key) const { return m_strings.count(key) > 0; }

    void startTimer(const std::string& key);
    float getTimerElapsed(const std::string& key) const;
    bool isTimerExpired(const std::string& key, float duration) const;

    void clear();
    nlohmann::json toJson() const;
    void fromJson(const nlohmann::json& j);
    void toIni(CSimpleIniA& ini, const std::string& section) const;
    void fromIni(CSimpleIniA& ini, const std::string& section);
};

// =========================================================
// DIALOGUE MANAGER
// =========================================================

class DialogueManager {
private:
    // DonnÃ©es (conservÃ©es)
    std::unordered_map<std::string, DialogueNode> m_nodes;
    std::unordered_map<std::string, PortraitData> m_portraits;
    std::unordered_map<std::string, ImageData> m_images;
    BackgroundData m_currentBackground;
    std::string m_rootNodeId;
    std::string m_currentNodeId;
    const DialogueNode* m_currentNode = nullptr;

    // Ã‰tat (conservÃ©)
    enum class State { Inactive, Typing, Waiting, Choosing, Finished, Paused };
    State m_state = State::Inactive;
    std::string m_currentText;
    std::string m_displayText;
    int m_currentCharIndex = 0;
    float m_charTimer = 0.f;
    float m_autoAdvanceTimer = 0.f;
    int m_selectedChoice = 0;
    std::vector<std::string> m_history;
    bool m_skipTyping = false;
    std::vector<DialogueChoice> m_emptyChoices;
    std::vector<DialogueChoice> m_activeChoices;
    std::function<std::string(const std::string&)> m_textTransform;
    bool m_nodeDisplayed = false;

    // Portrait (conservÃ©)
    PortraitData* m_currentPortrait = nullptr;
    int m_currentFrame = 0;
    float m_frameTimer = 0.f;
    Emotion m_currentEmotion = Emotion::Neutral;
    std::unique_ptr<sf::Sprite> m_portraitSprite;

    // Animation System (conservÃ©)
    std::unique_ptr<AnimationSystem> m_portraitAnimSystem;
    std::string m_currentPortraitAnimation;
    bool m_portraitAnimationPlaying = false;
    float m_portraitAnimationTimer = 0.f;

    // Images (conservÃ©)
    std::vector<ImageData> m_activeImages;
    std::unordered_map<std::string, std::unique_ptr<sf::Sprite>> m_imageSprites;

    // Variables (conservÃ©)
    DialogueVariables m_variables;

    // IntÃ©grations (conservÃ©es)
    win::Effects::TextEffect* m_textEffect = nullptr;
    win::AnimationSystem* m_globalAnimSystem = nullptr;
    win::AudioManager* m_audioManager = nullptr;
    win::TimerManager* m_timerManager = nullptr;
    win::ResourceManager* m_resourceManager = nullptr;
    win::HUD* m_hud = nullptr;
    win::EntityManager* m_entityManager = nullptr;
    win::Inventory::Inventory* m_inventory = nullptr;
    win::Quest::QuestManager* m_questManager = nullptr;

    // Callbacks (conservÃ©s)
    std::function<void(const std::string&, int)> m_onSetVariable;
    std::function<bool(const std::string&, int)> m_onCheckVariable;
    std::function<void(const std::string&)> m_onPlaySound;
    std::function<void(const std::string&)> m_onPlayMusic;
    std::function<void()> m_onStopMusic;
    std::function<void(const std::string&, float)> m_onShowImage;
    std::function<void(const std::string&)> m_onHideImage;
    std::function<void(const std::string&)> m_onSetPortrait;
    std::function<void(Emotion)> m_onSetEmotion;
    std::function<void(const std::string&)> m_onPlayAnimation;
    std::function<void()> m_onStopAnimation;

    std::function<void(const std::string&, const std::string&)> m_onTextDisplay;
    std::function<void(Emotion)> m_onEmotionChange;
    std::function<void(const std::vector<DialogueChoice>&)> m_onChoices;
    std::function<void()> m_onDialogueStart;
    std::function<void()> m_onDialogueEnd;
    std::function<void(int, const std::string&)> m_onChoiceSelected;
    std::function<void(const PortraitData&)> m_onPortraitUpdate;
    std::function<void(const ImageData&)> m_onImageShow;
    std::function<void(const std::string&)> m_onImageHide;

    // Style (conservÃ©)
    DialogueStyle m_style;
    int m_currentTextEffectType = 1;
    float m_currentTextEffectSpeed = 1.f;
    std::string m_currentTextEffectId;

    // Sons (conservÃ©)
    std::unordered_map<std::string, std::string> m_soundMap;
    std::string m_currentMusic;

    // UI (conservÃ©e)
    sf::RectangleShape m_backgroundShape;
    sf::RectangleShape m_portraitBg;
    sf::RectangleShape m_dialogueBox;
    sf::Text m_speakerText;
    sf::Text m_dialogueText;
    std::vector<sf::Text> m_choiceTexts;
    std::vector<sf::RectangleShape> m_choiceBoxes;
    std::vector<sf::Sprite> m_choiceIcons;
    sf::Text m_continueIndicator;
    float m_continuePulse = 0.f;
    sf::Vector2f m_lastViewSize = {1920.f, 1080.f};

    // MÃ©thodes internes (conservÃ©es)
    void enterNode(const DialogueNode& node, int depth);
    void jumpTo(const std::string& nodeId, int depth);
    void finishTyping();
    void buildActiveChoices();
    std::string formatText(const std::string& text) const;
    void updateTyping(float dt);
    void updateAutoAdvance(float dt);
    void updatePortrait(float dt);
    void updatePortraitAnimationSystem(float dt);
    void updateImages(float dt);
    void updateContinueIndicator(float dt);
    void advanceToNext();
    void playSound(const std::string& soundId);
    void playMusic(const std::string& musicId);
    void stopMusic();
    void fadeMusic(float targetVolume, float duration);
    void updatePortraitTexture();
    void updateLayout();
    void updateChoicePositions();
    void loadTextureFromManager(sf::Texture*& texture, const std::string& textureId);
    sf::Texture* getTexture(const std::string& textureId);
    void createSpriteFromImage(ImageData& image);
    void executeAction(const Action& action);
    bool evaluateCondition(const Condition& condition);
    void initPortraitAnimationSystem();

    std::string textEffectTypeToString(int type) const;
    int stringToTextEffectType(const std::string& str);
    void applyCurrentTextEffect();
    void stopTextEffect();

public:
    DialogueManager();
    ~DialogueManager();

    // =========================================================
    // INITIALISATION (conservÃ©e)
    // =========================================================
    void init(ResourceManager& resourceManager);
    void setStyle(const DialogueStyle& style);
    DialogueStyle& getStyle() { return m_style; }
    void setFont(sf::Font& font);
    void setFont(const std::string& fontId);
    void setTypingSpeed(float speed) { m_style.typingSpeed = speed; }

    // =========================================================
    // INTÃ‰GRATIONS (conservÃ©es)
    // =========================================================
    void setTextEffect(win::Effects::TextEffect& te) { m_textEffect = &te; }
    void setAnimationSystem(win::AnimationSystem& anim) { m_globalAnimSystem = &anim; }
    void setAudioManager(win::AudioManager& audio) { m_audioManager = &audio; }
    void setTimerManager(win::TimerManager& tm) { m_timerManager = &tm; }
    void setResourceManager(win::ResourceManager& rm) { m_resourceManager = &rm; }
    void setHUD(win::HUD& hud) { m_hud = &hud; }
    void setEntityManager(win::EntityManager& em) { m_entityManager = &em; }
    void setInventory(win::Inventory::Inventory& inv) { m_inventory = &inv; }
    void setQuestManager(win::Quest::QuestManager& qm) { m_questManager = &qm; }

    // =========================================================
    // CALLBACKS (conservÃ©s)
    // =========================================================
    void setOnSetVariable(std::function<void(const std::string&, int)> cb) { m_onSetVariable = cb; }
    void setOnCheckVariable(std::function<bool(const std::string&, int)> cb) { m_onCheckVariable = cb; }
    void setOnPlaySound(std::function<void(const std::string&)> cb) { m_onPlaySound = cb; }
    void setOnPlayMusic(std::function<void(const std::string&)> cb) { m_onPlayMusic = cb; }
    void setOnStopMusic(std::function<void()> cb) { m_onStopMusic = cb; }
    void setOnShowImage(std::function<void(const std::string&, float)> cb) { m_onShowImage = cb; }
    void setOnHideImage(std::function<void(const std::string&)> cb) { m_onHideImage = cb; }
    void setOnSetPortrait(std::function<void(const std::string&)> cb) { m_onSetPortrait = cb; }
    void setOnSetEmotion(std::function<void(Emotion)> cb) { m_onSetEmotion = cb; }
    void setOnPlayAnimation(std::function<void(const std::string&)> cb) { m_onPlayAnimation = cb; }
    void setOnStopAnimation(std::function<void()> cb) { m_onStopAnimation = cb; }

    void registerSound(const std::string& id, const std::string& soundPath);
    void setSoundMap(const std::unordered_map<std::string, std::string>& map) { m_soundMap = map; }

    // =========================================================
    // CHARGEMENT (conservÃ©)
    // =========================================================
    void addNode(const DialogueNode& node);
    void addNode(const std::string& id, const std::string& speaker, const std::string& text,
                 const std::vector<std::string>& nextNodes = {});
    void setRoot(const std::string& nodeId);
    void clear();

    bool loadFromJSON(const std::string& filePath);
    bool saveToJSON(const std::string& filePath);
    bool loadFromJSONString(const std::string& jsonString);
    std::string exportToJSONString() const;

    bool loadFromINI(const std::string& filePath);
    bool saveToINI(const std::string& filePath);
    bool loadFromINIString(const std::string& iniString);
    std::string exportToINIString() const;

    // =========================================================
    // TEXT EFFECT (conservÃ©)
    // =========================================================
    void setTextEffectType(int type, float speed = 1.f);
    void setTextEffectSpeed(float speed);
    int getCurrentTextEffectType() const { return m_currentTextEffectType; }

    // =========================================================
    // PORTRAITS (conservÃ©s)
    // =========================================================
    void addPortrait(const PortraitData& portrait);
    void removePortrait(const std::string& id);
    PortraitData* getPortrait(const std::string& id);
    void setPortrait(const std::string& portraitId);
    void setPortraitTexture(const std::string& textureId, Emotion emotion = Emotion::Neutral);
    void setPortraitAnimationFrames(const std::vector<std::string>& frameTextureIds, float speed = 0.1f, bool loop = true);
    void setPortraitVisible(bool visible);
    void setPortraitPosition(const sf::Vector2f& position);
    void setPortraitSize(const sf::Vector2f& size);
    void setPortraitColor(const sf::Color& color);
    void setPortraitFlip(bool flipX, bool flipY);
    void setEmotion(Emotion emotion);
    void showPortrait();
    void hidePortrait();

    // =========================================================
    // PORTRAIT ANIMATIONS (conservÃ©es)
    // =========================================================
    void addPortraitAnimation(const std::string& portraitId, const PortraitAnimationData& animation);
    void loadPortraitSpritesheetAnim(const std::string& portraitId, const std::string& animationId,
                                      const std::string& spriteSheetId, int frameWidth, int frameHeight,
                                      int frameCount, float fps, int row = 0, bool loop = true);
    void loadPortraitFramesAnim(const std::string& portraitId, const std::string& animationId,
                                 const std::vector<std::string>& frameTextureIds, float fps, bool loop = true);
    void playPortraitAnim(const std::string& animationId, bool loop = true);
    void stopPortraitAnim();
    void setPortraitAnimSpeed(const std::string& animationId, float speed);
    void pausePortraitAnim();
    void resumePortraitAnim();
    bool isPortraitAnimPlaying() const { return m_portraitAnimationPlaying; }
    std::string getCurrentPortraitAnim() const { return m_currentPortraitAnimation; }

    // =========================================================
    // IMAGES (conservÃ©es)
    // =========================================================
    void addImage(const std::string& id, const ImageData& image);
    void showImage(const std::string& id);
    void showImage(const ImageData& image);
    void hideImage(const std::string& id);
    void hideAllImages();
    void setImagePosition(const std::string& id, const sf::Vector2f& position);
    void setImageSize(const std::string& id, const sf::Vector2f& size);
    void setImageColor(const std::string& id, const sf::Color& color);

    // =========================================================
    // BACKGROUND (conservÃ©)
    // =========================================================
    void setBackground(const std::string& textureId);
    void setBackgroundColor(const sf::Color& color);
    void clearBackground();

    // =========================================================
    // VARIABLES (conservÃ©es)
    // =========================================================
    DialogueVariables& getVariables() { return m_variables; }
    void setVariable(const std::string& key, bool value) { m_variables.setBool(key, value); }
    void setVariable(const std::string& key, int value) { m_variables.setInt(key, value); }
    void setVariable(const std::string& key, float value) { m_variables.setFloat(key, value); }
    void setVariable(const std::string& key, const std::string& value) { m_variables.setString(key, value); }

    // =========================================================
    // CONTRÃ”LE (conservÃ©)
    // =========================================================
    void startDialogue(const std::string& startNodeId = "");
    void next();
    bool isActive() const { return m_state != State::Inactive && m_state != State::Finished; }

    void chooseOption(int index);   // index dans getCurrentChoices() (choix visibles)
    void selectNextChoice();
    void selectPreviousChoice();
    void confirmChoice() { chooseOption(m_selectedChoice); }
    const std::vector<std::string>& getHistory() const { return m_history; }
    void setTextTransform(std::function<std::string(const std::string&)> fn) { m_textTransform = std::move(fn); }
    void stopDialogue();
    void skipTyping();
    void pauseDialogue();
    void resumeDialogue();

    bool isTyping() const { return m_state == State::Typing; }
    bool isWaiting() const { return m_state == State::Waiting; }
    bool isChoosing() const { return m_state == State::Choosing; }
    bool isPaused() const { return m_state == State::Paused; }
    bool isFinished() const { return m_state == State::Finished; }

    const DialogueNode* getCurrentNode() const { return m_currentNode; }
    const std::string& getCurrentText() const { return m_currentText; }
    const std::string& getDisplayText() const { return m_displayText; }
    int getCurrentCharIndex() const { return m_currentCharIndex; }
    float getTextProgress() const;
    int getSelectedChoice() const { return m_selectedChoice; }
    const std::vector<DialogueChoice>& getCurrentChoices() const;
    const PortraitData* getCurrentPortrait() const { return m_currentPortrait; }
    Emotion getCurrentEmotion() const { return m_currentEmotion; }
    const std::vector<ImageData>& getActiveImages() const { return m_activeImages; }
    const BackgroundData& getCurrentBackground() const { return m_currentBackground; }

    // =========================================================
    // RENDU (conservÃ©)
    // =========================================================
    void render(sf::RenderWindow& window);
    void renderWithHUD(sf::RenderWindow& window);

    // =========================================================
    // UPDATE (conservÃ©)
    // =========================================================
    void update(float dt);

    // =========================================================
    // CALLBACKS (conservÃ©s)
    // =========================================================
    void onTextDisplay(std::function<void(const std::string&, const std::string&)> cb) { m_onTextDisplay = cb; }
    void onEmotionChange(std::function<void(Emotion)> cb) { m_onEmotionChange = cb; }
    void onChoices(std::function<void(const std::vector<DialogueChoice>&)> cb) { m_onChoices = cb; }
    void onDialogueStart(std::function<void()> cb) { m_onDialogueStart = cb; }
    void onDialogueEnd(std::function<void()> cb) { m_onDialogueEnd = cb; }
    void onChoiceSelected(std::function<void(int, const std::string&)> cb) { m_onChoiceSelected = cb; }
    void onPortraitUpdate(std::function<void(const PortraitData&)> cb) { m_onPortraitUpdate = cb; }
    void onImageShow(std::function<void(const ImageData&)> cb) { m_onImageShow = cb; }
    void onImageHide(std::function<void(const std::string&)> cb) { m_onImageHide = cb; }

    // =========================================================
    // NOUVELLES MÃ‰THODES D'API DIRECTE (AJOUTÃ‰ES)
    // =========================================================

    // CrÃ©ation de dialogues
    void createDialogue(const std::string& id);
    void deleteDialogue(const std::string& id);

    // Configuration d'un nÅ“ud de dialogue
    void setDialogueSpeaker(const std::string& nodeId, const std::string& speaker);
    void setDialogueText(const std::string& nodeId, const std::string& text);
    void setDialogueEmotion(const std::string& nodeId, Emotion emotion);
    void setDialogueTextDelay(const std::string& nodeId, float delay);
    void setDialogueAutoAdvance(const std::string& nodeId, float seconds);
    void setDialogueTypeSound(const std::string& nodeId, const std::string& soundId);
    void setDialogueBackgroundMusic(const std::string& nodeId, const std::string& musicId);
    void setDialoguePortrait(const std::string& nodeId, const std::string& portraitId);
    void setDialoguePortraitAnimation(const std::string& nodeId, const std::string& animationId);
    void setDialogueTextEffect(const std::string& nodeId, int effectType, float speed = 1.f);

    // Ajout de choix
    void addDialogueChoice(const std::string& nodeId, const std::string& choiceText, const std::string& nextNodeId);
    void addDialogueChoiceWithIcon(const std::string& nodeId, const std::string& choiceText,
                                    const std::string& nextNodeId, const std::string& iconId);
    void addDialogueChoiceWithCondition(const std::string& nodeId, const std::string& choiceText,
                                         const std::string& nextNodeId, const Condition& condition);

    // Ajout de prochain nÅ“ud
    void addNextNode(const std::string& nodeId, const std::string& nextNodeId);

    // Ajout d'image
    void addDialogueImage(const std::string& nodeId, const ImageData& image);

    // Conditions et actions
    void setDialogueCondition(const std::string& nodeId, const Condition& condition);
    void setDialogueOnEnter(const std::string& nodeId, const Action& action);
    void setDialogueOnExit(const std::string& nodeId, const Action& action);

    // CrÃ©ation de portraits
    void createPortrait(const std::string& id);
    void setPortraitTextureDirect(const std::string& portraitId, const std::string& textureId);
    void setPortraitEmotionTextureDirect(const std::string& portraitId, Emotion emotion, const std::string& textureId);
    void setPortraitPositionDirect(const std::string& portraitId, float x, float y);
    void setPortraitSizeDirect(const std::string& portraitId, float w, float h);
    void setPortraitColorDirect(const std::string& portraitId, const sf::Color& color);
    void setPortraitDefaultEmotion(const std::string& portraitId, Emotion emotion);

    // CrÃ©ation d'images
    void createImage(const std::string& id);
    void setImageTexture(const std::string& imageId, const std::string& textureId);
    void setImagePositionDirect(const std::string& imageId, float x, float y);
    void setImageSizeDirect(const std::string& imageId, float w, float h);
    void setImageColorDirect(const std::string& imageId, const sf::Color& color);
    void setImageDuration(const std::string& imageId, float seconds);

    // Actions directes
    void showImageNow(const std::string& imageId);
    void hideImageNow(const std::string& imageId);
    void setBackgroundNow(const std::string& textureId);
    void playMusicNow(const std::string& musicId);
    void stopMusicNow();

    // VÃ©rifications
    bool hasDialogue(const std::string& id) const;
    bool hasPortrait(const std::string& id) const;
    bool hasImage(const std::string& id) const;
};

// =========================================================
// DIALOGUE BUILDER (conservÃ©)
// =========================================================

class DialogueBuilder {
private:
    DialogueManager* m_manager = nullptr;
    DialogueNode m_currentNode;
    PortraitData m_currentPortrait;
    PortraitAnimationData m_currentAnimation;
    ImageData m_currentImage;
    bool m_buildingPortrait = false;
    bool m_buildingAnimation = false;
    bool m_buildingImage = false;

public:
    DialogueBuilder(DialogueManager& manager);

    DialogueBuilder& id(const std::string& id);
    DialogueBuilder& speaker(const std::string& speaker);
    DialogueBuilder& text(const std::string& text);
    DialogueBuilder& emotion(Emotion emotion);
    DialogueBuilder& next(const std::string& nodeId);
    DialogueBuilder& choice(const std::string& choiceText, const std::string& nextNode);
    DialogueBuilder& choiceWithIcon(const std::string& choiceText, const std::string& nextNode, const std::string& iconId);
    DialogueBuilder& condition(ConditionType type, const std::string& target, int value = 0);
    DialogueBuilder& onEnter(ActionType type, const std::string& target, int value = 1);
    DialogueBuilder& onExit(ActionType type, const std::string& target, int value = 1);
    DialogueBuilder& textDelay(float delay);
    DialogueBuilder& autoAdvance(float seconds);
    DialogueBuilder& typeSound(const std::string& soundId);
    DialogueBuilder& backgroundMusic(const std::string& musicId);
    DialogueBuilder& backgroundImage(const std::string& imageId);
    DialogueBuilder& addImage(const ImageData& image);
    DialogueBuilder& portraitAnimationId(const std::string& animationId);
    DialogueBuilder& textEffect(int type, float speed = 1.f);

    DialogueBuilder& portraitId(const std::string& id);
    DialogueBuilder& portraitTexture(const std::string& textureId);
    DialogueBuilder& portraitAnimationFramesBasic(const std::vector<std::string>& frameIds, float speed = 0.1f);
    DialogueBuilder& portraitPosition(float x, float y);
    DialogueBuilder& portraitSize(float w, float h);
    DialogueBuilder& portraitEmotionTexture(Emotion emotion, const std::string& textureId);

    DialogueBuilder& portraitAnimSpritesheet(const std::string& animId, const std::string& spriteSheetId,
                                              int fw, int fh, int fc, float fps, int row = 0, bool loop = true);
    DialogueBuilder& portraitAnimFrames(const std::string& animId, const std::vector<std::string>& frameIds,
                                         float fps, bool loop = true);
    DialogueBuilder& portraitDefaultAnim(const std::string& animId);

    void build();
    void buildPortrait();
    void buildPortraitAnimation();
    void buildImage();
};

} // namespace Dialogue
} // namespace win