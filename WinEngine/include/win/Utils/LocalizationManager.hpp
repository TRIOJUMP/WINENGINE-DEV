// win/Utils/LocalizationManager.hpp
#pragma once

#include "win/Utils/EventBus.hpp"
#include <nlohmann/json.hpp>
#include <string>
#include <unordered_map>
#include <vector>
#include <fstream>
#include <filesystem>

namespace win {

// =========================================================
// ÉVÉNEMENT PUBLIÉ QUAND LA LANGUE CHANGE
// (hérite de win::Event, requis par EventBus::publish<T>)
// =========================================================
struct LanguageChangedEvent : public Event {
    std::string previousLang;
    std::string newLang;

    std::string getName() const override { return "LanguageChangedEvent"; }
};

// =========================================================
// LOCALIZATION MANAGER
// =========================================================
class LocalizationManager {
public:
    static LocalizationManager& instance() {
        static LocalizationManager inst;
        return inst;
    }

    // ---------------------------------------------------
    // CONNEXION AUX AUTRES SYSTÈMES
    // ---------------------------------------------------
    void setEventBus(EventBus& bus) { m_eventBus = &bus; }

    // ---------------------------------------------------
    // CHARGEMENT
    // ---------------------------------------------------
    bool loadLanguageFolder(const std::string& folderPath) {
        m_folderPath = folderPath;
        m_available.clear();
        namespace fs = std::filesystem;
        if (!fs::exists(folderPath)) return false;
        for (const auto& entry : fs::directory_iterator(folderPath)) {
            if (entry.is_regular_file() && entry.path().extension() == ".json") {
                m_available.push_back(entry.path().stem().string());
            }
        }
        return !m_available.empty();
    }

    bool setLanguage(const std::string& langId) {
        std::string path = m_folderPath + "/" + langId + ".json";
        std::ifstream f(path);
        if (!f.is_open()) return false;

        nlohmann::json j;
        try { f >> j; } catch (...) { return false; }

        m_current.clear();
        for (auto& [key, value] : j.items()) {
            if (value.is_string()) m_current[key] = value.get<std::string>();
        }

        std::string previous = m_currentLang;
        m_currentLang = langId;

        publishLanguageChanged(previous, langId);
        return true;
    }

    void setFallbackLanguage(const std::string& langId) {
        m_fallbackLang = langId;
        std::string path = m_folderPath + "/" + langId + ".json";
        std::ifstream f(path);
        if (!f.is_open()) return;
        nlohmann::json j;
        try { f >> j; } catch (...) { return; }
        m_fallback.clear();
        for (auto& [key, value] : j.items()) {
            if (value.is_string()) m_fallback[key] = value.get<std::string>();
        }
    }

    void autoDetectLanguage(const std::string& defaultLang = "en") {
        std::string sysLang = detectSystemLanguage();
        bool found = false;
        for (const auto& lang : m_available) {
            if (lang == sysLang) { found = true; break; }
        }
        setLanguage(found ? sysLang : defaultLang);
    }

    // ---------------------------------------------------
    // LOOKUP
    // ---------------------------------------------------
    const std::string& tr(const std::string& key) const {
        auto it = m_current.find(key);
        if (it != m_current.end()) return it->second;
        auto fit = m_fallback.find(key);
        if (fit != m_fallback.end()) return fit->second;
        return key;
    }

    const std::string& getCurrentLanguage() const { return m_currentLang; }
    const std::vector<std::string>& getAvailableLanguages() const { return m_available; }

private:
    LocalizationManager() = default;

    void publishLanguageChanged(const std::string& previous, const std::string& newLang);
    std::string detectSystemLanguage() const;

    std::string m_folderPath;
    std::string m_currentLang;
    std::string m_fallbackLang;
    std::unordered_map<std::string, std::string> m_current;
    std::unordered_map<std::string, std::string> m_fallback;
    std::vector<std::string> m_available;

    EventBus* m_eventBus = nullptr;
};

// Raccourci pratique : win::TR("ma_cle")
inline const std::string& TR(const std::string& key) {
    return LocalizationManager::instance().tr(key);
}

} // namespace win
