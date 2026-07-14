/**
  ******************************************************************************
  * @file    bearing_vibration_config.hpp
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
// config/bearing_vibration_config.hpp
#ifndef BEARING_VIBRATION_CONFIG_HPP
#define BEARING_VIBRATION_CONFIG_HPP

#include <string>
#include <vector>
#include <map>

namespace BearingVibrationConfig {

// ============================================================================
// AD4134传感器配置
// ============================================================================

struct AD4134Config {
    // SPI接口配置
    struct SPIInterface {
        int channel = 0;              // SPI通道（0或1）
        int speed_hz = 1000000;       // SPI速度（Hz）
        int mode = 3;                 // SPI模式（0-3）
        int bits_per_word = 8;        // 每字位数
        int cs_pin = 8;               // 片选引脚（BCM编号）
    } spi;
    
    // 采样配置
    struct Sampling {
        float sample_rate_hz = 50000.0f; // 采样率（Hz）
        int num_channels = 3;         // 通道数（X, Y, Z）
        int samples_per_read = 100;   // 每次读取的样本数
        bool continuous_mode = true;  // 连续模式
        bool use_fifo = true;         // 使用FIFO
    } sampling;
    
    // 滤波器配置
    struct Filter {
        bool enable_filter = true;    // 启用滤波器
        int filter_type = 0;          // 滤波器类型（0-3）
        int filter_order = 3;         // 滤波器阶数
        float cutoff_frequency = 20000.0f; // 截止频率（Hz）
        bool enable_notch = true;     // 启用陷波滤波器
        float notch_frequency = 50.0f; // 陷波频率（Hz）
    } filter;
    
    // 增益配置
    struct Gain {
        int pga_gain = 1;             // PGA增益（1, 2, 4, 8, 16, 32, 64, 128）
        float reference_voltage = 2.5f; // 参考电压（V）
        bool enable_burnout_current = false; // 启用烧毁电流检测
    } gain;
    
    // 寄存器配置（根据AD4134数据手册）
    struct Registers {
        uint8_t device_config = 0x01;     // 设备配置寄存器
        uint8_t data_packet_config = 0x00; // 数据包配置
        uint8_t dig_if_config = 0x00;     // 数字接口配置
        uint8_t filter_config = 0x00;     // 滤波器配置
        uint8_t gain_config = 0x00;       // 增益配置
    } registers;
};

// ============================================================================
// 振动分析配置
// ============================================================================

struct VibrationAnalysisConfig {
    // 时域分析
    struct TimeDomain {
        bool calculate_rms = true;        // 计算RMS
        bool calculate_peak = true;       // 计算峰值
        bool calculate_peak_to_peak = true; // 计算峰峰值
        bool calculate_crest_factor = true; // 计算峰值因子
        bool calculate_kurtosis = true;   // 计算峭度
        bool calculate_skewness = true;   // 计算偏度
    } time_domain;
    
    // 频域分析
    struct FrequencyDomain {
        bool enable_fft = true;           // 启用FFT
        int fft_size = 1024;              // FFT大小
        std::string window_type = "hann"; // 窗函数类型
        bool calculate_spectrum = true;   // 计算频谱
        bool calculate_psd = true;        // 计算功率谱密度
        bool enable_band_analysis = true; // 启用频带分析
        
        // 频带定义（Hz）
        struct FrequencyBands {
            float low_freq = 10.0f;       // 低频带
            float mid_freq = 100.0f;      // 中频带
            float high_freq = 1000.0f;    // 高频带
        } bands;
    } frequency_domain;
    
    // 包络分析（用于轴承故障诊断）
    struct EnvelopeAnalysis {
        bool enable_envelope = true;      // 启用包络分析
        float demodulation_freq = 1000.0f; // 解调频率
        int envelope_order = 4;           // 包络阶数
        bool enable_cepstrum = false;     // 启用倒频谱分析
    } envelope;
    
    // 特征提取
    struct FeatureExtraction {
        int num_features = 20;            // 特征数量
        bool time_features = true;        // 时域特征
        bool frequency_features = true;   // 频域特征
        bool statistical_features = true; // 统计特征
        bool wavelet_features = false;    // 小波特征
    } features;
};

// ============================================================================
// 轴承状态评估配置
// ============================================================================

struct BearingAssessmentConfig {
    // 振动等级标准（根据ISO 10816）
    struct VibrationStandards {
        // 速度有效值（mm/s） - 针对不同转速
        struct VelocityRMS {
            float excellent = 0.45f;      // 优秀
            float good = 0.71f;           // 良好
            float acceptable = 1.12f;     // 可接受
            float unsatisfactory = 1.8f;  // 不满意
            float unacceptable = 2.8f;    // 不可接受
        } velocity;
        
        // 加速度峰值（g）
        struct AccelerationPeak {
            float normal = 0.5f;          // 正常
            float attention = 1.0f;       // 注意
            float alarm = 2.0f;           // 报警
            float danger = 4.0f;          // 危险
        } acceleration;
    } standards;
    
    // 故障频率库（不同轴承类型）
    struct FaultFrequencies {
        // 轴承故障频率系数
        struct BearingTypeA {
            float ball_pass_frequency_outer = 3.05f;  // 外圈故障频率系数
            float ball_pass_frequency_inner = 4.95f;  // 内圈故障频率系数
            float ball_spin_frequency = 2.0f;         // 滚动体故障频率系数
            float fundamental_cage_frequency = 0.4f;  // 保持架故障频率系数
        };
        
        // 不同类型轴承的配置
        std::map<std::string, BearingTypeA> bearing_types = {
            {"SKF_6205", {3.05f, 4.95f, 2.0f, 0.4f}},
            {"NSK_6206", {3.04f, 4.96f, 1.98f, 0.41f}},
        };
    } fault_frequencies;
    
    // 健康指数计算
    struct HealthIndex {
        bool enable_health_index = true;  // 启用健康指数
        int history_days = 30;            // 历史数据天数
        float warning_threshold = 0.7f;   // 警告阈值（0-1）
        float alarm_threshold = 0.5f;     // 报警阈值
        float critical_threshold = 0.3f;  // 临界阈值
        
        // 健康指数权重
        struct Weights {
            float vibration_level = 0.3f;   // 振动水平权重
            float trend_analysis = 0.25f;   // 趋势分析权重
            float fault_frequency = 0.25f;  // 故障频率权重
            float statistical_features = 0.2f; // 统计特征权重
        } weights;
    } health_index;
};

// ============================================================================
// AI模型配置
// ============================================================================

struct AIModelConfig {
    // 【修复1】模型文件路径 — 与实际部署的 .onnx 文件名一致
    // 原来: "../models/bearing_vibration/vibration_model.onnx"  ← 文件不存在！
    std::string model_path = "../models/bearing_vibration/bearing_vibration_model.onnx";
    
    // 模型类型
    std::string model_type = "classification"; // classification/regression/anomaly
    
    // 【修复2】输入配置 — 与训练 config 一致
    // 原来: sequence_length=1000, num_features=20 ← 这是时序模型的参数，不是图像模型的
    // 实际: 输入为 1通道 224x224 灰度 CWT 融合图，归一化 (pixel-33.405)/78.795
    struct InputConfig {
        int input_channels = 1;            // 单通道灰度图
        int input_height = 224;            // 图像高度
        int input_width = 224;             // 图像宽度
        bool normalize_input = true;       // 启用归一化

        // 与训练 config 完全一致:
        //   img_norm_cfg = dict(mean=[33.405], std=[78.795], to_rgb=False)
        //   预处理: (pixel - mean) / std
        float mean = 33.405f;
        float std = 78.795f;
    } input;
    
    struct OutputConfig {
        // 分类任务
        struct Classification {
            // 原来: {"正常","轻微磨损","中度磨损","严重磨损","故障"} ← 5个中文类，完全错误！
            // 修复: 与训练数据的 4 个类别一致，顺序对应 class_id 0/1/2/3
            std::vector<std::string> classes = {
                "denormal",      // 0: 正常
                "deballfault",   // 1: 滚动体故障
                "decagefault",   // 2: 保持架故障
                "deouterrace"    // 3: 外圈故障
            };
            float confidence_threshold = 0.7f; // 置信度阈值
        } classification;
        
        // 回归任务
        struct Regression {
            float min_value = 0.0f;        // 最小值
            float max_value = 10.0f;       // 最大值
        } regression;
        
        // 异常检测
        struct AnomalyDetection {
            float anomaly_threshold = 0.8f; // 异常阈值
            bool use_autoencoder = true;   // 使用自编码器
        } anomaly;
    } output;
    
    // 【修复4】推理配置 — 关闭缓存
    struct InferenceConfig {
        bool use_tensorrt = false;         // 使用TensorRT加速
        int max_batch_size = 1;            // 最大批量大小
        // 原来: enable_cache = true ← 缓存会把第一次错误结果永久缓存！
        bool enable_cache = false;         // 关闭推理缓存
        int cache_size = 100;              // 缓存大小
    } inference;
};

// ============================================================================
// 预测性维护配置
// ============================================================================

struct PredictiveMaintenanceConfig {
    // RUL（剩余使用寿命）预测
    struct RULPrediction {
        bool enable_rul_prediction = true; // 启用RUL预测
        int prediction_horizon = 30;       // 预测范围（天）
        float warning_rul = 15.0f;         // RUL警告阈值（天）
        float critical_rul = 7.0f;         // RUL临界阈值（天）
        
        // 预测模型
        struct PredictionModel {
            std::string model_type = "exponential_degradation";
            float degradation_rate = 0.01f; // 退化率
            float uncertainty = 0.1f;      // 不确定性
        } model;
    } rul;
    
    // 维护计划
    struct MaintenanceSchedule {
        int inspection_interval = 7;       // 检查间隔（天）
        int lubrication_interval = 90;     // 润滑间隔（天）
        int overhaul_interval = 365;       // 大修间隔（天）
        
        // 基于条件的维护
        bool condition_based_maintenance = true;
        float vibration_cbm_threshold = 2.0f; // 振动CBM阈值
        float temperature_cbm_threshold = 70.0f; // 温度CBM阈值
    } maintenance;
    
    // 历史数据分析
    struct HistoricalAnalysis {
        int max_history_days = 365;        // 最大历史天数
        bool enable_trend_analysis = true; // 启用趋势分析
        bool enable_seasonal_analysis = false; // 启用季节性分析
        bool enable_correlation_analysis = true; // 启用相关性分析
    } history;
};

// ============================================================================
// 报警配置
// ============================================================================

struct AlarmConfig {
    // 振动报警阈值
    struct VibrationThresholds {
        // 速度有效值（mm/s）
        struct Velocity {
            float normal_max = 1.8f;       // 正常最大值
            float warning = 2.8f;          // 警告阈值
            float alarm = 4.5f;            // 报警阈值
            float shutdown = 7.1f;         // 停机阈值
        } velocity;
        
        // 加速度峰值（g）
        struct Acceleration {
            float normal_max = 0.5f;       // 正常最大值
            float warning = 1.0f;          // 警告阈值
            float alarm = 2.0f;            // 报警阈值
            float shutdown = 4.0f;         // 停机阈值
        } acceleration;
        
        // 峭度（无量纲）
        struct Kurtosis {
            float normal_max = 3.5f;       // 正常最大值
            float warning = 4.0f;          // 警告阈值
            float alarm = 5.0f;            // 报警阈值
        } kurtosis;
    } thresholds;
    
    // 报警延迟
    struct AlarmDelays {
        int initial_delay = 0;             // 初始延迟（秒）
        int warning_delay = 10;            // 警告延迟（秒）
        int alarm_delay = 5;               // 报警延迟（秒）
        int shutdown_delay = 2;            // 停机延迟（秒）
    } delays;
    
    // 报警方式
    struct AlarmMethods {
        bool enable_visual = true;         // 视觉报警（LED）
        bool enable_audible = true;        // 声音报警（蜂鸣器）
        bool enable_sms = true;            // 短信报警
        bool enable_email = true;          // 邮件报警
        bool enable_relay = true;          // 继电器输出
        
        // 继电器控制
        struct RelayControl {
            int warning_relay_pin = 21;    // 警告继电器引脚
            int alarm_relay_pin = 20;      // 报警继电器引脚
            int shutdown_relay_pin = 16;   // 停机继电器引脚
        } relays;
    } methods;
};

// ============================================================================
// 显示和日志配置
// ============================================================================

struct DisplayLoggingConfig {
    // OLED显示配置
    struct OLEDDisplay {
        bool enabled = true;               // 启用OLED
        int i2c_address = 0x3C;            // I2C地址
        int refresh_rate = 1;              // 刷新率（Hz）
        
        // 显示内容
        struct DisplayContent {
            bool show_vibration = true;    // 显示振动值
            bool show_health_index = true; // 显示健康指数
            bool show_rul = true;          // 显示剩余寿命
            bool show_alarm_status = true; // 显示报警状态
            bool show_trend = false;       // 显示趋势图
        } content;
    } oled;
    
    // 数据记录
    struct DataLogging {
        std::string log_dir = "/var/log/bearing_vibration";
        
        // 记录频率
        struct LogFrequency {
            int raw_data = 10;             // 原始数据记录间隔（秒）
            int processed_data = 60;       // 处理数据记录间隔（秒）
            int features = 300;            // 特征记录间隔（秒）
            int health_index = 600;        // 健康指数记录间隔（秒）
        } frequency;
        
        // 数据保存
        struct DataStorage {
            bool save_raw_waveform = false; // 保存原始波形
            bool save_spectrum = true;     // 保存频谱
            bool save_features = true;     // 保存特征
            bool save_alarms = true;       // 保存报警记录
            int max_storage_days = 90;     // 最大存储天数
        } storage;
        
        // 数据格式
        std::string data_format = "csv";   // 数据格式（csv/json/binary）
        bool enable_compression = true;    // 启用压缩
    } logging;
    
    // 远程监控
    struct RemoteMonitoring {
        bool enabled = false;              // 启用远程监控
        std::string server_url = "http://192.168.1.100:8080";
        int upload_interval = 60;          // 上传间隔（秒）
        bool enable_realtime_stream = false; // 启用实时数据流
    } remote;
};

// ============================================================================
// 系统配置
// ============================================================================

struct SystemConfig {
    // 采样配置
    struct Sampling {
        float main_sample_rate = 50000.0f;  // 主采样率（Hz）
        float analysis_sample_rate = 100.0f; // 分析采样率（Hz）
        int buffer_size = 1024;            // 缓冲区大小
        bool enable_oversampling = false;  // 启用过采样
        int oversampling_rate = 4;         // 过采样率
    } sampling;
    
    // 自检配置
    struct SelfCheck {
        bool enable_self_check = true;     // 启用自检
        int check_interval = 300;          // 检查间隔（秒）
        
        // 检查项
        struct CheckItems {
            bool check_sensor = true;      // 检查传感器
            bool check_adc = true;         // 检查ADC
            bool check_memory = true;      // 检查内存
            bool check_temperature = true; // 检查温度
            bool check_communication = true; // 检查通信
        } items;
        
        // 阈值
        struct Thresholds {
            float adc_noise = 10.0f;       // ADC噪声阈值
            float memory_usage = 80.0f;    // 内存使用阈值（%）
            float cpu_temperature = 85.0f; // CPU温度阈值（℃）
        } thresholds;
    } self_check;
    
    // 电源管理
    struct PowerManagement {
        bool enable_power_saving = true;   // 启用省电模式
        int sleep_timeout = 3600;          // 睡眠超时（秒）
        float low_power_threshold = 20.0f; // 低电量阈值（%）
        
        // 电源模式
        struct PowerModes {
            bool enable_adaptive = true;   // 启用自适应模式
            int high_power_mode = 0;       // 高性能模式
            int normal_power_mode = 1;     // 正常模式
            int low_power_mode = 2;        // 低功耗模式
            int sleep_mode = 3;            // 睡眠模式
        } modes;
    } power;
    
    // 网络配置
    struct Network {
        bool enable_ethernet = true;       // 启用以太网
        bool enable_wifi = false;          // 启用WiFi
        std::string ip_address = "192.168.1.50";
        std::string subnet_mask = "255.255.255.0";
        std::string gateway = "192.168.1.1";
        std::string dns_server = "8.8.8.8";
    } network;
};

// ============================================================================
// 完整配置结构
// ============================================================================

struct BearingVibrationConfig {
    AD4134Config ad4134;
    VibrationAnalysisConfig analysis;
    BearingAssessmentConfig assessment;
    AIModelConfig ai_model;
    PredictiveMaintenanceConfig predictive_maintenance;
    AlarmConfig alarm;
    DisplayLoggingConfig display_logging;
    SystemConfig system;
    
    // 版本信息
    std::string version = "1.0.0";
    std::string config_date = "2024-01-01";
    std::string machine_id = "BEARING_MONITOR_001";
    
    // 配置管理方法
    bool loadFromFile(const std::string& filename);
    bool saveToFile(const std::string& filename);
    bool validate() const;
    std::string toJson(bool pretty = true) const;
    bool fromJson(const std::string& json_str);
    
    // 配置更新
    bool updateParameter(const std::string& category, 
                        const std::string& parameter, 
                        const std::string& value);
    
    // 配置备份
    bool backupConfig(const std::string& backup_dir);
    bool restoreConfig(const std::string& backup_file);
};

} // namespace BearingVibrationConfig

#endif // BEARING_VIBRATION_CONFIG_HPP