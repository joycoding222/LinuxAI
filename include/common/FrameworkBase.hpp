/**
  ******************************************************************************
  * @file    FrameworkBase.hpp
  * @author  工科女的日常:The Daily Life of An Engineering Girl - RedBook - NewCoder - CSDN_ WeChat Official Account
  * @details link——RedBook: http://xhslink.com/a/ipmoHKmrFZWfb     NewCoder:https://www.nowcoder.com/share/jump/7241315122413047270
  * @version V1.0.0
  * @date    8-April-2026
  * @brief   Header File
  ******************************************************************************
  * @attention
  * Copyright (c) 2026-2036 The Daily Life of An Engineering Girl(工科女的日常).
  * All rights reserved.
  *
  * *----------------------------------------------------------------------------*/
#ifndef FRAMEWORK_BASE_HPP
#define FRAMEWORK_BASE_HPP

#include <cstdint>
#include <string>
#include <vector>
#include <memory>
#include <functional>
#include <chrono>
#include <atomic>
#include <mutex>
#include <iostream>

// 前置声明
class IDataAcquisition;
class IDataProcessor;
class IAIModel;
class IDisplayLogger;
class IExtendedFeatures;

namespace MultiProject {

// ============================================================================
// 基础类型定义
// ============================================================================

enum class ProjectType {
    UNKNOWN = 0,
    FIRE_DETECTION = 1,
    BEARING_VIBRATION = 2,
    WATER_QUALITY = 3,
    GAS_DETECTION = 4
};

enum class SystemState {
    BOOTING = 0,
    INITIALIZING = 1,
    READY = 2,
    RUNNING = 3,
    PAUSED = 4,
    ERROR = 5,
    CALIBRATING = 6,
    UPDATING = 7,
    SHUTTING_DOWN = 8,
    DIAGNOSING = 9
};

enum class TaskType {
    UNKNOWN = 0,
    CLASSIFICATION = 1,
    REGRESSION = 2,
    DETECTION = 3,
    SEGMENTATION = 4,
    ANOMALY_DETECTION = 5,
    MULTI_TASK = 6
};

enum class ErrorCode : int32_t {
    SUCCESS = 0,
    UNKNOWN_ERROR = 1,
    NOT_INITIALIZED = 2,
    ALREADY_INITIALIZED = 3,
    INVALID_PARAMETER = 4,
    OUT_OF_MEMORY = 5,
    TIMEOUT = 6,
    NOT_IMPLEMENTED = 7,
    NOT_SUPPORTED = 8,
    HARDWARE_INIT_FAILED = 1000,
    CAMERA_NOT_FOUND = 1001,
    CAMERA_OPEN_FAILED = 1002,
    CAMERA_READ_FAILED = 1003,
    SPI_INIT_FAILED = 1004,
    SPI_READ_FAILED = 1005,
    SPI_WRITE_FAILED = 1006,
    I2C_INIT_FAILED = 1007,
    I2C_READ_FAILED = 1008,
    I2C_WRITE_FAILED = 1009,
    GPIO_INIT_FAILED = 1010,
    GPIO_READ_FAILED = 1011,
    GPIO_WRITE_FAILED = 1012,
    ADC_INIT_FAILED = 1013,
    ADC_READ_FAILED = 1014,
    SENSOR_NOT_RESPONDING = 1015,
    SENSOR_CALIBRATION_FAILED = 1016,
    FILE_NOT_FOUND = 2000,
    FILE_READ_ERROR = 2001,
    FILE_WRITE_ERROR = 2002,
    FILE_PERMISSION_DENIED = 2003,
    DATABASE_ERROR = 2004,
    DATABASE_CONNECTION_FAILED = 2005,
    CONFIG_PARSE_ERROR = 2006,
    CONFIG_VALIDATION_FAILED = 2007,
    MODEL_LOAD_FAILED = 3000,
    MODEL_INFERENCE_FAILED = 3001,
    MODEL_NOT_LOADED = 3002,
    MODEL_VERSION_MISMATCH = 3003,
    MODEL_OPTIMIZATION_FAILED = 3004,
    MODEL_QUANTIZATION_FAILED = 3005,
    MODEL_PRUNE_FAILED = 3006,
    NETWORK_ERROR = 4000,
    CONNECTION_FAILED = 4001,
    CONNECTION_TIMEOUT = 4002,
    AUTHENTICATION_FAILED = 4003,
    SSL_HANDSHAKE_FAILED = 4004,
    SERVER_ERROR = 4005,
    SYSTEM_RESOURCE_EXHAUSTED = 5000,
    THREAD_CREATION_FAILED = 5001,
    THREAD_JOIN_FAILED = 5002,
    MUTEX_INIT_FAILED = 5003,
    CONDITION_VARIABLE_INIT_FAILED = 5004,
    SEMAPHORE_INIT_FAILED = 5005,
    SHARED_MEMORY_INIT_FAILED = 5006,
    INVALID_STATE_TRANSITION = 6000,
    OPERATION_NOT_ALLOWED = 6001,
    DATA_VALIDATION_FAILED = 6002,
    BUSINESS_RULE_VIOLATION = 6003,
    ERROR_UNKNOWN = 9999
};

enum class SeverityLevel {
    DEBUG = 0,
    INFO = 1,
    WARNING = 2,
    ERROR = 3,
    CRITICAL = 4,
    FATAL = 5
};

enum class ProcessingMode {
    REALTIME = 0,
    BATCH = 1,
    STREAMING = 2,
    HYBRID = 3
};

// ============================================================================
// 基础数据结构
// ============================================================================

struct Timestamp {
    uint64_t seconds;
    uint32_t nanoseconds;
    uint32_t sequence;
    Timestamp() : seconds(0), nanoseconds(0), sequence(0) {}
    static Timestamp now() {
        Timestamp ts;
        auto now = std::chrono::system_clock::now();
        auto duration = now.time_since_epoch();
        ts.seconds = std::chrono::duration_cast<std::chrono::seconds>(duration).count();
        ts.nanoseconds = std::chrono::duration_cast<std::chrono::nanoseconds>(duration).count() % 1000000000;
        return ts;
    }
    std::string toString() const {
        char buffer[64];
        snprintf(buffer, sizeof(buffer), "%llu.%09u.%u",
                (unsigned long long)seconds, nanoseconds, sequence);
        return std::string(buffer);
    }
    std::string toISO8601() const {
        time_t time_sec = static_cast<time_t>(seconds);
        struct tm tm_time;
        gmtime_r(&time_sec, &tm_time);
        char buffer[64];
        strftime(buffer, sizeof(buffer), "%Y-%m-%dT%H:%M:%S", &tm_time);
        char result[128];
        snprintf(result, sizeof(result), "%s.%09uZ", buffer, nanoseconds);
        return std::string(result);
    }
};

struct VersionInfo {
    uint8_t major;
    uint8_t minor;
    uint8_t patch;
    uint8_t build;
    std::string name;
    std::string date;
    std::string commit;
    VersionInfo() : major(1), minor(0), patch(0), build(0) {}
    std::string toString() const {
        char buffer[128];
        snprintf(buffer, sizeof(buffer), "%u.%u.%u.%u", major, minor, patch, build);
        return std::string(buffer);
    }
    bool operator==(const VersionInfo& other) const {
        return major == other.major && minor == other.minor && patch == other.patch && build == other.build;
    }
    bool operator<(const VersionInfo& other) const {
        if (major != other.major) return major < other.major;
        if (minor != other.minor) return minor < other.minor;
        if (patch != other.patch) return patch < other.patch;
        return build < other.build;
    }
};

struct PerformanceMetrics {
    struct TimeMetrics {
        double acquisition_time_ms = 0.0;
        double preprocessing_time_ms = 0.0;
        double inference_time_ms = 0.0;
        double postprocessing_time_ms = 0.0;
        double display_time_ms = 0.0;
        double total_time_ms = 0.0;
    } time;
    struct FrequencyMetrics {
        double acquisition_fps = 0.0;
        double processing_fps = 0.0;
        double inference_fps = 0.0;
        double overall_fps = 0.0;
    } frequency;
    struct ResourceMetrics {
        float cpu_usage_percent = 0.0f;
        float memory_usage_mb = 0.0f;
        float gpu_usage_percent = 0.0f;
        float gpu_memory_mb = 0.0f;
        float disk_usage_percent = 0.0f;
        float network_usage_kbps = 0.0f;
    } resources;
    struct SuccessMetrics {
        uint64_t total_frames = 0;
        uint64_t success_frames = 0;
        uint64_t failed_frames = 0;
        float success_rate = 0.0f;
        void update(bool success) {
            total_frames++;
            if (success) success_frames++; else failed_frames++;
            success_rate = static_cast<float>(success_frames) / total_frames;
        }
    } success;
    void reset() {
        time = TimeMetrics();
        frequency = FrequencyMetrics();
        resources = ResourceMetrics();
        success = SuccessMetrics();
    }
    std::string toString() const {
        char buffer[512];
        snprintf(buffer, sizeof(buffer),
                "Time: %.2fms (A:%.2f P:%.2f I:%.2f D:%.2f) | "
                "FPS: %.2f (A:%.2f P:%.2f I:%.2f) | "
                "Resources: CPU:%.1f%% Mem:%.1fMB GPU:%.1f%% | "
                "Success: %.1f%% (%llu/%llu)",
                time.total_time_ms,
                time.acquisition_time_ms,
                time.preprocessing_time_ms,
                time.inference_time_ms,
                time.display_time_ms,
                frequency.overall_fps,
                frequency.acquisition_fps,
                frequency.processing_fps,
                frequency.inference_fps,
                resources.cpu_usage_percent,
                resources.memory_usage_mb,
                resources.gpu_usage_percent,
                success.success_rate * 100.0f,
                (unsigned long long)success.success_frames,
                (unsigned long long)success.total_frames);
        return std::string(buffer);
    }
};

struct Event {
    uint64_t id;
    Timestamp timestamp;
    SeverityLevel severity;
    ErrorCode error_code;
    std::string source;
    std::string message;
    std::string details;
    Event() : id(0), severity(SeverityLevel::INFO), error_code(ErrorCode::SUCCESS) {}
    static Event create(SeverityLevel level, const std::string& src,
                       const std::string& msg, ErrorCode code = ErrorCode::SUCCESS) {
        static std::atomic<uint64_t> next_id{1};
        Event event;
        event.id = next_id++;
        event.timestamp = Timestamp::now();
        event.severity = level;
        event.source = src;
        event.message = msg;
        event.error_code = code;
        return event;
    }
};

using ErrorCallback = std::function<void(ErrorCode, const std::string&)>;
using ProgressCallback = std::function<void(int, int, const std::string&)>;
using DataCallback = std::function<void(const void*, size_t)>;
using StatusCallback = std::function<void(const std::string&)>;
using EventCallback = std::function<void(const Event&)>;

// ============================================================================
// 抽象框架基类
// ============================================================================

class IFramework {
public:
    virtual ~IFramework() = default;
    virtual ErrorCode initialize() = 0;
    virtual ErrorCode shutdown() = 0;
    virtual ErrorCode restart() {
        ErrorCode err = shutdown();
        if (err != ErrorCode::SUCCESS) return err;
        return initialize();
    }
    virtual std::string getName() const = 0;
    virtual VersionInfo getVersion() const = 0;
    virtual SystemState getState() const = 0;
    virtual bool isInitialized() const = 0;
    virtual bool isRunning() const = 0;
    virtual std::string getErrorString() const = 0;
    virtual ErrorCode getLastError() const = 0;
    virtual void clearError() = 0;
    virtual ErrorCode diagnose(int level = 0) = 0;
    virtual std::string getDiagnosticReport() const = 0;
    virtual ErrorCode selfTest() = 0;
    virtual ErrorCode calibrate() = 0;
    virtual ErrorCode loadConfig(const std::string& config_str) = 0;
    virtual std::string saveConfig() const = 0;
    virtual std::string validateConfig() const = 0;
    virtual ErrorCode resetConfig() = 0;
    virtual PerformanceMetrics getPerformanceMetrics() const = 0;
    virtual void resetPerformanceMetrics() = 0;
    virtual void setPerformanceMonitoring(bool enabled) = 0;
    virtual void registerEventCallback(EventCallback callback) = 0;
    virtual void unregisterEventCallback() = 0;
    virtual std::vector<Event> getEventHistory(int max_events = 100) const = 0;
    virtual void clearEventHistory() = 0;
    virtual void setErrorCallback(ErrorCallback callback) = 0;
    virtual void setProgressCallback(ProgressCallback callback) = 0;
    virtual std::string getStatistics() const = 0;
    virtual void resetStatistics() = 0;
    virtual uint64_t getUptime() const = 0;
};

class IFrameworkManager {
public:
    virtual ~IFrameworkManager() = default;
    virtual bool addFramework(std::shared_ptr<IFramework> framework) = 0;
    virtual bool removeFramework(const std::string& name) = 0;
    virtual std::shared_ptr<IFramework> getFramework(const std::string& name) = 0;
    virtual ErrorCode initializeAll() = 0;
    virtual ErrorCode shutdownAll() = 0;
    virtual ErrorCode restartAll() = 0;
    virtual SystemState getSystemState() const = 0;
    virtual std::string getSystemHealth() const = 0;
    virtual std::string runSystemDiagnostic() = 0;
    virtual std::vector<std::string> getFrameworkList() const = 0;
};

class IFrameworkFactory {
public:
    virtual ~IFrameworkFactory() = default;
    virtual std::shared_ptr<IDataAcquisition> createDataAcquisition(ProjectType project_type) = 0;
    virtual std::shared_ptr<IDataProcessor> createDataProcessor(ProjectType project_type) = 0;
    virtual std::shared_ptr<IAIModel> createAIModel(ProjectType project_type) = 0;
    virtual std::shared_ptr<IDisplayLogger> createDisplayLogger(ProjectType project_type) = 0;
    virtual std::shared_ptr<IExtendedFeatures> createExtendedFeatures(ProjectType project_type) = 0;
    virtual std::vector<ProjectType> getSupportedProjects() const = 0;
};

// 工具函数
inline std::string errorCodeToString(ErrorCode code) {
    switch (code) {
        case ErrorCode::SUCCESS: return "SUCCESS";
        case ErrorCode::UNKNOWN_ERROR: return "UNKNOWN_ERROR";
        case ErrorCode::NOT_INITIALIZED: return "NOT_INITIALIZED";
        case ErrorCode::ALREADY_INITIALIZED: return "ALREADY_INITIALIZED";
        case ErrorCode::INVALID_PARAMETER: return "INVALID_PARAMETER";
        case ErrorCode::OUT_OF_MEMORY: return "OUT_OF_MEMORY";
        case ErrorCode::TIMEOUT: return "TIMEOUT";
        case ErrorCode::NOT_IMPLEMENTED: return "NOT_IMPLEMENTED";
        case ErrorCode::NOT_SUPPORTED: return "NOT_SUPPORTED";
        case ErrorCode::HARDWARE_INIT_FAILED: return "HARDWARE_INIT_FAILED";
        case ErrorCode::CAMERA_NOT_FOUND: return "CAMERA_NOT_FOUND";
        case ErrorCode::CAMERA_OPEN_FAILED: return "CAMERA_OPEN_FAILED";
        case ErrorCode::CAMERA_READ_FAILED: return "CAMERA_READ_FAILED";
        case ErrorCode::SPI_INIT_FAILED: return "SPI_INIT_FAILED";
        case ErrorCode::SPI_READ_FAILED: return "SPI_READ_FAILED";
        case ErrorCode::SPI_WRITE_FAILED: return "SPI_WRITE_FAILED";
        case ErrorCode::I2C_INIT_FAILED: return "I2C_INIT_FAILED";
        case ErrorCode::I2C_READ_FAILED: return "I2C_READ_FAILED";
        case ErrorCode::I2C_WRITE_FAILED: return "I2C_WRITE_FAILED";
        case ErrorCode::GPIO_INIT_FAILED: return "GPIO_INIT_FAILED";
        case ErrorCode::GPIO_READ_FAILED: return "GPIO_READ_FAILED";
        case ErrorCode::GPIO_WRITE_FAILED: return "GPIO_WRITE_FAILED";
        case ErrorCode::ADC_INIT_FAILED: return "ADC_INIT_FAILED";
        case ErrorCode::ADC_READ_FAILED: return "ADC_READ_FAILED";
        case ErrorCode::SENSOR_NOT_RESPONDING: return "SENSOR_NOT_RESPONDING";
        case ErrorCode::SENSOR_CALIBRATION_FAILED: return "SENSOR_CALIBRATION_FAILED";
        case ErrorCode::FILE_NOT_FOUND: return "FILE_NOT_FOUND";
        case ErrorCode::FILE_READ_ERROR: return "FILE_READ_ERROR";
        case ErrorCode::FILE_WRITE_ERROR: return "FILE_WRITE_ERROR";
        case ErrorCode::FILE_PERMISSION_DENIED: return "FILE_PERMISSION_DENIED";
        case ErrorCode::DATABASE_ERROR: return "DATABASE_ERROR";
        case ErrorCode::DATABASE_CONNECTION_FAILED: return "DATABASE_CONNECTION_FAILED";
        case ErrorCode::CONFIG_PARSE_ERROR: return "CONFIG_PARSE_ERROR";
        case ErrorCode::CONFIG_VALIDATION_FAILED: return "CONFIG_VALIDATION_FAILED";
        case ErrorCode::MODEL_LOAD_FAILED: return "MODEL_LOAD_FAILED";
        case ErrorCode::MODEL_INFERENCE_FAILED: return "MODEL_INFERENCE_FAILED";
        case ErrorCode::MODEL_NOT_LOADED: return "MODEL_NOT_LOADED";
        case ErrorCode::MODEL_VERSION_MISMATCH: return "MODEL_VERSION_MISMATCH";
        case ErrorCode::MODEL_OPTIMIZATION_FAILED: return "MODEL_OPTIMIZATION_FAILED";
        case ErrorCode::MODEL_QUANTIZATION_FAILED: return "MODEL_QUANTIZATION_FAILED";
        case ErrorCode::MODEL_PRUNE_FAILED: return "MODEL_PRUNE_FAILED";
        case ErrorCode::NETWORK_ERROR: return "NETWORK_ERROR";
        case ErrorCode::CONNECTION_FAILED: return "CONNECTION_FAILED";
        case ErrorCode::CONNECTION_TIMEOUT: return "CONNECTION_TIMEOUT";
        case ErrorCode::AUTHENTICATION_FAILED: return "AUTHENTICATION_FAILED";
        case ErrorCode::SSL_HANDSHAKE_FAILED: return "SSL_HANDSHAKE_FAILED";
        case ErrorCode::SERVER_ERROR: return "SERVER_ERROR";
        case ErrorCode::SYSTEM_RESOURCE_EXHAUSTED: return "SYSTEM_RESOURCE_EXHAUSTED";
        case ErrorCode::THREAD_CREATION_FAILED: return "THREAD_CREATION_FAILED";
        case ErrorCode::THREAD_JOIN_FAILED: return "THREAD_JOIN_FAILED";
        case ErrorCode::MUTEX_INIT_FAILED: return "MUTEX_INIT_FAILED";
        case ErrorCode::CONDITION_VARIABLE_INIT_FAILED: return "CONDITION_VARIABLE_INIT_FAILED";
        case ErrorCode::SEMAPHORE_INIT_FAILED: return "SEMAPHORE_INIT_FAILED";
        case ErrorCode::SHARED_MEMORY_INIT_FAILED: return "SHARED_MEMORY_INIT_FAILED";
        case ErrorCode::INVALID_STATE_TRANSITION: return "INVALID_STATE_TRANSITION";
        case ErrorCode::OPERATION_NOT_ALLOWED: return "OPERATION_NOT_ALLOWED";
        case ErrorCode::DATA_VALIDATION_FAILED: return "DATA_VALIDATION_FAILED";
        case ErrorCode::BUSINESS_RULE_VIOLATION: return "BUSINESS_RULE_VIOLATION";
        default: return "UNKNOWN_ERROR_CODE";
    }
}

inline std::string severityToString(SeverityLevel level) {
    switch (level) {
        case SeverityLevel::DEBUG: return "DEBUG";
        case SeverityLevel::INFO: return "INFO";
        case SeverityLevel::WARNING: return "WARNING";
        case SeverityLevel::ERROR: return "ERROR";
        case SeverityLevel::CRITICAL: return "CRITICAL";
        case SeverityLevel::FATAL: return "FATAL";
        default: return "UNKNOWN";
    }
}

inline std::string projectTypeToString(ProjectType type) {
    switch (type) {
        case ProjectType::UNKNOWN: return "UNKNOWN";
        case ProjectType::FIRE_DETECTION: return "FIRE_DETECTION";
        case ProjectType::BEARING_VIBRATION: return "BEARING_VIBRATION";
        case ProjectType::WATER_QUALITY: return "WATER_QUALITY";
        case ProjectType::GAS_DETECTION: return "GAS_DETECTION";
        default: return "UNKNOWN_PROJECT";
    }
}

inline std::string systemStateToString(SystemState state) {
    switch (state) {
        case SystemState::BOOTING: return "BOOTING";
        case SystemState::INITIALIZING: return "INITIALIZING";
        case SystemState::READY: return "READY";
        case SystemState::RUNNING: return "RUNNING";
        case SystemState::PAUSED: return "PAUSED";
        case SystemState::ERROR: return "ERROR";
        case SystemState::CALIBRATING: return "CALIBRATING";
        case SystemState::UPDATING: return "UPDATING";
        case SystemState::SHUTTING_DOWN: return "SHUTTING_DOWN";
        case SystemState::DIAGNOSING: return "DIAGNOSING";
        default: return "UNKNOWN_STATE";
    }
}

inline std::string taskTypeToString(TaskType type) {
    switch (type) {
        case TaskType::UNKNOWN: return "UNKNOWN";
        case TaskType::CLASSIFICATION: return "CLASSIFICATION";
        case TaskType::REGRESSION: return "REGRESSION";
        case TaskType::DETECTION: return "DETECTION";
        case TaskType::SEGMENTATION: return "SEGMENTATION";
        case TaskType::ANOMALY_DETECTION: return "ANOMALY_DETECTION";
        case TaskType::MULTI_TASK: return "MULTI_TASK";
        default: return "UNKNOWN_TASK";
    }
}

} // namespace MultiProject

#endif // FRAMEWORK_BASE_HPP