// win/Utils/VariableStore.hpp
// Variables nommees (bool, int, float, texte) partagees par les dialogues, les quetes,
// les evenements et l'etat du monde. Une cle a UN SEUL type : l'ecrire avec un autre
// type remplace la valeur. Serialisation JSON et INI.
#pragma once
#include <nlohmann/json.hpp>
#include <SimpleIni.h>
#include <cstdlib>
#include <functional>
#include <map>
#include <string>
#include <unordered_map>
#include <variant>
#include <vector>

namespace win {

class VariableStore {
public:
    using Variable = std::variant<bool, int, float, std::string>;
    using Listener = std::function<void(const std::string& key)>;
    enum class LoadMode { Merge, Replace };

protected:
    std::unordered_map<std::string, Variable> m_variables;

private:
    Listener m_onChanged;                 // abonne historique (setOnChanged)
    std::map<int, Listener> m_listeners;  // abonnes multiples
    int m_nextListener = 1;

    void notify(const std::string& key) const {
        // copies : un abonne peut se desabonner pendant l'appel
        const Listener main = m_onChanged;
        const auto listeners = m_listeners;
        if (main) main(key);
        for (const auto& [id, fn] : listeners) if (fn) fn(key);
    }
    void assign(const std::string& key, Variable value) {
        auto it = m_variables.find(key);
        if (it != m_variables.end() && it->second == value) return;
        m_variables[key] = std::move(value);
        notify(key);
    }
    template <typename T>
    const T* find(const std::string& key) const {
        auto it = m_variables.find(key);
        return it == m_variables.end() ? nullptr : std::get_if<T>(&it->second);
    }
    template <typename T>
    T read(const std::string& key, const T& fallback) const {
        const T* v = find<T>(key);
        return v ? *v : fallback;
    }

public:
    virtual ~VariableStore() = default;

    void setBool(const std::string& k, bool v) { assign(k, Variable(std::in_place_type<bool>, v)); }
    void setInt(const std::string& k, int v) { assign(k, Variable(std::in_place_type<int>, v)); }
    void setFloat(const std::string& k, float v) { assign(k, Variable(std::in_place_type<float>, v)); }
    void setString(const std::string& k, const std::string& v) { assign(k, Variable(std::in_place_type<std::string>, v)); }

    // Ajoute a une valeur numerique sans changer son type (un float reste float).
    int addInt(const std::string& k, int delta) {
        if (const float* f = find<float>(k)) { setFloat(k, *f + delta); return static_cast<int>(getFloat(k)); }
        setInt(k, static_cast<int>(number(k)) + delta);
        return getInt(k);
    }

    // Lectures strictes : valeur par defaut si la cle est absente ou d'un autre type.
    bool getBool(const std::string& k, bool d = false) const { return read<bool>(k, d); }
    int getInt(const std::string& k, int d = 0) const { return read<int>(k, d); }
    float getFloat(const std::string& k, float d = 0.f) const { return read<float>(k, d); }
    std::string getString(const std::string& k, const std::string& d = "") const { return read<std::string>(k, d); }

    bool hasBool(const std::string& k) const { return find<bool>(k) != nullptr; }
    bool hasInt(const std::string& k) const { return find<int>(k) != nullptr; }
    bool hasFloat(const std::string& k) const { return find<float>(k) != nullptr; }
    bool hasString(const std::string& k) const { return find<std::string>(k) != nullptr; }
    bool has(const std::string& k) const { return m_variables.count(k) > 0; }
    size_t size() const { return m_variables.size(); }

    // Lecture numerique d'un int, float ou bool.
    double number(const std::string& k, double d = 0.0) const {
        if (const int* i = find<int>(k)) return *i;
        if (const float* f = find<float>(k)) return *f;
        if (const bool* b = find<bool>(k)) return *b ? 1.0 : 0.0;
        return d;
    }

    void remove(const std::string& k) { if (m_variables.erase(k)) notify(k); }

    // notifyListeners : signale chaque cle supprimee.
    virtual void clear(bool notifyListeners = false) {
        std::vector<std::string> keys;
        if (notifyListeners)
            for (const auto& [k, v] : m_variables) keys.push_back(k);
        m_variables.clear();
        for (const auto& k : keys) notify(k);
    }

    void setOnChanged(Listener cb) { m_onChanged = std::move(cb); }
    int subscribe(Listener cb) { m_listeners[m_nextListener] = std::move(cb); return m_nextListener++; }
    void unsubscribe(int id) { m_listeners.erase(id); }

    // Meme format JSON qu'avant : {"bools":{}, "ints":{}, "floats":{}, "strings":{}}
    nlohmann::json toJson() const {
        nlohmann::json j = {{"bools", nlohmann::json::object()}, {"ints", nlohmann::json::object()},
                            {"floats", nlohmann::json::object()}, {"strings", nlohmann::json::object()}};
        for (const auto& [k, v] : m_variables) {
            if (const auto* b = std::get_if<bool>(&v)) j["bools"][k] = *b;
            else if (const auto* i = std::get_if<int>(&v)) j["ints"][k] = *i;
            else if (const auto* f = std::get_if<float>(&v)) j["floats"][k] = *f;
            else j["strings"][k] = std::get<std::string>(v);
        }
        return j;
    }
    // Ancienne sauvegarde avec une cle en double : int > float > texte > bool.
    void fromJson(const nlohmann::json& j, LoadMode mode = LoadMode::Merge) {
        if (!j.is_object()) return;
        if (mode == LoadMode::Replace) clear();
        std::unordered_map<std::string, Variable> loaded;
        if (j.contains("bools"))
            for (auto& [k, v] : j["bools"].items()) if (v.is_boolean()) loaded[k] = v.get<bool>();
        if (j.contains("strings"))
            for (auto& [k, v] : j["strings"].items()) if (v.is_string()) loaded[k] = v.get<std::string>();
        if (j.contains("floats"))
            for (auto& [k, v] : j["floats"].items()) if (v.is_number()) loaded[k] = v.get<float>();
        if (j.contains("ints"))
            for (auto& [k, v] : j["ints"].items()) if (v.is_number()) loaded[k] = v.get<int>();
        for (auto& [k, v] : loaded) assign(k, std::move(v));
    }
    // INI : le type est prefixe dans la valeur ("i:10") pour survivre a l'aller-retour.
    void toIni(CSimpleIniA& ini, const std::string& section) const {
        for (const auto& [k, v] : m_variables) {
            std::string out;
            if (const auto* b = std::get_if<bool>(&v)) out = *b ? "b:1" : "b:0";
            else if (const auto* i = std::get_if<int>(&v)) out = "i:" + std::to_string(*i);
            else if (const auto* f = std::get_if<float>(&v)) out = "f:" + std::to_string(*f);
            else out = "s:" + std::get<std::string>(v);
            ini.SetValue(section.c_str(), k.c_str(), out.c_str());
        }
    }
    void fromIni(CSimpleIniA& ini, const std::string& section, LoadMode mode = LoadMode::Merge) {
        if (mode == LoadMode::Replace) clear();
        CSimpleIniA::TNamesDepend keys;
        ini.GetAllKeys(section.c_str(), keys);
        for (const auto& key : keys) {
            const std::string k = key.pItem;
            const std::string v = ini.GetValue(section.c_str(), key.pItem, "");
            if (v.size() >= 2 && v[1] == ':' && std::string("bifs").find(v[0]) != std::string::npos) {
                const std::string body = v.substr(2);
                if (v[0] == 'b') setBool(k, body == "1");
                else if (v[0] == 'i') setInt(k, std::atoi(body.c_str()));
                else if (v[0] == 'f') setFloat(k, static_cast<float>(std::atof(body.c_str())));
                else setString(k, body);
                continue;
            }
            // Anciennes sauvegardes (sans prefixe) : type deduit de la valeur complete.
            char* end = nullptr;
            if (v == "true" || v == "false") { setBool(k, v == "true"); continue; }
            const long i = std::strtol(v.c_str(), &end, 10);
            if (!v.empty() && *end == '\0') { setInt(k, static_cast<int>(i)); continue; }
            const double f = std::strtod(v.c_str(), &end);
            if (!v.empty() && *end == '\0') { setFloat(k, static_cast<float>(f)); continue; }
            setString(k, v);
        }
    }
};

}  // namespace win
