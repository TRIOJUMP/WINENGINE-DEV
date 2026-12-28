// win/Utils/LocalizationManager.cpp
#include "win/Utils/LocalizationManager.hpp"
#include <cctype>
#include <cstdlib>

#ifdef _WIN32
#include <windows.h>
#endif

namespace win {

void LocalizationManager::publishLanguageChanged(const std::string& previous, const std::string& newLang) {
    if (!m_eventBus) return;
    LanguageChangedEvent ev;
    ev.previousLang = previous;
    ev.newLang = newLang;
    m_eventBus->publish(ev);
}

std::string LocalizationManager::detectSystemLanguage() const {
#ifdef _WIN32
    wchar_t buf[LOCALE_NAME_MAX_LENGTH];
    if (GetUserDefaultLocaleName(buf, LOCALE_NAME_MAX_LENGTH)) {
        std::wstring wname(buf);
        std::string name(wname.begin(), wname.end());
        size_t dash = name.find('-');
        if (dash != std::string::npos) name = name.substr(0, dash);
        for (auto& c : name) c = (char)std::tolower((unsigned char)c);
        return name;
    }
    return "en";
#else
    const char* lang = std::getenv("LANG");
    if (!lang) return "en";
    std::string s(lang);
    size_t underscore = s.find('_');
    if (underscore != std::string::npos) s = s.substr(0, underscore);
    for (auto& c : s) c = (char)std::tolower((unsigned char)c);
    return s;
#endif
}

} // namespace win