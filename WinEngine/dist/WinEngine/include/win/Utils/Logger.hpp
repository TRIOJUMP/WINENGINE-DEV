#pragma once
#include <string>
#include <vector>
#include <fstream>
#include <iostream>
#include <chrono>
#include <iomanip>
#include <sstream>
#include <mutex>
#include <functional>
#include <filesystem>
#include <unordered_map>
#include <thread>
#include <atomic>

namespace fs = std::filesystem;

namespace win {

enum class LogLevel {
    Debug, Info, Warning, Error, Critical, Success
};

enum class LogCategory {
    General, Input, Render, Audio, Network, Physics, Entity, Scene, Save, Loading, UI, AI, Custom
};

struct LogEntry {
    LogLevel level;
    LogCategory category;
    std::string message;
    std::string timestamp;
    std::string file;
    std::string function;
    int line;
    std::thread::id threadId;

    std::string toString(bool withColors = false) const;
    std::string toJson() const;
};

using LogCallback = std::function<void(const LogEntry&)>;

struct LoggerConfig {
    std::string logDirectory = "logs/";
    std::string logFileName = "winengine.log";
    bool writeToFile = true;
    bool writeToConsole = true;
    size_t maxFileSizeMB = 10;
    int maxBackupFiles = 5;
    bool autoRotate = true;

    LogLevel minConsoleLevel = LogLevel::Debug;
    LogLevel minFileLevel = LogLevel::Debug;

    bool showTimestamp = true;
    bool showLevel = true;
    bool showCategory = true;
    bool showThreadId = false;
    bool showLocation = false;
    bool useColors = true;

    std::vector<LogCategory> enabledCategories;
    std::vector<LogLevel> enabledLevels;

    bool async = true;
    size_t bufferSize = 1000;
};

class Logger {
private:
    static Logger* m_instance;

    LoggerConfig m_config;

    std::ofstream m_fileStream;
    std::string m_currentLogPath;
    size_t m_currentFileSize = 0;

    std::vector<LogEntry> m_buffer;
    std::mutex m_bufferMutex;
    std::thread m_workerThread;
    std::atomic<bool> m_running{true};
    std::atomic<bool> m_flushRequested{false};

    std::vector<LogCallback> m_callbacks;
    std::mutex m_callbackMutex;

    std::unordered_map<LogCategory, bool> m_categoryEnabled;
    std::unordered_map<LogLevel, bool> m_levelEnabled;

    struct Stats {
        int debugCount = 0;
        int infoCount = 0;
        int warningCount = 0;
        int errorCount = 0;
        int criticalCount = 0;
        int successCount = 0;
        size_t totalBytesWritten = 0;
    } m_stats;

    mutable std::mutex m_statsMutex;  // mutable pour const

    Logger();
    ~Logger();

    void workerThread();
    void flushBuffer();
    void writeToFile(const LogEntry& entry);
    void writeToConsole(const LogEntry& entry);
    void rotateLogFile();
    std::string getTimestamp() const;
    bool shouldLog(LogLevel level, LogCategory category) const;
    void addToBuffer(const LogEntry& entry);

public:
    // Méthodes publiques pour le formatage
    std::string getLevelString(LogLevel level, bool withColors = false) const;
    std::string getCategoryString(LogCategory category) const;
    std::string getColorCode(LogLevel level) const;
    std::string getResetCode() const;
    const LoggerConfig& getConfig() const { return m_config; }  // const

    Logger(const Logger&) = delete;
    Logger& operator=(const Logger&) = delete;

    static Logger& get();

    void configure(const LoggerConfig& config);
    LoggerConfig& getMutableConfig() { return m_config; }  // non-const
    void reset();

    void log(LogLevel level, LogCategory category, const std::string& message,
             const std::string& file = "", const std::string& function = "", int line = 0);

    void debug(const std::string& message, LogCategory category = LogCategory::General);
    void info(const std::string& message, LogCategory category = LogCategory::General);
    void warning(const std::string& message, LogCategory category = LogCategory::General);
    void error(const std::string& message, LogCategory category = LogCategory::General);
    void critical(const std::string& message, LogCategory category = LogCategory::General);
    void success(const std::string& message, LogCategory category = LogCategory::General);

    void debugInput(const std::string& message) { debug(message, LogCategory::Input); }
    void infoInput(const std::string& message) { info(message, LogCategory::Input); }
    void warningInput(const std::string& message) { warning(message, LogCategory::Input); }
    void errorInput(const std::string& message) { error(message, LogCategory::Input); }

    void debugRender(const std::string& message) { debug(message, LogCategory::Render); }
    void infoRender(const std::string& message) { info(message, LogCategory::Render); }
    void warningRender(const std::string& message) { warning(message, LogCategory::Render); }
    void errorRender(const std::string& message) { error(message, LogCategory::Render); }

    void debugAudio(const std::string& message) { debug(message, LogCategory::Audio); }
    void infoAudio(const std::string& message) { info(message, LogCategory::Audio); }
    void warningAudio(const std::string& message) { warning(message, LogCategory::Audio); }
    void errorAudio(const std::string& message) { error(message, LogCategory::Audio); }

    void debugEntity(const std::string& message) { debug(message, LogCategory::Entity); }
    void infoEntity(const std::string& message) { info(message, LogCategory::Entity); }
    void warningEntity(const std::string& message) { warning(message, LogCategory::Entity); }
    void errorEntity(const std::string& message) { error(message, LogCategory::Entity); }

    void debugScene(const std::string& message) { debug(message, LogCategory::Scene); }
    void infoScene(const std::string& message) { info(message, LogCategory::Scene); }
    void warningScene(const std::string& message) { warning(message, LogCategory::Scene); }
    void errorScene(const std::string& message) { error(message, LogCategory::Scene); }

    void debugSave(const std::string& message) { debug(message, LogCategory::Save); }
    void infoSave(const std::string& message) { info(message, LogCategory::Save); }
    void warningSave(const std::string& message) { warning(message, LogCategory::Save); }
    void errorSave(const std::string& message) { error(message, LogCategory::Save); }

    void debugLoading(const std::string& message) { debug(message, LogCategory::Loading); }
    void infoLoading(const std::string& message) { info(message, LogCategory::Loading); }
    void warningLoading(const std::string& message) { warning(message, LogCategory::Loading); }
    void errorLoading(const std::string& message) { error(message, LogCategory::Loading); }

    void debugAI(const std::string& message) { debug(message, LogCategory::AI); }
    void infoAI(const std::string& message) { info(message, LogCategory::AI); }
    void warningAI(const std::string& message) { warning(message, LogCategory::AI); }
    void errorAI(const std::string& message) { error(message, LogCategory::AI); }

    void addCallback(LogCallback callback);
    void removeCallbacks();

    void enableCategory(LogCategory category, bool enable = true);
    void enableLevel(LogLevel level, bool enable = true);
    void enableAll();
    void disableAll();

    void printStats() const;
    Stats getStats() const { return m_stats; }
    void resetStats();

    void flush();
    void waitForPending();
    void shutdown();
};

} // namespace win

// Macros optionnelles
#define WIN_LOG_DEBUG(msg) win::Logger::get().debug(msg)
#define WIN_LOG_INFO(msg) win::Logger::get().info(msg)
#define WIN_LOG_WARNING(msg) win::Logger::get().warning(msg)
#define WIN_LOG_ERROR(msg) win::Logger::get().error(msg)
#define WIN_LOG_CRITICAL(msg) win::Logger::get().critical(msg)
#define WIN_LOG_SUCCESS(msg) win::Logger::get().success(msg)

#define WIN_LOG_INPUT(msg) win::Logger::get().infoInput(msg)
#define WIN_LOG_RENDER(msg) win::Logger::get().infoRender(msg)
#define WIN_LOG_AUDIO(msg) win::Logger::get().infoAudio(msg)
#define WIN_LOG_ENTITY(msg) win::Logger::get().infoEntity(msg)
#define WIN_LOG_SCENE(msg) win::Logger::get().infoScene(msg)
#define WIN_LOG_SAVE(msg) win::Logger::get().infoSave(msg)
#define WIN_LOG_LOADING(msg) win::Logger::get().infoLoading(msg)
