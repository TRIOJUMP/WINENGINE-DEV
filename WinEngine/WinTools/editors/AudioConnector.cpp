#include "AudioConnector.hpp"

#include <imgui.h>
#include <nlohmann/json.hpp>

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <fstream>

namespace win::tools {
namespace {

constexpr const char* kCategoryLabels[] = {
    "Music", "SFX", "Voice", "UI", "Ambient"
};
constexpr win::SoundCategory kCategories[] = {
    win::SoundCategory::Music,
    win::SoundCategory::SFX,
    win::SoundCategory::Voice,
    win::SoundCategory::UI,
    win::SoundCategory::Ambient
};
constexpr const char* kFilterLabels[] = {
    "All", "Music", "SFX", "Voice", "UI", "Ambient"
};
constexpr const char* kEffectLabels[] = {
    "None", "Lowpass", "Highpass", "Bandpass", "Reverb", "Delay", "Echo",
    "Flanger", "Chorus", "Underwater", "Phone", "Distortion", "Tremolo",
    "Bitcrusher", "Robot", "AutoWah", "BassBoost"
};

template <std::size_t N>
void copyStr(std::array<char, N>& buf, const std::string& text) {
    std::snprintf(buf.data(), buf.size(), "%s", text.c_str());
}

std::string toLower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
}

int categoryToCombo(win::SoundCategory cat) {
    for (int i = 0; i < 5; ++i) {
        if (kCategories[i] == cat) {
            return i;
        }
    }
    return 1;
}

bool setErr(std::string* error, const std::string& msg) {
    if (error) {
        *error = msg;
    }
    return false;
}

} // namespace

const char* soundCategoryName(win::SoundCategory category) {
    switch (category) {
    case win::SoundCategory::Master: return "Master";
    case win::SoundCategory::Music: return "Music";
    case win::SoundCategory::SFX: return "SFX";
    case win::SoundCategory::Voice: return "Voice";
    case win::SoundCategory::UI: return "UI";
    case win::SoundCategory::Ambient: return "Ambient";
    case win::SoundCategory::Count: break;
    }
    return "SFX";
}

const char* audioEffectName(win::AudioEffectType effect) {
    const int idx = static_cast<int>(effect);
    if (idx >= 0 && idx < 17) {
        return kEffectLabels[idx];
    }
    return "None";
}

nlohmann::json AudioBankEntry::toJson() const {
    return {
        {"id", id},
        {"file_path", filePath},
        {"category", soundCategoryName(category)},
        {"volume", volume},
        {"pitch", pitch},
        {"pan", pan},
        {"loop", loop},
        {"has_loop_points", hasLoopPoints},
        {"loop_start", loopStart},
        {"loop_end", loopEnd},
        {"effect", static_cast<int>(effect)},
        {"effect_mix", effectMix}
    };
}

bool AudioBankEntry::fromJson(const nlohmann::json& j, std::string* error) {
    try {
        AudioBankEntry parsed;
        parsed.id = j.at("id").get<std::string>();
        parsed.filePath = j.value("file_path", std::string{});
        const std::string cat = j.value("category", std::string{"SFX"});
        if (cat == "Music") parsed.category = win::SoundCategory::Music;
        else if (cat == "Voice") parsed.category = win::SoundCategory::Voice;
        else if (cat == "UI") parsed.category = win::SoundCategory::UI;
        else if (cat == "Ambient") parsed.category = win::SoundCategory::Ambient;
        else parsed.category = win::SoundCategory::SFX;

        parsed.volume = std::clamp(j.value("volume", 1.0f), 0.0f, 2.0f);
        parsed.pitch = std::clamp(j.value("pitch", 1.0f), 0.1f, 4.0f);
        parsed.pan = std::clamp(j.value("pan", 0.0f), -1.0f, 1.0f);
        parsed.loop = j.value("loop", false);
        parsed.hasLoopPoints = j.value("has_loop_points", false);
        parsed.loopStart = std::max(0.0f, j.value("loop_start", 0.0f));
        parsed.loopEnd = std::max(0.0f, j.value("loop_end", 0.0f));
        const int eff = j.value("effect", 0);
        parsed.effect = (eff >= 0 && eff < 17)
            ? static_cast<win::AudioEffectType>(eff)
            : win::AudioEffectType::None;
        parsed.effectMix = std::clamp(j.value("effect_mix", 0.5f), 0.0f, 1.0f);

        if (parsed.id.empty()) {
            return setErr(error, "Audio bank entry id cannot be empty");
        }
        *this = std::move(parsed);
        return true;
    } catch (const std::exception& ex) {
        return setErr(error, std::string("Invalid audio bank entry: ") + ex.what());
    }
}

bool AudioBankDocument::validate(std::string* error) const {
    if (name.empty()) {
        return setErr(error, "Audio bank name cannot be empty");
    }
    for (std::size_t i = 0; i < entries.size(); ++i) {
        if (entries[i].id.empty()) {
            return setErr(error, "Audio entry id cannot be empty");
        }
        for (std::size_t j = i + 1; j < entries.size(); ++j) {
            if (entries[i].id == entries[j].id) {
                return setErr(error, "Duplicate audio entry id: " + entries[i].id);
            }
        }
    }
    return true;
}

nlohmann::json AudioBankDocument::toJson() const {
    nlohmann::json arr = nlohmann::json::array();
    for (const auto& e : entries) {
        arr.push_back(e.toJson());
    }
    return {
        {"format", "wintools.audiobank"},
        {"version", CurrentVersion},
        {"name", name},
        {"entries", std::move(arr)}
    };
}

bool AudioBankDocument::fromJson(const nlohmann::json& j, std::string* error) {
    try {
        if (j.at("format").get<std::string>() != "wintools.audiobank") {
            return setErr(error, "Unsupported audio bank format");
        }
        if (j.at("version").get<int>() != CurrentVersion) {
            return setErr(error, "Unsupported audio bank version");
        }
        AudioBankDocument parsed;
        parsed.name = j.value("name", std::string{"AudioBank"});
        if (j.contains("entries") && j["entries"].is_array()) {
            for (const auto& item : j["entries"]) {
                AudioBankEntry entry;
                if (!entry.fromJson(item, error)) {
                    return false;
                }
                parsed.entries.push_back(std::move(entry));
            }
        }
        if (!parsed.validate(error)) {
            return false;
        }
        *this = std::move(parsed);
        return true;
    } catch (const std::exception& ex) {
        return setErr(error, std::string("Invalid audio bank document: ") + ex.what());
    }
}

bool AudioBankDocument::load(const std::filesystem::path& path, std::string* error) {
    if (error) error->clear();
    std::ifstream in(path);
    if (!in) {
        return setErr(error, "Cannot open audio bank: " + path.u8string());
    }
    try {
        nlohmann::json j;
        in >> j;
        return fromJson(j, error);
    } catch (const std::exception& ex) {
        return setErr(error, std::string("Cannot parse audio bank: ") + ex.what());
    }
}

bool AudioBankDocument::save(const std::filesystem::path& path, std::string* error) const {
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
        return setErr(error, "Cannot write audio bank: " + path.u8string());
    }
    out << toJson().dump(2) << '\n';
    if (!out) {
        return setErr(error, "Failed while writing audio bank: " + path.u8string());
    }
    return true;
}

const AudioBankEntry* AudioBankDocument::find(const std::string& id) const {
    for (const auto& e : entries) {
        if (e.id == id) return &e;
    }
    return nullptr;
}

AudioBankEntry* AudioBankDocument::find(const std::string& id) {
    for (auto& e : entries) {
        if (e.id == id) return &e;
    }
    return nullptr;
}

std::vector<std::string> AudioBankDocument::getIds(int categoryFilter) const {
    std::vector<std::string> ids;
    ids.reserve(entries.size());
    for (const auto& e : entries) {
        if (categoryFilter > 0 && categoryFilter <= 5 &&
            e.category != kCategories[categoryFilter - 1]) {
            continue;
        }
        ids.push_back(e.id);
    }
    return ids;
}

std::filesystem::path AudioBankDocument::resolvePath(
    const AudioBankEntry& entry, const std::filesystem::path& bankPath) const {
    std::filesystem::path p = std::filesystem::u8path(entry.filePath);
    if (p.is_relative() && !bankPath.empty()) {
        return bankPath.parent_path() / p;
    }
    return p;
}

// =========================================================================
// AudioConnectorWorkspace
// =========================================================================

void AudioConnectorWorkspace::bindAudioManager(win::AudioManager* audio) {
    m_audio = audio;
    copyStr(m_bankName, m_document.name);
}

void AudioConnectorWorkspace::newBank() {
    stopAll();
    m_document = {};
    m_bankPath.clear();
    m_selectedIndex = -1;
    m_lastSelected = -1;
    m_dirty = false;
    copyStr(m_bankName, m_document.name);
    m_editId.fill('\0');
    m_editPath.fill('\0');
    m_status = "Nouvelle banque audio prête (ajoutez vos fichiers WAV/OGG/FLAC/MP3).";
}

bool AudioConnectorWorkspace::loadBank(const std::filesystem::path& path, std::string* error) {
    AudioBankDocument loaded;
    if (!loaded.load(path, error)) {
        m_status = error ? *error : "Impossible de charger la banque audio.";
        return false;
    }
    stopAll();
    m_document = std::move(loaded);
    m_bankPath = path;
    m_selectedIndex = m_document.entries.empty() ? -1 : 0;
    m_lastSelected = -1;
    m_dirty = false;
    copyStr(m_bankName, m_document.name);
    syncBuffersFromSelection();
    m_status = "Banque audio chargée : " + path.filename().u8string();
    return true;
}

bool AudioConnectorWorkspace::saveBank(std::string* error) {
    if (m_bankPath.empty()) {
        return setErr(error, "Utilisez 'Enregistrer sous...' pour choisir le chemin de la banque.");
    }
    return saveBankAs(m_bankPath, error);
}

bool AudioConnectorWorkspace::saveBankAs(const std::filesystem::path& path, std::string* error) {
    if (!m_document.save(path, error)) {
        m_status = error ? *error : "Échec de sauvegarde de la banque audio.";
        return false;
    }
    m_bankPath = path;
    m_dirty = false;
    m_status = "Banque audio sauvegardée : " + path.filename().u8string();
    return true;
}

std::string AudioConnectorWorkspace::makeUniqueId(const std::string& base) const {
    std::string clean = base.empty() ? "sound" : base;
    for (char& c : clean) {
        if (c == ' ') c = '_';
    }
    if (!m_document.find(clean)) {
        return clean;
    }
    for (int i = 2; i < 9999; ++i) {
        const std::string candidate = clean + "_" + std::to_string(i);
        if (!m_document.find(candidate)) {
            return candidate;
        }
    }
    return clean + "_x";
}

bool AudioConnectorWorkspace::addReference(
    const std::filesystem::path& audioFile,
    win::SoundCategory category,
    std::string* error) {
    if (audioFile.empty()) {
        return setErr(error, "Chemin audio vide.");
    }
    AudioBankEntry entry;
    entry.id = makeUniqueId(audioFile.stem().u8string());
    entry.category = category;
    entry.loop = (category == win::SoundCategory::Music ||
                  category == win::SoundCategory::Ambient);

    if (!m_bankPath.empty()) {
        std::error_code ec;
        const auto rel = std::filesystem::relative(audioFile, m_bankPath.parent_path(), ec);
        entry.filePath = (!ec && !rel.empty()) ? rel.u8string() : audioFile.u8string();
    } else {
        entry.filePath = audioFile.u8string();
    }

    m_document.entries.push_back(std::move(entry));
    m_selectedIndex = static_cast<int>(m_document.entries.size()) - 1;
    m_lastSelected = -1;
    m_dirty = true;
    syncBuffersFromSelection();
    m_status = "Référence ajoutée : " + m_document.entries.back().id +
               " (fichier source non modifié).";
    return true;
}

bool AudioConnectorWorkspace::ensureLoadedInManager(
    const AudioBankEntry& entry, std::string* error) {
    if (!m_audio) {
        return setErr(error, "AudioManager non initialisé.");
    }
    if (!m_audio->isInitialized() && !m_audio->initialize()) {
        return setErr(error, "Impossible d'initialiser AudioManager.");
    }
    const auto resolved = m_document.resolvePath(entry, m_bankPath);
    if (!std::filesystem::exists(resolved)) {
        return setErr(error, "Fichier audio introuvable : " + resolved.u8string());
    }
    if (m_audio->isLoaded(entry.id)) {
        m_audio->unload(entry.id);
    }
    const bool ok = (entry.category == win::SoundCategory::Music)
        ? m_audio->loadMusic(entry.id, resolved.u8string())
        : m_audio->loadSound(entry.id, resolved.u8string());
    if (!ok) {
        return setErr(error, "Échec de chargement audio via AudioManager : " + resolved.u8string());
    }
    applyRuntimeParams(entry);
    return true;
}

void AudioConnectorWorkspace::applyRuntimeParams(const AudioBankEntry& entry) {
    if (!m_audio || !m_audio->isLoaded(entry.id)) {
        return;
    }
    m_audio->setVolume(entry.id, entry.volume);
    m_audio->setPitch(entry.id, entry.pitch);
    m_audio->setPan(entry.id, entry.pan);
    m_audio->setLooping(entry.id, entry.loop);
    if (entry.hasLoopPoints && entry.loopEnd > entry.loopStart) {
        m_audio->setLoopPoints(entry.id, entry.loopStart, entry.loopEnd);
    }
    m_audio->clearEffects(entry.id);
    if (entry.effect != win::AudioEffectType::None) {
        m_audio->addEffect(entry.id, entry.effect, entry.effectMix);
    }
}

void AudioConnectorWorkspace::playPreview(const std::string& id) {
    const AudioBankEntry* entry = m_document.find(id);
    if (!entry) {
        m_status = "Son introuvable dans la banque : " + id;
        return;
    }
    std::string error;
    if (!ensureLoadedInManager(*entry, &error)) {
        m_status = error;
        return;
    }
    if (entry->category == win::SoundCategory::Music) {
        m_audio->playMusic(entry->id, entry->volume, entry->loop);
    } else {
        m_audio->play(entry->id, entry->volume, entry->loop);
    }
    m_status = "Lecture : " + entry->id;
}

void AudioConnectorWorkspace::stopPreview(const std::string& id) {
    if (m_audio && m_audio->isLoaded(id)) {
        m_audio->stop(id);
    }
}

void AudioConnectorWorkspace::stopAll() {
    if (m_audio && m_audio->isInitialized()) {
        m_audio->stopAll();
    }
}

void AudioConnectorWorkspace::update() {
    if (m_audio && m_audio->isInitialized()) {
        m_audio->update();
    }
}

void AudioConnectorWorkspace::syncBuffersFromSelection() {
    if (m_selectedIndex >= 0 &&
        m_selectedIndex < static_cast<int>(m_document.entries.size())) {
        const auto& e = m_document.entries[static_cast<std::size_t>(m_selectedIndex)];
        copyStr(m_editId, e.id);
        copyStr(m_editPath, e.filePath);
        m_lastSelected = m_selectedIndex;
    } else {
        m_editId.fill('\0');
        m_editPath.fill('\0');
        m_lastSelected = -1;
    }
}

void AudioConnectorWorkspace::renderUi() {
    const float topInset = m_topInset >= 0.f ? m_topInset : ImGui::GetFrameHeight();
    const ImVec2 avail = ImGui::GetIO().DisplaySize;
    const float barHeight = 46.f;

    ImGui::SetNextWindowPos(ImVec2(0.f, topInset), ImGuiCond_Always);
    ImGui::SetNextWindowSize(ImVec2(avail.x, std::max(100.f, avail.y - topInset)), ImGuiCond_Always);
    if (!ImGui::Begin("Connecteur Audio (WinEngine AudioManager)", nullptr,
                      ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoMove |
                      ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse |
                      ImGuiWindowFlags_NoSavedSettings)) {
        ImGui::End();
        return;
    }

    // Header bar
    ImGui::TextUnformatted("BANQUE AUDIO  |  Connecteur WinEngine AudioManager");
    ImGui::SameLine();
    ImGui::TextDisabled("(Référence vos fichiers WAV/OGG/FLAC/MP3 sans les modifier)");
    ImGui::SetNextItemWidth(180.f);
    if (ImGui::InputText("Nom banque", m_bankName.data(), m_bankName.size())) {
        m_document.name = m_bankName.data();
        m_dirty = true;
    }
    ImGui::SameLine();
    if (ImGui::Button("Nouvelle")) newBank();
    ImGui::SameLine();
    if (ImGui::Button("Ouvrir banque...") && m_filePicker) {
        std::string err;
        if (auto p = m_filePicker(false, "audiobank", m_bankPath, &err)) {
            loadBank(*p, &err);
        } else if (!err.empty()) {
            m_status = err;
        }
    }
    ImGui::SameLine();
    if (ImGui::Button("Sauvegarder")) {
        std::string err;
        if (m_bankPath.empty() && m_filePicker) {
            if (auto p = m_filePicker(true, "audiobank",
                                      std::filesystem::path(m_document.name + ".audiobank.json"), &err)) {
                saveBankAs(*p, &err);
            }
        } else if (!saveBank(&err) && !err.empty()) {
            m_status = err;
        }
    }
    ImGui::SameLine();
    if (ImGui::Button("Tout arrêter")) stopAll();
    ImGui::Separator();

    const float contentHeight = std::max(120.f, ImGui::GetContentRegionAvail().y - barHeight);
    const float leftWidth = std::clamp(avail.x * 0.34f, 260.f, 440.f);

    // Left: bank list
    ImGui::BeginChild("audio-list", ImVec2(leftWidth, contentHeight), true);
    ImGui::SetNextItemWidth(-1.f);
    ImGui::InputTextWithHint("##search", "Filtrer par ID...", m_search.data(), m_search.size());
    ImGui::SetNextItemWidth(140.f);
    ImGui::Combo("Catégorie", &m_categoryFilter, kFilterLabels, 6);

    ImGui::Separator();
    ImGui::SetNextItemWidth(120.f);
    ImGui::Combo("##addcat", &m_addCategory, kCategoryLabels, 5);
    ImGui::SameLine();
    if (ImGui::Button("Ajouter fichier audio...") && m_filePicker) {
        std::string err;
        if (auto p = m_filePicker(false, "audio", m_bankPath.parent_path(), &err)) {
            addReference(*p, kCategories[m_addCategory], &err);
        } else if (!err.empty()) {
            m_status = err;
        }
    }
    ImGui::Separator();

    const std::string needle = toLower(m_search.data());
    if (m_document.entries.empty()) {
        ImGui::TextDisabled("Aucune référence audio.\nAjoutez un fichier créé dans votre DAW / logiciel audio.");
    }
    for (std::size_t i = 0; i < m_document.entries.size(); ++i) {
        const auto& e = m_document.entries[i];
        if (m_categoryFilter > 0 && e.category != kCategories[m_categoryFilter - 1]) {
            continue;
        }
        if (!needle.empty() && toLower(e.id).find(needle) == std::string::npos) {
            continue;
        }
        ImGui::PushID(static_cast<int>(i));
        const bool isPlaying = m_audio && m_audio->isLoaded(e.id) && m_audio->isPlaying(e.id);
        const std::string label = std::string(isPlaying ? "> " : "  ") + e.id +
                                  "  [" + soundCategoryName(e.category) + "]";
        if (ImGui::Selectable(label.c_str(), m_selectedIndex == static_cast<int>(i))) {
            m_selectedIndex = static_cast<int>(i);
            syncBuffersFromSelection();
        }
        ImGui::PopID();
    }
    ImGui::EndChild();

    ImGui::SameLine();

    // Right: runtime AudioManager inspector
    ImGui::BeginChild("audio-inspector", ImVec2(0.f, contentHeight), true);
    if (m_selectedIndex >= 0 &&
        m_selectedIndex < static_cast<int>(m_document.entries.size())) {
        if (m_lastSelected != m_selectedIndex) {
            syncBuffersFromSelection();
        }
        auto& e = m_document.entries[static_cast<std::size_t>(m_selectedIndex)];
        const bool playing = m_audio && m_audio->isLoaded(e.id) && m_audio->isPlaying(e.id);

        if (ImGui::Button(playing ? "Rejouer" : "Lire")) {
            playPreview(e.id);
        }
        ImGui::SameLine();
        if (ImGui::Button("Stop")) {
            stopPreview(e.id);
        }
        ImGui::SameLine();
        if (ImGui::Button("Supprimer référence")) {
            stopPreview(e.id);
            m_document.entries.erase(m_document.entries.begin() + m_selectedIndex);
            m_selectedIndex = m_document.entries.empty()
                ? -1
                : std::min(m_selectedIndex, static_cast<int>(m_document.entries.size()) - 1);
            m_lastSelected = -1;
            m_dirty = true;
            syncBuffersFromSelection();
            ImGui::EndChild();
            ImGui::Separator();
            ImGui::TextWrapped("%s", m_status.c_str());
            ImGui::End();
            return;
        }

        if (m_audio && m_audio->isLoaded(e.id)) {
            const float dur = m_audio->getSoundDuration(e.id);
            const float pos = m_audio->getSoundPosition(e.id);
            if (dur > 0.f) {
                ImGui::ProgressBar(std::clamp(pos / dur, 0.f, 1.f), ImVec2(-1.f, 18.f));
                ImGui::Text("Position : %.2fs / %.2fs", pos, dur);
            }
            const float peak = m_audio->getPeakLevel();
            ImGui::ProgressBar(std::clamp(peak, 0.f, 1.f), ImVec2(220.f, 10.f), "Peak");
        }

        ImGui::Separator();
        ImGui::TextUnformatted("Référence & Identifiant (utilisé par Entité / FightingCharacter)");
        if (ImGui::InputText("ID Audio", m_editId.data(), m_editId.size())) {
            const std::string newId = m_editId.data();
            if (!newId.empty()) {
                e.id = newId;
                m_dirty = true;
            }
        }
        if (ImGui::InputText("Chemin source", m_editPath.data(), m_editPath.size())) {
            e.filePath = m_editPath.data();
            m_dirty = true;
        }
        int catIdx = categoryToCombo(e.category);
        if (ImGui::Combo("Catégorie", &catIdx, kCategoryLabels, 5)) {
            e.category = kCategories[catIdx];
            m_dirty = true;
        }

        ImGui::Separator();
        ImGui::TextUnformatted("Paramètres runtime WinEngine AudioManager");
        bool changed = false;
        changed |= ImGui::SliderFloat("Volume", &e.volume, 0.0f, 1.5f, "%.2f");
        changed |= ImGui::SliderFloat("Pitch", &e.pitch, 0.25f, 2.5f, "%.2f");
        changed |= ImGui::SliderFloat("Pan (L/R)", &e.pan, -1.0f, 1.0f, "%.2f");
        changed |= ImGui::Checkbox("Boucler (loop)", &e.loop);
        if (e.loop) {
            changed |= ImGui::Checkbox("Utiliser points de boucle (en secondes)", &e.hasLoopPoints);
            if (e.hasLoopPoints) {
                changed |= ImGui::DragFloat("Loop start (s)", &e.loopStart, 0.05f, 0.0f, 3600.0f, "%.2f");
                changed |= ImGui::DragFloat("Loop end (s)", &e.loopEnd, 0.05f, 0.0f, 3600.0f, "%.2f");
            }
        }
        ImGui::Separator();
        ImGui::TextUnformatted("Effet AudioManager");
        int effIdx = static_cast<int>(e.effect);
        if (ImGui::Combo("Effet", &effIdx, kEffectLabels, 17)) {
            e.effect = static_cast<win::AudioEffectType>(effIdx);
            changed = true;
        }
        if (e.effect != win::AudioEffectType::None) {
            changed |= ImGui::SliderFloat("Mix effet", &e.effectMix, 0.0f, 1.0f, "%.2f");
        }
        if (changed) {
            m_dirty = true;
            applyRuntimeParams(e);
        }

        ImGui::Spacing();
        ImGui::TextDisabled("Note : WinTools ne modifie ni ne découpe vos fichiers audio.\n"
                            "Faites le montage / mixage dans votre logiciel audio habituel.");
    } else {
        ImGui::TextDisabled("Sélectionnez une référence audio pour la tester et régler "
                            "ses paramètres runtime WinEngine.");
    }
    ImGui::EndChild();

    ImGui::Separator();
    ImGui::TextWrapped("%s", m_status.empty() ? "Prêt." : m_status.c_str());
    ImGui::End();
}

} // namespace win::tools
