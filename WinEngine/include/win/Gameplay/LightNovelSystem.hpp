// win/Gameplay/LightNovelSystem.hpp
#pragma once
#include <SFML/Graphics.hpp>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>
#include <unordered_map>
#include <functional>
#include <cstdint>
#include <memory>

#include <win/Effects/TextEffect.hpp>

namespace win {
    class AudioManager;
    class ResourceManager;
    class TimerManager;
    class InputManager;
    class SaveManager;

    namespace Gameplay {

        inline sf::Texture& getDummyTexture() {
            static sf::Texture texture;
            static bool initialized = false;
            if (!initialized) {
                (void)texture.resize({1, 1});
                initialized = true;
            }
            return texture;
        }

        enum class LNDisplayMode { ADV, NVL };
        enum class LNCharPos { Left, CenterLeft, Center, CenterRight, Right, Custom };
        enum class LNState { Idle, Typing, WaitInput, WaitAuto, Choice, Finished };

        struct LNCharDef {
            std::string id;
            std::string name;
            sf::Color   nameColor = sf::Color::White;
            float       scale     = 1.f;
            float       fadeDuration = 0.3f;
            std::string typingSoundId;
            std::unordered_map<std::string, std::string> expressions;

            static LNCharDef fromJson(const nlohmann::json& j);
            nlohmann::json toJson() const;
        };

        struct LNBacklogEntry { std::string speaker; std::string text; bool isChoice = false; };

        struct LNChoice {
            std::string text;
            std::string gotoLabel;
            std::string gotoScene;
            std::string condition;
            std::vector<std::string> actions;
            nlohmann::json toJson() const;
            static LNChoice fromJson(const nlohmann::json& j);
        };

        struct LNLine {
            struct CharCmd {
                std::string id;
                std::string expression;
                LNCharPos   pos = LNCharPos::Center;
                bool        show = false;
                bool        hide = false;
                bool        flip = false;
                float       customX = 0.f;
                float       customY = 0.f;
                float       fadeDuration = -1.f;

                nlohmann::json toJson() const;
                static CharCmd fromJson(const nlohmann::json& j);
            };

            std::string           speaker;
            std::string           text;
            float                 textSpeed = -1.f;
            std::string           bgTextureId;
            float                 bgFadeDur = 0.5f;
            std::string           playSoundId;
            std::string           playMusicId;
            std::string           label;
            std::string           gotoLabel;
            std::string           gotoScene;
            bool                  isChoice = false;
            std::vector<LNChoice> choices;
            std::vector<CharCmd>  charCmds;
            std::string           actionType;
            std::string           actionParam;
            std::string           condition;
            std::vector<std::string> actions;
            std::string           typingSoundId;
            float                 lineWrapWidthOverride = -1.f;
            float                 textOffsetX = 0.f;
            float                 textOffsetY = 0.f;
            float                 nameOffsetX = 0.f;    // NOUVEAU : d�calage du nom X
            float                 nameOffsetY = 0.f;    // NOUVEAU : d�calage du nom Y

            nlohmann::json toJson() const;
            static LNLine fromJson(const nlohmann::json& j);
        };

        struct LNScene {
            std::string id;
            std::vector<LNLine> lines;

            nlohmann::json toJson() const;
            static LNScene fromJson(const nlohmann::json& j);
        };

        struct LNConfig {
            sf::Vector2f virtualSize = {1920.f, 1080.f};
            unsigned int fontSize = 24;
            unsigned int nameFontSize = 28;
            unsigned int choiceFontSize = 24;
            sf::Vector2f textBoxPos = {200.f, 800.f};
            sf::Vector2f textBoxSize = {1520.f, 220.f};
            sf::Color    textBoxColor = sf::Color(0, 0, 0, 200);
            sf::Vector2f nameBoxPos = {200.f, 740.f};
            sf::Vector2f nameBoxSize = {300.f, 50.f};
            sf::Color    nameBoxColor = sf::Color(0, 0, 0, 230);
            float        paddingX = 30.f;
            float        paddingY = 20.f;
            float        textSpeed = 0.03f;
            float        fastTextSpeed = 0.005f;
            bool         skipMode = false;
            float        choiceW = 600.f;
            float        choiceH = 60.f;
            float        choiceGap = 15.f;
            sf::Color    choiceBgColor = sf::Color(20, 20, 20, 220);
            sf::Color    choiceHoverColor = sf::Color(80, 80, 150, 240);
            sf::Color    choiceTextColor = sf::Color::White;
            std::string  fontId;

            float        defaultLineWrapWidth = -1.f;
            float        nameTextOffsetX = 0.f;
            float        nameTextOffsetY = 0.f;

            bool         autoFocusSpeaker = true;
            bool         autoGrayOutOthers = true;
            float        focusScaleMultiplier = 1.05f;
            sf::Color    unfocusedColor = sf::Color(120, 120, 120, 255);
            float        focusTransitionDuration = 0.3f;
        };

        struct LNActiveChar {
            std::string id;
            std::string currentExpression;
            sf::Sprite  sprite = sf::Sprite(getDummyTexture());
            sf::Vector2f position{};
            float       currentAlpha = 0.f;
            float       targetAlpha = 255.f;
            LNCharPos   slot = LNCharPos::Center;
            bool        flip = false;

            float       fadeDuration = 0.3f;
            float       fadeElapsed = 0.f;
            float       fadeFromAlpha = 0.f;
            bool        isFading = false;
            std::function<void()> fadeCallback;

            bool        isFocused = true;
            sf::Color   currentColor = sf::Color::White;

            LNActiveChar() : sprite(getDummyTexture()) {}
        };

        class LightNovelSystem {
        private:
            LNConfig m_cfg;
            win::ResourceManager* m_res = nullptr;
            win::AudioManager* m_audio = nullptr;
            win::TimerManager* m_timer = nullptr;
            win::InputManager* m_input = nullptr;
            win::SaveManager* m_save = nullptr;

            LNState m_state = LNState::Idle;
            std::string m_sceneId;
            int m_lineIdx = -1;

            std::unordered_map<std::string, LNScene>   m_scenes;
            std::unordered_map<std::string, LNCharDef> m_charDefs;
            std::unordered_map<std::string, LNActiveChar> m_chars;

            sf::Sprite m_bgCurrent = sf::Sprite(getDummyTexture());
            sf::Sprite m_bgNext = sf::Sprite(getDummyTexture());
            bool       m_bgCurrentValid = false;
            bool       m_bgNextValid = false;
            bool       m_bgFading = false;
            float      m_bgFadeT = 0.f;
            float      m_bgFadeDur = 0.5f;

            sf::Sprite m_boxTextSprite = sf::Sprite(getDummyTexture());
            sf::Sprite m_boxNameSprite = sf::Sprite(getDummyTexture());
            sf::Sprite m_choiceSpriteNormal = sf::Sprite(getDummyTexture());
            sf::Sprite m_choiceSpriteHover = sf::Sprite(getDummyTexture());
            bool       m_boxTextValid = false;
            bool       m_boxNameValid = false;
            bool       m_choiceSpritesValid = false;

            sf::RectangleShape m_flashRect;
            float               m_flashTimer = 0.f;
            float               m_flashDuration = 0.f;
            sf::Color           m_flashColor = sf::Color::Transparent;

            win::Effects::TextEffect m_textEffect;

            std::unordered_map<std::string, bool> m_flags;
            std::unordered_map<std::string, int>  m_vars;
            std::unordered_map<std::string, std::string> m_strs;
            std::vector<LNBacklogEntry> m_backlog;
            nlohmann::json m_curSnapshot;
            bool  m_hasSnap = false;
            int   m_jumpDepth = 0;
            std::shared_ptr<bool> m_alive = std::make_shared<bool>(true);
            bool  m_skipUnread = false;
            float m_skipTimer = 0.f;
            bool  m_uiHidden = false;
            std::vector<int> m_visibleChoices;
            int   m_selectedChoice = 0;
            std::function<void(const std::string&)> m_cbEvent;
            std::unordered_map<std::string, bool> m_readLines;
            std::vector<std::string>              m_history;

            int   m_hovered = -1;
            float m_autoTimer = 0.f;
            float m_autoDelay = 2.0f;
            bool  m_autoMode = false;
            std::string m_typingSoundId;

            // Rollback / persistance
            std::string m_currentBgId;
            std::string m_currentMusicId;
            bool        m_restoring = false;
            std::vector<nlohmann::json> m_rollbackStack;
            static constexpr int MAX_ROLLBACK = 30;

            std::function<void(const std::string&)>   m_cbSceneEnd;
            std::function<void(const std::string&)>   m_cbSceneStart;
            std::function<void(int, const LNChoice&)> m_cbChoice;
            std::function<void()>                     m_cbFinished;

            void applyLine(const LNLine& line);
            void finishTypewriter();
            void advance();
            void applyChoice(int idx);
            void jumpLabel(const std::string& lbl);
            void jumpScene(const std::string& id);
            bool loadStateInternal(const nlohmann::json& j);
            void setBackground(const std::string& texId, float dur);
            void applyCharCmd(const LNLine::CharCmd& cmd);
            sf::Vector2f slotPos(LNCharPos slot) const;
            void updateBgFade(float dt);
            void updateCharFades(float dt);
            LNScene* curScene();
            const LNLine* curLine() const;
            std::string lineKey(int idx) const;
            std::string wrapText(const std::string& text, float maxW) const;
            void loadUITextures();
            void pushRollback();
            void endScene();
            void enterWaitState();
            void buildChoices();
            bool evalCondition(const std::string& expr) const;
            void runAction(const std::string& spec);
            std::string interpolate(const std::string& text) const;

        public:
            LightNovelSystem();
            ~LightNovelSystem() { *m_alive = false; }

            void initialize(const LNConfig& cfg, ResourceManager& res, AudioManager& audio,
                            TimerManager& timer, InputManager& input);
            void setSaveManager(SaveManager& save);

            void setTextBoxTexture(const sf::Texture& texture);
            void setNameBoxTexture(const sf::Texture& texture);
            void setChoiceTextures(const sf::Texture& normal, const sf::Texture& hover);
            void setChoiceNormalTexture(const sf::Texture& texture);
            void setChoiceHoverTexture(const sf::Texture& texture);
            void setTypingSound(const std::string& soundId);

            void setDefaultLineWrapWidth(float width);
            void setNamePosition(float offsetX, float offsetY);
            void setChoiceFontSize(unsigned int size);

            sf::Sprite& getBackgroundSprite() { return m_bgCurrent; }
            sf::Sprite& getTextBoxSprite()    { return m_boxTextSprite; }
            sf::Sprite& getNameBoxSprite()    { return m_boxNameSprite; }
            sf::Sprite& getChoiceSpriteNormal() { return m_choiceSpriteNormal; }
            sf::Sprite& getChoiceSpriteHover()  { return m_choiceSpriteHover; }
            win::Effects::TextEffect& getTextSystem() { return m_textEffect; }

            void addScene(const LNScene& scene);
            void addScene(const std::string& id, const std::vector<LNLine>& lines);
            LNLine& createLine(const std::string& speaker = "", const std::string& text = "");
            LNLine::CharCmd& createCharCmd(LNLine& line, const std::string& id,
                                           LNCharPos pos, bool show = true,
                                           const std::string& expression = "");
            void addChoice(LNLine& line, const std::string& text, const std::string& gotoLabel = "", const std::string& gotoScene = "");
            void removeScene(const std::string& id);
            void clearScenes();

            void addCharacter(const LNCharDef& def);
            void loadScenesFromJson(const nlohmann::json& j);
            bool loadFromFile(const std::string& path);
            bool saveToFile(const std::string& path) const;

            void startScene(const std::string& sceneId, int startLine = 0);
            void nextLine();
            void setAutoMode(bool enable) { m_autoMode = enable; m_autoTimer = 0.f; }
            void setSkipMode(bool enable) { m_cfg.skipMode = enable; }
            bool isFinished() const { return m_state == LNState::Finished; }
            LNState getState() const { return m_state; }

            void setCharacterFadeDuration(const std::string& id, float duration);
            void setCharacterExpression(const std::string& id, const std::string& expression, float fadeDuration = -1.f);
            void setCharacterAlpha(const std::string& id, uint8_t alpha);
            bool isCharacterFading(const std::string& id) const;
            void setCharacterFadeCallback(const std::string& id, std::function<void()> callback);
            sf::Sprite getCharacterSprite(const std::string& id) const;
            sf::Sprite& getCharacterSpriteRef(const std::string& id);

            // Rollback style Ren'Py
            void rollback();
            bool canRollback() const { return !m_rollbackStack.empty(); }
            void clearRollback() { m_rollbackStack.clear(); }
            // Slots de sauvegarde
            bool saveSlot(int slot);
            bool loadSlot(int slot);
            bool hasSlot(int slot) const;

            LNScene& createScene(const std::string& id);
            LNLine&  addLine(const std::string& sceneId, const std::string& speaker, const std::string& text);
            void loadCharactersFromJson(const nlohmann::json& j);
            void loadContentFromJson(const nlohmann::json& j);
            void setAutoDelay(float seconds) { m_autoDelay = seconds; }
            bool isAutoMode() const { return m_autoMode; }
            void setSkipUnread(bool enable) { m_skipUnread = enable; }
            bool isLineRead(int idx) const { auto it = m_readLines.find(lineKey(idx)); return it != m_readLines.end() && it->second; }
            nlohmann::json saveReadState() const;
            void loadReadState(const nlohmann::json& j);
            const std::vector<LNBacklogEntry>& getBacklog() const { return m_backlog; }
            void clearBacklog() { m_backlog.clear(); }
            void selectNextChoice();
            void selectPreviousChoice();
            void confirmChoice() { applyChoice(m_selectedChoice); }
            std::vector<std::string> getVisibleChoiceTexts() const;
            void setUiHidden(bool hidden) { m_uiHidden = hidden; }
            bool isUiHidden() const { return m_uiHidden; }
            void setString(const std::string& name, const std::string& v) { m_strs[name] = v; }
            std::string getString(const std::string& name) const { auto it = m_strs.find(name); return it != m_strs.end() ? it->second : std::string(); }
            void setOnEvent(std::function<void(const std::string&)> cb) { m_cbEvent = std::move(cb); }

            void setFlag(const std::string& name, bool value) { m_flags[name] = value; }
            bool getFlag(const std::string& name) const { auto it = m_flags.find(name); return it != m_flags.end() ? it->second : false; }
            void setVar(const std::string& name, int value) { m_vars[name] = value; }
            int getVar(const std::string& name) const { auto it = m_vars.find(name); return it != m_vars.end() ? it->second : 0; }

            void flash(const sf::Color& color, float duration);

            void update(float dt);
            void render(sf::RenderWindow& window);
            void handleEvent(const sf::Event& event, const sf::RenderWindow& window);

            void setOnSceneEnd(std::function<void(const std::string&)> cb)   { m_cbSceneEnd = std::move(cb); }
            void setOnSceneStart(std::function<void(const std::string&)> cb) { m_cbSceneStart = std::move(cb); }
            void setOnChoice(std::function<void(int, const LNChoice&)> cb)   { m_cbChoice = std::move(cb); }
            void setOnFinished(std::function<void()> cb)                     { m_cbFinished = std::move(cb); }

            nlohmann::json saveState() const;
            void loadState(const nlohmann::json& j);
        };

    } // namespace Gameplay
} // namespace win