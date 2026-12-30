#pragma once

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdio>
#include <ctime>
#include <string>
#include <utility>
#include <vector>

namespace win::tools {

struct HistoryEntryInfo {
    std::string label;
    std::string time;
};

struct WorkspaceHistoryView {
    std::string workspaceName;
    bool canUndo = false;
    bool canRedo = false;
    std::vector<HistoryEntryInfo> undoEntries; // Du plus ancien au plus récent
    std::vector<HistoryEntryInfo> redoEntries; // Du plus proche au plus éloigné
};

inline std::string currentHistoryTimestamp() {
    const auto now = std::chrono::system_clock::now();
    const std::time_t tt = std::chrono::system_clock::to_time_t(now);
    std::tm tmBuf{};
#if defined(_WIN32)
    localtime_s(&tmBuf, &tt);
#else
    localtime_r(&tt, &tmBuf);
#endif
    char buffer[16]{};
    std::snprintf(buffer, sizeof(buffer), "%02d:%02d:%02d",
                  tmBuf.tm_hour, tmBuf.tm_min, tmBuf.tm_sec);
    return buffer;
}

template <typename State>
class LabeledHistory {
public:
    static constexpr std::size_t MaxEntries = 50;

    bool canUndo() const noexcept { return !m_undo.empty(); }
    bool canRedo() const noexcept { return !m_redo.empty(); }
    std::size_t undoCount() const noexcept { return m_undo.size(); }
    std::size_t redoCount() const noexcept { return m_redo.size(); }

    void clear() {
        m_undo.clear();
        m_redo.clear();
    }

    void push(const State& beforeState, std::string label = "Modification") {
        if (m_undo.size() >= MaxEntries) {
            m_undo.erase(m_undo.begin());
        }
        Item item;
        item.state = beforeState;
        item.info.label = label.empty() ? "Modification" : std::move(label);
        item.info.time = currentHistoryTimestamp();
        m_undo.push_back(std::move(item));
        m_redo.clear();
    }

    bool undo(const State& current, State& restored) {
        if (m_undo.empty()) return false;
        Item target = std::move(m_undo.back());
        m_undo.pop_back();
        Item redoItem;
        redoItem.state = current;
        redoItem.info = target.info;
        m_redo.push_back(std::move(redoItem));
        restored = std::move(target.state);
        return true;
    }

    bool redo(const State& current, State& restored) {
        if (m_redo.empty()) return false;
        Item target = std::move(m_redo.back());
        m_redo.pop_back();
        Item undoItem;
        undoItem.state = current;
        undoItem.info = target.info;
        m_undo.push_back(std::move(undoItem));
        restored = std::move(target.state);
        return true;
    }

    // Revenir directement à l'entrée d'index `idx` dans undoEntries() (0 = plus ancienne).
    bool jumpToUndo(std::size_t idx, const State& current, State& restored) {
        if (idx >= m_undo.size()) return false;
        State working = current;
        const std::size_t steps = m_undo.size() - idx;
        bool ok = false;
        for (std::size_t i = 0; i < steps; ++i) {
            State prev{};
            if (!undo(working, prev)) break;
            working = std::move(prev);
            ok = true;
        }
        if (ok) restored = std::move(working);
        return ok;
    }

    // Réappliquer directement jusqu'à l'entrée d'index `idx` dans redoEntries() (0 = plus proche).
    bool jumpToRedo(std::size_t idx, const State& current, State& restored) {
        if (idx >= m_redo.size()) return false;
        State working = current;
        const std::size_t steps = idx + 1;
        bool ok = false;
        for (std::size_t i = 0; i < steps; ++i) {
            State next{};
            if (!redo(working, next)) break;
            working = std::move(next);
            ok = true;
        }
        if (ok) restored = std::move(working);
        return ok;
    }

    std::vector<HistoryEntryInfo> undoEntries() const {
        std::vector<HistoryEntryInfo> out;
        out.reserve(m_undo.size());
        for (const auto& it : m_undo) out.push_back(it.info);
        return out;
    }

    std::vector<HistoryEntryInfo> redoEntries() const {
        std::vector<HistoryEntryInfo> out;
        out.reserve(m_redo.size());
        for (auto it = m_redo.rbegin(); it != m_redo.rend(); ++it) {
            out.push_back(it->info);
        }
        return out;
    }

    WorkspaceHistoryView makeView(std::string workspaceName) const {
        WorkspaceHistoryView view;
        view.workspaceName = std::move(workspaceName);
        view.canUndo = canUndo();
        view.canRedo = canRedo();
        view.undoEntries = undoEntries();
        view.redoEntries = redoEntries();
        return view;
    }

private:
    struct Item {
        State state{};
        HistoryEntryInfo info;
    };

    std::vector<Item> m_undo;
    std::vector<Item> m_redo;
};

} // namespace win::tools
