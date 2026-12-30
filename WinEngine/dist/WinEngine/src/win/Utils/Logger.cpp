#include <win/Utils/Logger.hpp>
#include <thread>
#include <chrono>
#include <ctime>
#include <algorithm>

namespace win {

Logger* Logger::m_instance = nullptr;

Logger::Logger() {
    if (!fs::exists(m_config.logDirectory)) {
        fs::create_directories(m_config.logDirectory);
    }

    if (m_config.async) {
        m_workerThread = std::thread(&Logger::workerThread, this);
    }

    info("=== WinEngine Logger Started ===");
    info("Log directory: " + m_config.logDirectory);
}

Logger::~Logger() {
    shutdown();
}

Logger& Logger::get() {
    if (!m_instance) {
        m_instance = new Logger();
    }
    return *m_instance;
}

void Logger::configure(const LoggerConfig& config) {
    std::lock_guard<std::mutex> lock(m_bufferMutex);

    m_config = config;

    if (!fs::exists(m_config.logDirectory)) {
        fs::create_directories(m_config.logDirectory);
    }

    m_categoryEnabled.clear();
    m_levelEnabled.clear();

    for (auto& cat : m_config.enabledCategories) {
        m_categoryEnabled[cat] = true;
    }

    for (auto& lvl : m_config.enabledLevels) {
        m_levelEnabled[lvl] = true;
    }

    rotateLogFile();
}

void Logger::reset() {
    LoggerConfig defaultConfig;
    configure(defaultConfig);
}

bool Logger::shouldLog(LogLevel level, LogCategory category) const {
    if (!m_levelEnabled.empty() && !m_levelEnabled.count(level)) {
        return false;
    }

    if (!m_categoryEnabled.empty() && !m_categoryEnabled.count(category)) {
        return false;
    }

    if (level < m_config.minConsoleLevel && level < m_config.minFileLevel) {
        return false;
    }

    return true;
}

void Logger::addToBuffer(const LogEntry& entry) {
    std::lock_guard<std::mutex> lock(m_bufferMutex);
    m_buffer.push_back(entry);

    if (m_buffer.size() >= m_config.bufferSize) {
        m_flushRequested = true;
    }
}

void Logger::log(LogLevel level, LogCategory category, const std::string& message,
                 const std::string& file, const std::string& function, int line) {
    if (!shouldLog(level, category)) return;

    {
        std::lock_guard<std::mutex> lock(m_statsMutex);
        switch (level) {
            case LogLevel::Debug: m_stats.debugCount++; break;
            case LogLevel::Info: m_stats.infoCount++; break;
            case LogLevel::Warning: m_stats.warningCount++; break;
            case LogLevel::Error: m_stats.errorCount++; break;
            case LogLevel::Critical: m_stats.criticalCount++; break;
            case LogLevel::Success: m_stats.successCount++; break;
        }
    }

    LogEntry entry;
    entry.level = level;
    entry.category = category;
    entry.message = message;
    entry.timestamp = getTimestamp();
    entry.file = file;
    entry.function = function;
    entry.line = line;
    entry.threadId = std::this_thread::get_id();

    addToBuffer(entry);
}

void Logger::debug(const std::string& message, LogCategory category) {
    log(LogLevel::Debug, category, message);
}

void Logger::info(const std::string& message, LogCategory category) {
    log(LogLevel::Info, category, message);
}

void Logger::warning(const std::string& message, LogCategory category) {
    log(LogLevel::Warning, category, message);
}

void Logger::error(const std::string& message, LogCategory category) {
    log(LogLevel::Error, category, message);
}

void Logger::critical(const std::string& message, LogCategory category) {
    log(LogLevel::Critical, category, message);
}

void Logger::success(const std::string& message, LogCategory category) {
    log(LogLevel::Success, category, message);
}

void Logger::workerThread() {
    while (m_running) {
        std::this_thread::sleep_for(std::chrono::milliseconds(100));

        if (m_flushRequested || !m_buffer.empty()) {
            flushBuffer();
        }
    }

    flushBuffer();
}

void Logger::flushBuffer() {
    std::vector<LogEntry> buffer;
    {
        std::lock_guard<std::mutex> lock(m_bufferMutex);
        buffer.swap(m_buffer);
        m_flushRequested = false;
    }

    for (const auto& entry : buffer) {
        if (m_config.writeToConsole) {
            writeToConsole(entry);
        }
        if (m_config.writeToFile) {
            writeToFile(entry);
        }

        std::vector<LogCallback> callbacks;
        {
            std::lock_guard<std::mutex> lock(m_callbackMutex);
            callbacks = m_callbacks;
        }
        for (const auto& callback : callbacks) {
            callback(entry);
        }
    }
}

void Logger::writeToConsole(const LogEntry& entry) {
    if (entry.level < m_config.minConsoleLevel) return;

    std::string output;
    if (m_config.useColors) {
        output = getColorCode(entry.level) + entry.toString(true) + getResetCode();
    } else {
        output = entry.toString(false);
    }

    if (entry.level == LogLevel::Error || entry.level == LogLevel::Critical) {
        std::cerr << output << std::endl;
    } else {
        std::cout << output << std::endl;
    }
}

void Logger::writeToFile(const LogEntry& entry) {
    if (entry.level < m_config.minFileLevel) return;

    if (!m_fileStream.is_open()) {
        rotateLogFile();
    }

    m_fileStream << entry.toString(false) << std::endl;
    m_currentFileSize += entry.toString(false).size() + 1;

    {
        std::lock_guard<std::mutex> lock(m_statsMutex);
        m_stats.totalBytesWritten += entry.toString(false).size() + 1;
    }

    if (m_config.autoRotate && m_currentFileSize > m_config.maxFileSizeMB * 1024 * 1024) {
        rotateLogFile();
    }
}

void Logger::rotateLogFile() {
    if (m_fileStream.is_open()) {
        m_fileStream.close();
    }

    if (m_config.autoRotate) {
        for (int i = m_config.maxBackupFiles; i > 0; i--) {
            std::string oldName = m_config.logDirectory + m_config.logFileName + "." + std::to_string(i);
            std::string newName = m_config.logDirectory + m_config.logFileName + "." + std::to_string(i + 1);

            if (fs::exists(oldName)) {
                fs::rename(oldName, newName);
            }
        }

        std::string currentPath = m_config.logDirectory + m_config.logFileName;
        if (fs::exists(currentPath)) {
            fs::rename(currentPath, currentPath + ".1");
        }
    }

    m_currentLogPath = m_config.logDirectory + m_config.logFileName;
    m_fileStream.open(m_currentLogPath, std::ios::app);
    m_currentFileSize = 0;
}

std::string Logger::getTimestamp() const {
    auto now = std::chrono::system_clock::now();
    auto time = std::chrono::system_clock::to_time_t(now);
    auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()) % 1000;

    std::stringstream ss;
    ss << std::put_time(std::localtime(&time), "%Y-%m-%d %H:%M:%S");
    ss << '.' << std::setfill('0') << std::setw(3) << ms.count();
    return ss.str();
}

// Méthodes publiques de formatage
std::string Logger::getLevelString(LogLevel level, bool withColors) const {
    (void)withColors;
    switch (level) {
        case LogLevel::Debug:    return "[DEBUG]";
        case LogLevel::Info:     return "[INFO]";
        case LogLevel::Warning:  return "[WARN]";
        case LogLevel::Error:    return "[ERROR]";
        case LogLevel::Critical: return "[CRITICAL]";
        case LogLevel::Success:  return "[SUCCESS]";
        default: return "[UNKNOWN]";
    }
}

std::string Logger::getCategoryString(LogCategory category) const {
    switch (category) {
        case LogCategory::General:  return "[GEN]";
        case LogCategory::Input:    return "[INPUT]";
        case LogCategory::Render:   return "[RENDER]";
        case LogCategory::Audio:    return "[AUDIO]";
        case LogCategory::Network:  return "[NET]";
        case LogCategory::Physics:  return "[PHYSICS]";
        case LogCategory::Entity:   return "[ENTITY]";
        case LogCategory::Scene:    return "[SCENE]";
        case LogCategory::Save:     return "[SAVE]";
        case LogCategory::Loading:  return "[LOADING]";
        case LogCategory::UI:       return "[UI]";
        case LogCategory::AI:       return "[AI]";
        case LogCategory::Custom:   return "[CUSTOM]";
        default: return "[???]";
    }
}

std::string Logger::getColorCode(LogLevel level) const {
    switch (level) {
        case LogLevel::Debug:    return "\033[90m";
        case LogLevel::Info:     return "\033[37m";
        case LogLevel::Warning:  return "\033[93m";
        case LogLevel::Error:    return "\033[91m";
        case LogLevel::Critical: return "\033[41;97m";
        case LogLevel::Success:  return "\033[92m";
        default: return "\033[0m";
    }
}

std::string Logger::getResetCode() const {
    return "\033[0m";
}

std::string LogEntry::toString(bool withColors) const {
    std::stringstream ss;
    const auto& logger = Logger::get();

    ss << timestamp;
    ss << " ";
    ss << logger.getLevelString(level, false);
    ss << " ";
    ss << logger.getCategoryString(category);
    ss << " ";
    ss << message;

    if (logger.getConfig().showLocation && !file.empty()) {
        ss << " (" << file << ":" << line << " in " << function << ")";
    }

    if (logger.getConfig().showThreadId) {
        ss << " [thread:" << threadId << "]";
    }

    return ss.str();
}

std::string LogEntry::toJson() const {
    std::stringstream ss;
    const auto& logger = Logger::get();

    ss << "{";
    ss << "\"timestamp\":\"" << timestamp << "\",";
    ss << "\"level\":\"" << logger.getLevelString(level, false) << "\",";
    ss << "\"category\":\"" << logger.getCategoryString(category) << "\",";
    ss << "\"message\":\"" << message << "\"";

    if (!file.empty()) {
        ss << ",\"file\":\"" << file << "\"";
        ss << ",\"line\":" << line;
        ss << ",\"function\":\"" << function << "\"";
    }

    ss << "}";
    return ss.str();
}

void Logger::addCallback(LogCallback callback) {
    std::lock_guard<std::mutex> lock(m_callbackMutex);
    m_callbacks.push_back(callback);
}

void Logger::removeCallbacks() {
    std::lock_guard<std::mutex> lock(m_callbackMutex);
    m_callbacks.clear();
}

void Logger::enableCategory(LogCategory category, bool enable) {
    m_categoryEnabled[category] = enable;
}

void Logger::enableLevel(LogLevel level, bool enable) {
    m_levelEnabled[level] = enable;
}

void Logger::enableAll() {
    for (int i = 0; i <= static_cast<int>(LogCategory::Custom); i++) {
        m_categoryEnabled[static_cast<LogCategory>(i)] = true;
    }
    for (int i = 0; i <= static_cast<int>(LogLevel::Success); i++) {
        m_levelEnabled[static_cast<LogLevel>(i)] = true;
    }
}

void Logger::disableAll() {
    m_categoryEnabled.clear();
    m_levelEnabled.clear();
}

void Logger::printStats() const {
    std::lock_guard<std::mutex> lock(m_statsMutex);
    std::cout << "\n=== LOGGER STATISTICS ===" << std::endl;
    std::cout << "Debug:   " << m_stats.debugCount << std::endl;
    std::cout << "Info:    " << m_stats.infoCount << std::endl;
    std::cout << "Warning: " << m_stats.warningCount << std::endl;
    std::cout << "Error:   " << m_stats.errorCount << std::endl;
    std::cout << "Critical:" << m_stats.criticalCount << std::endl;
    std::cout << "Success: " << m_stats.successCount << std::endl;
    std::cout << "Total:   " << (m_stats.debugCount + m_stats.infoCount +
                                  m_stats.warningCount + m_stats.errorCount +
                                  m_stats.criticalCount + m_stats.successCount) << std::endl;
    std::cout << "Bytes:   " << m_stats.totalBytesWritten << std::endl;
    std::cout << "Log file: " << m_currentLogPath << std::endl;
    std::cout << "========================\n" << std::endl;
}

void Logger::resetStats() {
    std::lock_guard<std::mutex> lock(m_statsMutex);
    m_stats.debugCount = 0;
    m_stats.infoCount = 0;
    m_stats.warningCount = 0;
    m_stats.errorCount = 0;
    m_stats.criticalCount = 0;
    m_stats.successCount = 0;
    m_stats.totalBytesWritten = 0;
}

void Logger::flush() {
    flushBuffer();
}

void Logger::waitForPending() {
    while (!m_buffer.empty()) {
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
}

void Logger::shutdown() {
    m_running = false;
    if (m_workerThread.joinable()) {
        m_workerThread.join();
    }
    flushBuffer();
    if (m_fileStream.is_open()) {
        m_fileStream.close();
    }
}

} // namespace win
