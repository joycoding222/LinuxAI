/**
  ******************************************************************************
  * @file    SystemConfig.hpp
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
#ifndef SYSTEM_CONFIG_HPP
#define SYSTEM_CONFIG_HPP

#include "FrameworkBase.hpp"
#include <string>
#include <vector>
#include <map>
#include <memory>

namespace MultiProject {

class ISystemConfig {
public:
    virtual ~ISystemConfig() = default;
    virtual ErrorCode load(const std::string& config_str) = 0;
    virtual std::string save() const = 0;
    virtual std::string validate() const = 0;
    virtual VersionInfo getVersion() const = 0;
    virtual std::string getType() const = 0;
    virtual std::string getDescription() const = 0;
    virtual void resetToDefault() = 0;
    virtual std::shared_ptr<ISystemConfig> clone() const = 0;
    virtual std::shared_ptr<ISystemConfig> merge(const ISystemConfig& other) const = 0;
    virtual std::string toJson(bool pretty = true) const = 0;
    virtual ErrorCode fromJson(const std::string& json_str) = 0;
};

struct GeneralSystemConfig {
    struct SystemInfo {
        std::string name;
        std::string id;
        std::string description;
        VersionInfo version;
        std::string manufacturer;
        std::string model;
        std::string serial_number;
        std::string installation_date;
        std::string location;
    } system_info;
    struct OperationMode {
        ProcessingMode processing_mode = ProcessingMode::REALTIME;
        bool enable_auto_start = true;
        bool enable_auto_recovery = true;
        bool enable_safe_mode = false;
        int max_restart_attempts = 3;
        int restart_delay_seconds = 10;
    } operation_mode;
    struct LoggingConfig {
        bool enable_logging = true;
        std::string log_level = "INFO";
        std::string log_directory = "/var/log/multi_project";
        int max_log_files = 10;
        int max_log_size_mb = 100;
        bool enable_rotation = true;
        std::vector<std::string> log_targets = {"file", "console"};
        bool enable_structured_logging = true;
    } logging;
    struct PerformanceConfig {
        int target_fps = 30;
        int buffer_size = 10;
        int max_threads = 4;
        bool enable_performance_monitoring = true;
        int monitoring_interval_seconds = 60;
        float cpu_usage_limit = 80.0f;
        float memory_usage_limit = 80.0f;
        float temperature_limit = 85.0f;
    } performance;
    struct NetworkConfig {
        struct InterfaceConfig {
            std::string name;
            std::string type;
            std::string ip_address;
            std::string netmask;
            std::string gateway;
            std::string dns1;
            std::string dns2;
            bool dhcp_enabled = true;
        };
        std::vector<InterfaceConfig> interfaces;
        bool enable_remote_access = false;
        std::string remote_server_url;
        int remote_port = 8080;
        std::string remote_username;
        std::string remote_password;
        bool enable_ssl = false;
        int heartbeat_interval = 30;
        int timeout_seconds = 30;
    } network;
    struct SecurityConfig {
        bool enable_authentication = false;
        std::string admin_username;
        std::string admin_password;
        bool enable_encryption = false;
        std::string encryption_key;
        bool enable_audit_log = false;
        bool enable_firewall = false;
        std::vector<std::string> allowed_ips;
        bool enable_auto_lock = false;
        int auto_lock_timeout = 300;
    } security;
    struct StorageConfig {
        std::string data_directory = "/var/data/multi_project";
        std::string config_directory = "/etc/multi_project";
        std::string model_directory = "/opt/models/multi_project";
        int max_storage_days = 90;
        bool enable_compression = true;
        std::string compression_level = "medium";
        bool enable_backup = true;
        int backup_interval_hours = 24;
        std::string backup_directory = "/var/backup/multi_project";
        int max_backup_files = 30;
    } storage;
    struct AlarmConfig {
        struct AlarmLevel {
            std::string name;
            int priority;
            std::string color;
            bool require_acknowledge;
            int auto_reset_seconds;
        };
        std::vector<AlarmLevel> alarm_levels;
        bool enable_visual_alarm = true;
        bool enable_audible_alarm = true;
        bool enable_sms_alarm = false;
        bool enable_email_alarm = false;
        std::vector<std::string> alarm_recipients;
        int alarm_delay_seconds = 0;
        int repeat_interval_seconds = 300;
    } alarm;
    struct MaintenanceConfig {
        bool enable_auto_maintenance = true;
        struct MaintenanceSchedule {
            std::string task;
            std::string schedule;
            bool enabled;
        };
        std::vector<MaintenanceSchedule> schedules;
        bool enable_self_diagnostic = true;
        int diagnostic_interval_minutes = 60;
        bool enable_auto_update = false;
        std::string update_server_url;
        int update_check_interval_hours = 24;
    } maintenance;
    struct PowerManagementConfig {
        bool enable_power_saving = true;
        struct PowerMode {
            std::string name;
            int cpu_frequency_mhz;
            int gpu_frequency_mhz;
            float voltage;
            bool enabled;
        };
        std::vector<PowerMode> power_modes;
        int sleep_timeout_minutes = 30;
        bool enable_auto_wakeup = false;
        std::string wakeup_schedule;
        bool enable_battery_monitoring = false;
        float low_battery_threshold = 20.0f;
        float critical_battery_threshold = 10.0f;
    } power_management;
    GeneralSystemConfig() {
        system_info.name = "Multi-Project Detection System";
        system_info.id = "MPDS-001";
        system_info.description = "Multi-Project Industrial Detection System";
        system_info.version = VersionInfo{2, 0, 0, 1};
        system_info.manufacturer = "Your Company";
        system_info.model = "MPDS-1000";
        system_info.serial_number = "SN001";
        system_info.installation_date = "2024-01-01";
        system_info.location = "Factory Floor";
        alarm.alarm_levels = {
            {"INFO", 0, "green", false, 60},
            {"WARNING", 1, "yellow", false, 300},
            {"ERROR", 2, "orange", true, 600},
            {"CRITICAL", 3, "red", true, 0}
        };
        power_management.power_modes = {
            {"HIGH_PERFORMANCE", 1500, 500, 1.35f, true},
            {"BALANCED", 1000, 300, 1.20f, true},
            {"POWER_SAVING", 600, 200, 1.05f, true},
            {"SLEEP", 200, 100, 0.90f, false}
        };
        maintenance.schedules = {
            {"DATA_CLEANUP", "0 2 * * *", true},
            {"SYSTEM_CHECK", "0 * * * *", true},
            {"BACKUP", "0 3 * * *", true}
        };
    }
};

struct HardwareConfig {
    struct CPUConfig {
        std::string architecture;
        int cores;
        int frequency_mhz;
        bool enable_turbo_boost = true;
        int thermal_threshold = 85;
    } cpu;
    struct GPUConfig {
        std::string model;
        int memory_mb;
        int frequency_mhz;
        bool enable_cuda = false;
        bool enable_opengl = true;
    } gpu;
    struct MemoryConfig {
        int total_mb;
        int swap_mb;
        bool enable_memory_compression = false;
        int memory_threshold_percent = 80;
    } memory;
    struct StorageDeviceConfig {
        std::string device;
        std::string type;
        std::string filesystem;
        int capacity_gb;
        bool read_only = false;
    };
    std::vector<StorageDeviceConfig> storage_devices;
    struct NetworkInterfaceConfig {
        std::string name;
        std::string mac_address;
        std::string type;
        int speed_mbps;
        bool promiscuous_mode = false;
    };
    std::vector<NetworkInterfaceConfig> network_interfaces;
    struct USBConfig {
        bool enable_usb = true;
        int version = 3;
        int ports = 4;
        bool enable_power_delivery = false;
        float power_limit_watts = 2.5f;
    } usb;
    struct GPIOConfig {
        struct PinConfig {
            int number;
            std::string name;
            std::string direction;
            std::string pull;
            int initial_value = 0;
        };
        std::vector<PinConfig> pins;
        std::string mode = "bcm";
        bool enable_pwm = false;
        int pwm_frequency = 1000;
    } gpio;
    struct SerialConfig {
        struct SerialPortConfig {
            std::string device;
            int baud_rate;
            int data_bits;
            std::string parity;
            int stop_bits;
            bool flow_control = false;
        };
        std::vector<SerialPortConfig> ports;
    } serial;
    struct I2CConfig {
        bool enable_i2c = true;
        int bus_number = 1;
        int speed_hz = 100000;
        std::vector<uint8_t> device_addresses;
    } i2c;
    struct SPIConfig {
        bool enable_spi = true;
        struct SPIBusConfig {
            int bus_number;
            int speed_hz;
            int mode;
            int bits_per_word;
            bool cs_high = false;
        };
        std::vector<SPIBusConfig> buses;
    } spi;
    struct CameraConfig {
        struct CameraDeviceConfig {
            int id;
            std::string name;
            std::string type;
            std::string driver;
            int width;
            int height;
            int fps;
            std::string format;
            bool auto_exposure = true;
            bool auto_white_balance = true;
        };
        std::vector<CameraDeviceConfig> cameras;
    } camera;
    struct SensorConfig {
        struct SensorDeviceConfig {
            std::string name;
            std::string type;
            std::string interface;
            uint8_t address;
            float range_min;
            float range_max;
            float accuracy;
            int sampling_rate_hz;
        };
        std::vector<SensorDeviceConfig> sensors;
    } sensor;
    HardwareConfig() {
        cpu.architecture = "ARMv8";
        cpu.cores = 4;
        cpu.frequency_mhz = 1500;
        gpu.model = "VideoCore VI";
        gpu.memory_mb = 128;
        gpu.frequency_mhz = 500;
        memory.total_mb = 4096;
        memory.swap_mb = 1024;
        storage_devices.push_back({"/dev/mmcblk0p1", "SD Card", "ext4", 32, false});
        network_interfaces.push_back({"eth0", "00:11:22:33:44:55", "eth", 1000, false});
        gpio.pins = {
            {2, "SDA1", "in", "up", 0},
            {3, "SCL1", "in", "up", 0},
            {4, "GPIO4", "out", "none", 0},
            {17, "GPIO17", "out", "none", 0},
            {27, "GPIO27", "in", "down", 0},
            {22, "GPIO22", "out", "none", 0}
        };
        serial.ports.push_back({"/dev/ttyAMA0", 115200, 8, "none", 1, false});
        camera.cameras.push_back({0, "USB Camera", "usb", "v4l2", 640, 480, 30, "MJPG", true, true});
    }
};

struct SoftwareConfig {
    struct OSConfig {
        std::string name;
        std::string version;
        std::string kernel;
        std::string architecture;
        std::string distribution;
        bool enable_updates = true;
        std::string update_schedule = "0 4 * * *";
    } os;
    struct RuntimeConfig {
        std::string language = "C++";
        std::string compiler;
        std::string compiler_version;
        std::string std_library;
        std::vector<std::string> libraries;
        bool enable_debug = false;
        std::string optimization_level = "-O2";
    } runtime;
    struct ServiceConfig {
        struct ServiceItem {
            std::string name;
            std::string description;
            bool enabled;
            bool auto_start;
            std::string start_command;
            std::string stop_command;
            std::string restart_command;
        };
        std::vector<ServiceItem> services;
    } service;
    struct ProcessConfig {
        int max_processes = 100;
        int max_threads_per_process = 20;
        bool enable_core_dump = false;
        std::string core_dump_path = "/var/core";
        int core_dump_size_limit_mb = 100;
    } process;
    struct EnvironmentConfig {
        std::map<std::string, std::string> variables;
        std::vector<std::string> paths;
        std::string working_directory;
        std::string home_directory;
        std::string temp_directory;
    } environment;
    SoftwareConfig() {
        os.name = "Linux";
        os.version = "5.10";
        os.kernel = "5.10.103-v8+";
        os.architecture = "aarch64";
        os.distribution = "Raspberry Pi OS";
        runtime.compiler = "g++";
        runtime.compiler_version = "10.2.1";
        runtime.std_library = "libstdc++";
        runtime.libraries = {"OpenCV", "ONNX Runtime", "wiringPi", "libusb-1.0", "libcurl"};
        service.services = {
            {"multi_project_system", "Multi-Project Detection System", true, true,
             "/usr/bin/multi_project_system --daemon", "pkill -f multi_project_system",
             "systemctl restart multi_project_system"},
            {"network_manager", "Network Manager Service", true, true,
             "systemctl start NetworkManager", "systemctl stop NetworkManager",
             "systemctl restart NetworkManager"}
        };
        environment.variables = {
            {"LD_LIBRARY_PATH", "/usr/local/lib:/opt/vc/lib"},
            {"PYTHONPATH", "/usr/local/lib/python3.9/dist-packages"},
            {"OPENCV_LOG_LEVEL", "ERROR"}
        };
        environment.paths = {"/usr/local/bin", "/usr/bin", "/bin", "/usr/local/sbin", "/usr/sbin", "/sbin"};
        environment.working_directory = "/home/pi";
        environment.home_directory = "/home/pi";
        environment.temp_directory = "/tmp";
    }
};

struct ApplicationConfig {
    struct ProjectConfig {
        ProjectType type;
        std::string name;
        std::string description;
        bool enabled;
        int priority;
        std::string config_file;
    };
    std::vector<ProjectConfig> projects;
    struct FrameworkConfig {
        std::string name;
        std::string version;
        bool enabled;
        std::string config;
    };
    std::vector<FrameworkConfig> frameworks;
    struct DataflowConfig {
        struct PipelineConfig {
            std::string name;
            std::vector<std::string> stages;
            bool parallel_processing;
            int buffer_size;
            bool enable_cache;
        };
        std::vector<PipelineConfig> pipelines;
    } dataflow;
    struct AIModelConfig {
        struct ModelConfig {
            std::string name;
            std::string path;
            std::string type;
            std::string framework;
            bool enabled;
            float confidence_threshold;
            int input_width;
            int input_height;
        };
        std::vector<ModelConfig> models;
    } ai_model;
    struct UIConfig {
        bool enable_gui = false;
        std::string theme = "dark";
        int screen_width = 800;
        int screen_height = 600;
        bool fullscreen = false;
        int refresh_rate = 30;
        std::vector<std::string> languages = {"en", "zh"};
        std::string default_language = "en";
    } ui;
    ApplicationConfig() {
        projects = {
            {ProjectType::FIRE_DETECTION, "Fire Detection System",
             "Real-time flame detection using computer vision", true, 1,
             "/etc/multi_project/fire_detection.json"},
            {ProjectType::BEARING_VIBRATION, "Bearing Vibration Monitoring",
             "Predictive maintenance using vibration analysis", true, 2,
             "/etc/multi_project/bearing_vibration.json"}
        };
        frameworks = {
            {"DataAcquisitionFramework", "1.0.0", true, "/etc/multi_project/data_acquisition.json"},
            {"DataProcessingFramework", "1.0.0", true, "/etc/multi_project/data_processing.json"},
            {"AIModelFramework", "1.0.0", true, "/etc/multi_project/ai_model.json"},
            {"DisplayLoggingFramework", "1.0.0", true, "/etc/multi_project/display_logging.json"},
            {"ExtendedFeaturesFramework", "1.0.0", true, "/etc/multi_project/extended_features.json"}
        };
        dataflow.pipelines = {
            {"FireDetectionPipeline", {"Acquisition", "Preprocessing", "Inference", "Postprocessing", "Display"}, true, 10, true},
            {"VibrationAnalysisPipeline", {"Acquisition", "FFT", "FeatureExtraction", "Classification", "Logging"}, false, 20, false}
        };
        ai_model.models = {
            {"YOLOv5s_Fire", "/opt/models/fire_detection.onnx", "ObjectDetection", "ONNX", true, 0.25f, 640, 640},
            {"VibrationClassifier", "/opt/models/vibration_classifier.onnx", "Classification", "ONNX", true, 0.7f, 1000, 20}
        };
    }
};

class SystemConfig : public ISystemConfig {
public:
    SystemConfig() {
        version_info.major = 2;
        version_info.minor = 0;
        version_info.patch = 0;
        version_info.build = 1;
        version_info.name = "Multi-Project System Config";
        version_info.date = __DATE__;
        version_info.commit = "GIT_COMMIT_HASH";
    }
    ErrorCode load(const std::string& config_str) override { return ErrorCode::SUCCESS; }
    std::string save() const override { return "{}"; }
    std::string validate() const override { return ""; }
    VersionInfo getVersion() const override { return version_info; }
    std::string getType() const override { return "SystemConfig"; }
    std::string getDescription() const override { return "Complete system configuration"; }
    void resetToDefault() override {
        general = GeneralSystemConfig();
        hardware = HardwareConfig();
        software = SoftwareConfig();
        application = ApplicationConfig();
        last_error = ErrorCode::SUCCESS;
        error_message.clear();
    }
    std::shared_ptr<ISystemConfig> clone() const override {
        auto config = std::make_shared<SystemConfig>();
        config->general = this->general;
        config->hardware = this->hardware;
        config->software = this->software;
        config->application = this->application;
        config->version_info = this->version_info;
        return config;
    }
    std::shared_ptr<ISystemConfig> merge(const ISystemConfig& other) const override {
        return clone();
    }
    std::string toJson(bool pretty = true) const override {
        return "{}";
    }
    ErrorCode fromJson(const std::string& json_str) override { return ErrorCode::SUCCESS; }
    GeneralSystemConfig& getGeneralConfig() { return general; }
    const GeneralSystemConfig& getGeneralConfig() const { return general; }
    HardwareConfig& getHardwareConfig() { return hardware; }
    const HardwareConfig& getHardwareConfig() const { return hardware; }
    SoftwareConfig& getSoftwareConfig() { return software; }
    const SoftwareConfig& getSoftwareConfig() const { return software; }
    ApplicationConfig& getApplicationConfig() { return application; }
    const ApplicationConfig& getApplicationConfig() const { return application; }
    ErrorCode getLastError() const { return last_error; }
    std::string getErrorString() const { return error_message; }
    void clearError() { last_error = ErrorCode::SUCCESS; error_message.clear(); }
private:
    GeneralSystemConfig general;
    HardwareConfig hardware;
    SoftwareConfig software;
    ApplicationConfig application;
    VersionInfo version_info;
    ErrorCode last_error = ErrorCode::SUCCESS;
    std::string error_message;
};

} // namespace MultiProject

#endif // SYSTEM_CONFIG_HPP