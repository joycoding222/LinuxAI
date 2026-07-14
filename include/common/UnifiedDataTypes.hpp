/**
  ******************************************************************************
  * @file    UnifiedDataTypes.hpp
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
#pragma once

#include <vector>
#include <string>
#include <memory>
#include <opencv2/opencv.hpp>
#include <cstdint>
#include "FrameworkBase.hpp"

namespace MultiProject {

// ============================================================================
// 统一数据结构
// ============================================================================

struct RawData {
    uint64_t timestamp;
    uint32_t sequence_number;
    std::string source_name;

    std::vector<cv::Mat> images;
    std::vector<float> sensor_data;
    std::vector<uint8_t> binary_data;

    struct Metadata {
        int width = 0;
        int height = 0;
        int channels = 0;
        float sample_rate = 0.0f;
        std::vector<float> calibration_params;
    } metadata;

    std::vector<uint8_t> serialize() const { return {}; }
    bool deserialize(const std::vector<uint8_t>&) { return false; }
};

struct ProcessedData {
    std::vector<float> features;
    std::vector<std::vector<float>> feature_maps;
    cv::Mat processed_image;

    struct Statistics {
        float mean    = 0.0f;
        float std_dev = 0.0f;
        float min     = 0.0f;
        float max     = 0.0f;
        float energy  = 0.0f;
    } stats;

    uint64_t processing_timestamp;
};

struct ModelInput {
    std::vector<cv::Mat> input_images;
    std::vector<std::vector<float>> input_tensors;
    std::vector<int> input_shapes;

    struct PreprocessInfo {
        bool normalize = true;
        std::vector<float> mean = {0.485f, 0.456f, 0.406f};
        std::vector<float> std  = {0.229f, 0.224f, 0.225f};
        bool resize       = true;
        int  target_width  = 224;
        int  target_height = 224;
    } preprocess_info;
};

struct ModelOutput {
    struct ClassificationResult {
        int   class_id   = -1;
        std::string class_name;
        float confidence = 0.0f;
        std::vector<float> probabilities;
    } classification;

    struct RegressionResult {
        float value       = 0.0f;
        float uncertainty = 0.0f;
        std::vector<float> predictions;
    } regression;

    struct DetectionResult {
        std::vector<cv::Rect>   bounding_boxes;
        std::vector<float>      confidences;
        std::vector<int>        class_ids;
        std::vector<std::string> labels;
    } detection;

    struct AnomalyResult {
        bool  is_anomaly   = false;
        float anomaly_score = 0.0f;
        std::string anomaly_type;
        float severity     = 0.0f;
    } anomaly;

    uint64_t    inference_time_us = 0;
    std::string model_version;
    float       model_confidence  = 0.0f;
};

struct SystemStatus {
    struct HardwareStatus {
        bool  cameras_healthy = false;
        bool  sensors_healthy = false;
        bool  gpio_healthy    = false;
        bool  spi_healthy     = false;
        bool  i2c_healthy     = false;
        float cpu_temperature = 0.0f;
        float memory_usage    = 0.0f;
        float disk_usage      = 0.0f;
    } hardware;

    struct SoftwareStatus {
        bool        acquisition_running = false;
        bool        processing_running  = false;
        bool        ai_running          = false;
        bool        display_running     = false;
        bool        features_running    = false;
        std::string current_state;
        uint32_t    frames_processed    = 0;
        uint32_t    errors_count        = 0;
    } software;

    struct PerformanceMetrics {
        float acquisition_fps   = 0.0f;
        float processing_fps    = 0.0f;
        float ai_inference_fps  = 0.0f;
        float total_latency_ms  = 0.0f;
        float cpu_usage_percent = 0.0f;
        float memory_usage_mb   = 0.0f;
    } performance;
};

struct DataLog {
    uint64_t    log_id = 0;
    std::string timestamp;
    ProjectType project_type;
    TaskType    task_type;

    RawData       raw_data;
    ProcessedData processed_data;
    ModelOutput   ai_results;
    SystemStatus  system_status;

    struct ErrorInfo {
        ErrorCode   error_code    = ErrorCode::SUCCESS;
        std::string error_message;
        std::string error_context;
    } error_info;

    std::string to_json()   const { return "{}"; }
    bool from_json(const std::string&) { return false; }
    bool save_to_file(const std::string&) const { return false; }
    bool load_from_file(const std::string&) { return false; }
};

// ============================================================================
// 菜单系统数据结构
// ============================================================================

/**
 * @brief 异常记录条目 — 持久化到 log/BearingVibration/ 或 log/FireDetection/
 *
 * 每次 AI 推理出异常（class_id != 0）时由 logging_loop 写入一条。
 * CSV 列顺序：
 *   timestamp, class_id, class_name, confidence, current_ma, image_path, error_reason
 */
struct AbnormalRecord {
    std::string timestamp;          // "YYYY-MM-DD HH:MM:SS"
    ProjectType project_type = ProjectType::UNKNOWN;
    int         class_id     = -1;
    std::string class_name;         // "外圈故障" / "fire" 等
    float       confidence   = 0.0f;
    float       current_ma   = 0.0f;
    std::string image_path;         // 火焰截图路径（轴承留空）
    std::string error_reason;       // 推理失败时的原因描述
};

/**
 * @brief 菜单 Project Status 页面的数据快照
 *
 * 由 logging_loop 在每次推理后通过 extended_features_->update_menu_snapshot() 更新。
 */
struct MenuSnapshot {
    // 检测状态
    enum class RunState { RUNNING, SUCCESS, FAILED } run_state = RunState::RUNNING;
    std::string fail_reason;            // run_state == FAILED 时有效

    // 最新推理结果
    std::string result_label;           // "正常" / "外圈故障" / "fire"
    float       result_confidence = 0.0f;
    std::string result_timestamp;       // 推理时间 "HH:MM:SS"

    // 输出状态
    float current_ma      = 4.0f;       // 当前 4-20mA 电流值
    bool  relay_bearing   = false;      // 轴承继电器状态
    bool  relay_fire      = false;      // 火焰继电器状态
};

// ============================================================================
// 统一接口类
// ============================================================================

class IDataAcquisition {
public:
    virtual ~IDataAcquisition() = default;
    virtual ErrorCode initialize() = 0;
    virtual ErrorCode acquire_data(RawData& data) = 0;
    virtual bool      is_ready() const = 0;
    virtual ErrorCode configure(const std::string& config_str) = 0;
    virtual SystemStatus::HardwareStatus diagnose() const = 0;
};

class IDataProcessor {
public:
    virtual ~IDataProcessor() = default;
    virtual ErrorCode process_data(const RawData& raw_data, ProcessedData& processed_data) = 0;
    virtual ErrorCode extract_features(const RawData& raw_data, std::vector<float>& features) = 0;
    virtual ErrorCode augment_data(RawData& data) = 0;
    virtual ErrorCode fuse_data(const std::vector<RawData>& multi_source_data, RawData& fused_data) = 0;
};

class IAIModel {
public:
    virtual ~IAIModel() = default;
    virtual ErrorCode load_model(const std::string& model_path) = 0;
    virtual ErrorCode unload_model() = 0;
    virtual ErrorCode infer(const ModelInput& input, ModelOutput& output) = 0;
    virtual ErrorCode infer_batch(const std::vector<ModelInput>& inputs, std::vector<ModelOutput>& outputs) = 0;
    virtual ErrorCode optimize_model() = 0;
    virtual ErrorCode quantize_model(bool use_int8 = true) = 0;
    virtual ErrorCode prune_model(float sparsity = 0.5f) = 0;
    virtual ErrorCode fine_tune(const std::vector<ModelInput>& inputs,
                                const std::vector<ModelOutput>& targets) = 0;
};

class IDisplayLogger {
public:
    virtual ~IDisplayLogger() = default;
    virtual ErrorCode display_text(const std::string& text, int line = 0) = 0;
    virtual ErrorCode display_image(const cv::Mat& image) = 0;
    virtual ErrorCode display_results(const ModelOutput& results) = 0;
    virtual ErrorCode display_status(const SystemStatus& status) = 0;
    virtual ErrorCode log_data(const DataLog& data_log) = 0;
    virtual std::vector<DataLog> get_recent_logs(int count = 100) = 0;
    virtual ErrorCode export_logs(const std::string& export_path) = 0;
    virtual TaskType  determine_task(const RawData& data) = 0;
    // 菜单系统：写入一条异常记录（class_id != 0 时调用）
    virtual ErrorCode save_abnormal_record(const AbnormalRecord& record,
                                           const cv::Mat& frame = cv::Mat()) = 0;
    // 菜单系统：读取指定项目近 7 天异常记录
    virtual ErrorCode load_week_abnormal(ProjectType pt,
                                         std::vector<AbnormalRecord>& out) = 0;
    // 菜单系统：导出近 7 天日志到目标目录
    virtual ErrorCode export_week_logs(const std::string& export_dir) = 0;
};

class IExtendedFeatures {
public:
    virtual ~IExtendedFeatures() = default;
    virtual ErrorCode check_for_updates() = 0;
    virtual ErrorCode perform_update() = 0;
    virtual ErrorCode switch_to_bootloader() = 0;
    virtual ErrorCode switch_to_application() = 0;
    virtual ErrorCode verify_checksum() = 0;
    virtual ErrorCode send_sms_alert(const std::string& message,
                                     const std::vector<std::string>& phone_numbers) = 0;
    virtual ErrorCode send_email_alert(const std::string& subject,
                                       const std::string& message) = 0;
    virtual ErrorCode connect_to_server(const std::string& server_url) = 0;
    virtual ErrorCode send_diagnostic_data(const SystemStatus& status) = 0;
    virtual ErrorCode auto_calibrate() = 0;
    virtual ErrorCode set_power_mode(int mode) = 0;
    virtual float     get_battery_level() = 0;
};

} // namespace MultiProject