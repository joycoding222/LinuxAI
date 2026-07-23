/**
  ******************************************************************************
  * @file    BearingVibrationProject.cpp
  * @author  工科女的日常:The Daily Life of An Engineering Girl - RedBook - NewCoder - CSDN_ WeChat Official Account
  * @details link——RedBook: http://xhslink.com/a/ipmoHKmrFZWfb     NewCoder:https://www.nowcoder.com/share/jump/7241315122413047270
  * @version V1.0.0
  * @date    8-April-2026
  * @brief   Source Code File
  ******************************************************************************
  * @attention
  * Copyright (c) 2026-2036 The Daily Life of An Engineering Girl(工科女的日常).
  * All rights reserved.
  *
  * *----------------------------------------------------------------------------*/
#include "BearingVibrationProject.hpp"
#include <chrono>
#include <thread>
#include <iostream>
#include <ctime>
#include <iomanip>
#include <sstream>

namespace MultiProject {

// ── 轴承分类名称（与 class_id 对应）────────────────────────────
static const char* bearing_class_name(int id) 
{
    switch (id) {
    case 0: return "正常";       // Normal
    case 1: return "滚动体故障"; // Ball Fault
    case 2: return "保持架故障";   // Cage Fault
    case 3: return "外圈故障";   // Outer Race
    default: return "未知";
    }
}

// ── 当前时间字符串 ─────────────────────────────────────────────
static std::string current_datetime() {
    std::time_t t = std::time(nullptr);
    char buf[24];
    std::strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S", std::localtime(&t));
    return buf;
}
static std::string current_time_hhmm() {
    std::time_t t = std::time(nullptr);
    char buf[8];
    std::strftime(buf, sizeof(buf), "%H:%M", std::localtime(&t));
    return buf;
}

// ============================================================================
// 辅助类占位实现
// ============================================================================

class BearingVibrationProject::VibrationAnalyzer {
public:
    ErrorCode analyze_time_domain(const std::vector<float>& data, std::vector<float>& features) {
        if (data.empty()) return ErrorCode::SUCCESS;
        float rms = 0, peak = 0;
        for (float v : data) { rms += v * v; if (std::abs(v) > peak) peak = std::abs(v); }
        rms = std::sqrt(rms / data.size());
        features.push_back(rms); features.push_back(peak);
        return ErrorCode::SUCCESS;
    }
    ErrorCode analyze_frequency_domain(const std::vector<float>&, std::vector<float>&) { return ErrorCode::SUCCESS; }
    ErrorCode detect_anomalies(const std::vector<float>&, std::vector<AnomalyDetection>&) { return ErrorCode::SUCCESS; }
};

class BearingVibrationProject::PredictiveMaintenance {
public:
    ErrorCode update_model(const std::vector<DataLog>&) { return ErrorCode::SUCCESS; }
    ErrorCode predict_remaining_useful_life(float& rul) { rul = 1000; return ErrorCode::SUCCESS; }
    ErrorCode calculate_health_index(float& health) { health = 0.9f; return ErrorCode::SUCCESS; }
};

class BearingVibrationProject::VibrationAlarmManager {
public:
    ErrorCode evaluate_vibration_levels(const std::vector<float>&, std::string& alarm_level) {
        alarm_level = "NORMAL"; return ErrorCode::SUCCESS;
    }
    ErrorCode check_trend_alarms(const std::vector<DataLog>&) { return ErrorCode::SUCCESS; }
};

// ============================================================================
// 构造 / 析构
// ============================================================================

BearingVibrationProject::BearingVibrationProject()
    : data_acquisition_(std::make_unique<DataAcquisitionFramework>()),
      data_processing_(std::make_unique<DataProcessingFramework>()),
      ai_model_(std::make_unique<AIModelFramework>(ProjectType::BEARING_VIBRATION)),
      display_logger_(std::make_unique<DisplayLoggingFramework>()),
      extended_features_(std::make_unique<ExtendedFeaturesFramework>()),
      vibration_analyzer_(std::make_unique<VibrationAnalyzer>()),
      predictive_maintenance_(std::make_unique<PredictiveMaintenance>()),
      alarm_manager_(std::make_unique<VibrationAlarmManager>()) {}

BearingVibrationProject::~BearingVibrationProject() {
    stop();
    shutdown();
}

// ============================================================================
// initialize
// ============================================================================

ErrorCode BearingVibrationProject::initialize(const std::string& config_path) {
    (void)config_path;
    std::cout << "Initializing Bearing Vibration Project" << std::endl;

    auto status = data_acquisition_->initialize();
    if (status != ErrorCode::SUCCESS) return status;

    std::cout << "Loading AI model from: " << MODEL_PATH << std::endl;
    status = ai_model_->load_model(MODEL_PATH);
    if (status != ErrorCode::SUCCESS) {
        std::cerr << "模型加载失败: " << MODEL_PATH << std::endl;
        return status;
    }
    std::cout << "模型加载成功" << std::endl;

    // 注册 PWR_OFF 掉电回调
    extended_features_->set_shutdown_callback([this]() {
        std::cerr << "[PWR_OFF] 轴承振动项目：停止所有线程..." << std::endl;
        running_ = false;
        raw_queue_.stop();
        result_queue_.stop();
    });
    extended_features_->initialize_pwr_off();

    // ── 启动 OLED 菜单 ────────────────────────────────────────
    if (extended_features_->initialize_menu(display_logger_.get()) != ErrorCode::SUCCESS) {
        std::cerr << "[Menu] OLED 菜单初始化失败（可忽略，不影响主功能）" << std::endl;
    }

    // 清理超期日志（启动时执行一次）
    display_logger_->purge_old_logs();

    initialized_ = true;
    return ErrorCode::SUCCESS;
}

// ============================================================================
// start / stop / shutdown
// ============================================================================

ErrorCode BearingVibrationProject::start() {
    if (!initialized_) return ErrorCode::NOT_INITIALIZED;
    if (running_) return ErrorCode::ALREADY_INITIALIZED;
    running_ = true;
    acquisition_thread_ = std::thread(&BearingVibrationProject::acquisition_loop, this);
    processing_thread_  = std::thread(&BearingVibrationProject::processing_loop, this);
    logging_thread_     = std::thread(&BearingVibrationProject::logging_loop, this);
    return ErrorCode::SUCCESS;
}

ErrorCode BearingVibrationProject::stop() {
    running_ = false;
    raw_queue_.stop();
    result_queue_.stop();
    if (acquisition_thread_.joinable()) acquisition_thread_.join();
    if (processing_thread_.joinable())  processing_thread_.join();
    if (logging_thread_.joinable())     logging_thread_.join();
    return ErrorCode::SUCCESS;
}

ErrorCode BearingVibrationProject::shutdown() {
    stop();
    extended_features_->shutdown_menu();
    data_acquisition_->stop_streaming();
    ai_model_->unload_model();
    initialized_ = false;
    return ErrorCode::SUCCESS;
}

// ============================================================================
// acquisition_loop
// ============================================================================

void BearingVibrationProject::acquisition_loop() {
    data_acquisition_->start_streaming();
    while (running_) {
        ++diag_acq_loop_iter_;
        RawData raw;
        if (data_acquisition_->acquire_data(raw) == ErrorCode::SUCCESS) {
            ++diag_acq_got_data_;
            raw_queue_.push(raw);
            ++diag_acq_pushed_;
        } else {
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
            continue;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(500));
    }
}

// ============================================================================
// processing_loop
// 新增：
//   1. 推理成功后更新菜单快照（update_menu_snapshot）
//   2. 异常结果（class_id != 0）保存 AbnormalRecord
//   3. 推理失败时快照状态标为 FAILED
// ============================================================================

void BearingVibrationProject::processing_loop() {
    std::cout << "【调试】processing_loop 已启动" << std::endl;
    extended_features_->output_standby();

    MenuSnapshot snap;
    snap.run_state = MenuSnapshot::RunState::RUNNING;
    extended_features_->update_menu_snapshot(snap);

    while (running_) {
        ++diag_proc_loop_iter_;

        RawData raw;
        if (!raw_queue_.pop(raw)) break;   // 队列停止时退出
        ++diag_proc_got_raw_;

        // ── CWT 处理 ──────────────────────────────────────────────
        ProcessedData processed;
        auto status = data_processing_->process_data(raw, processed);
        if (status != ErrorCode::SUCCESS) {
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
            continue;
        }
        if (processed.processed_image.empty()) continue;

        double imgMin, imgMax;
        cv::minMaxLoc(processed.processed_image, &imgMin, &imgMax);
        if (imgMax == 0) continue;
        ++diag_proc_cwt_done_;

        // ── AI 推理 ───────────────────────────────────────────────
        ModelInput input;
        input.input_images.push_back(processed.processed_image);
        ModelOutput output;
        ++diag_proc_infer_start_;
        status = ai_model_->infer(input, output);
        ++diag_proc_infer_done_;

        if (status == ErrorCode::SUCCESS) {
            std::cout << "【调试】推理成功 class="
                      << output.classification.class_id
                      << " conf=" << output.classification.confidence << std::endl;

            int   cid  = output.classification.class_id;
            float conf = output.classification.confidence;

            const float thresh = extended_features_->get_conf_threshold();
            const int   delay  = extended_features_->get_alarm_delay();
            bool is_anomaly = (cid != 0) && (conf >= thresh);

            static std::chrono::steady_clock::time_point first_anomaly_tp{};
            static bool in_alarm_delay = false;

            if (!is_anomaly) {
                in_alarm_delay   = false;
                first_anomaly_tp = {};
            } else if (delay > 0) {
                auto now_tp = std::chrono::steady_clock::now();
                if (!in_alarm_delay) {
                    in_alarm_delay   = true;
                    first_anomaly_tp = now_tp;
                }
                auto elapsed_s = std::chrono::duration_cast<std::chrono::seconds>(
                    now_tp - first_anomaly_tp).count();
                if (elapsed_s < delay) {
                    is_anomaly = false;
                    std::cout << "【阈值】报警延迟中 " << elapsed_s
                              << "/" << delay << "s  (conf=" << conf << ")" << std::endl;
                }
            }

            // ── 输出 4-20mA / RS485 ──────────────────────────────
            if (!is_anomaly) {
                ModelOutput normal_output = output;
                normal_output.classification.class_id  = 0;
                normal_output.classification.confidence = conf;
                extended_features_->output_ai_result_current(normal_output);
            } else {
                extended_features_->output_ai_result_current(output);
            }
            ++diag_proc_output_;

            // ── 菜单快照 ──────────────────────────────────────────
            snap.run_state          = MenuSnapshot::RunState::SUCCESS;
            snap.fail_reason        = "";
            snap.result_label       = bearing_class_name(cid);
            snap.result_confidence  = conf;
            snap.result_timestamp   = current_time_hhmm();
            snap.relay_bearing      = is_anomaly;
            snap.relay_fire         = false;
            const float MA_TABLE[4] = {11.0f, 14.0f, 17.0f, 20.0f};
            snap.current_ma = is_anomaly && (cid >= 0 && cid < 4)
                ? 8.0f + (MA_TABLE[cid] - 8.0f) * conf
                : 11.0f;
            extended_features_->update_menu_snapshot(snap);
            ++diag_proc_snapshot_;

            // ── 异常记录 ──────────────────────────────────────────
            if (is_anomaly) {
                AbnormalRecord rec;
                rec.timestamp    = current_datetime();
                rec.project_type = ProjectType::BEARING_VIBRATION;
                rec.class_id     = cid;
                rec.class_name   = bearing_class_name(cid);
                rec.confidence   = conf;
                rec.current_ma   = snap.current_ma;
                rec.image_path   = "";
                display_logger_->save_abnormal_record(rec);
                ++diag_proc_save_rec_;
            }

            // ── 结果推入日志队列 ──────────────────────────────────
            DataLog log;
            log.timestamp    = std::to_string(raw.timestamp);
            log.project_type = ProjectType::BEARING_VIBRATION;
            log.ai_results   = output;
            result_queue_.push(log);
            ++diag_proc_pushed_;

        } else {
            std::cerr << "【调试】推理失败 ErrorCode=" << static_cast<int>(status) << std::endl;
            extended_features_->output_infer_failed();

            snap.run_state   = MenuSnapshot::RunState::FAILED;
            snap.fail_reason = "推理失败";
            snap.current_ma  = 5.0f;
            extended_features_->update_menu_snapshot(snap);
        }
    }
}

// ============================================================================
// logging_loop
// ============================================================================

void BearingVibrationProject::logging_loop() {
    std::cout << "【调试】logging_loop 已启动" << std::endl;
    while (running_) {
        ++diag_log_loop_iter_;
        DataLog log;
        if (!result_queue_.pop(log)) break;
        display_logger_->log_data(log);
        display_logger_->display_results(log.ai_results);
    }
}

// ============================================================================
// 其他接口
// ============================================================================

ErrorCode BearingVibrationProject::calibrate_sensors() {
    return data_acquisition_->calibrate_ad4134();
}

ErrorCode BearingVibrationProject::run_diagnostic_test() {
    auto status = data_acquisition_->diagnose();
    std::cout << "Hardware: sensors=" << status.sensors_healthy << std::endl;
    return ErrorCode::SUCCESS;
}

bool BearingVibrationProject::is_running() const { return running_; }

SystemStatus BearingVibrationProject::get_system_status() const {
    std::lock_guard<std::mutex> lock(status_mutex_);
    return current_status_;
}

std::vector<DataLog> BearingVibrationProject::get_vibration_history(int /*hours*/) { return {}; }
ErrorCode BearingVibrationProject::update_config(const std::string&) { return ErrorCode::SUCCESS; }
std::string BearingVibrationProject::get_config() const { return "{}"; }
ErrorCode BearingVibrationProject::monitor_vibration(bool) { return ErrorCode::SUCCESS; }
ErrorCode BearingVibrationProject::generate_report(const std::string&) { return ErrorCode::SUCCESS; }

ErrorCode BearingVibrationProject::analyze_vibration_trend(const std::vector<DataLog>&,
                                                           std::string& trend) {
    trend = "Stable trend"; return ErrorCode::SUCCESS;
}
ErrorCode BearingVibrationProject::predict_maintenance_schedule(const std::vector<DataLog>&,
                                                                std::chrono::system_clock::time_point& tp) {
    tp = std::chrono::system_clock::now() + std::chrono::hours(24 * 30);
    return ErrorCode::SUCCESS;
}

void BearingVibrationProject::enableSimulation(bool enable, const std::string& dataPath) {
    if (data_acquisition_) data_acquisition_->enableSimulation(enable, dataPath);
}

} // namespace MultiProject
