/**
  ******************************************************************************
  * @file    FireDetectionProject.cpp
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
#include "FireDetectionProject.hpp"
#include <chrono>
#include <thread>
#include <iostream>
#include <ctime>

namespace MultiProject {

// ── 火焰分类名称 ──────────────────────────────────────────────
static const char* fire_class_name(int id) {
    switch (id) {
        case 0: return "正常";
        case 1: return "火焰";
        default: return "未知";
    }
}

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

class FireDetectionProject::ProcessingPipeline {
public:
    ErrorCode process_frame(const RawData&, DataLog&) { return ErrorCode::SUCCESS; }
    ErrorCode fuse_multi_camera_data(const std::vector<RawData>&, RawData&) { return ErrorCode::SUCCESS; }
};

class FireDetectionProject::AlarmManager {
public:
    ErrorCode check_for_alarms(const ModelOutput&) { return ErrorCode::SUCCESS; }
    ErrorCode send_immediate_alarm(const std::string&) { return ErrorCode::SUCCESS; }
    ErrorCode configure_alarm_thresholds(const std::string&) { return ErrorCode::SUCCESS; }
};

class FireDetectionProject::PerformanceOptimizer {
public:
    ErrorCode optimize_for_real_time() { return ErrorCode::SUCCESS; }
    ErrorCode adjust_parameters_based_on_load() { return ErrorCode::SUCCESS; }
};

// ============================================================================
// 构造 / 析构
// ============================================================================

FireDetectionProject::FireDetectionProject()
    : data_acquisition_(std::make_unique<DataAcquisitionFramework>()),
      data_processing_(std::make_unique<DataProcessingFramework>()),
      ai_model_(std::make_unique<AIModelFramework>(ProjectType::FIRE_DETECTION)),
      display_logger_(std::make_unique<DisplayLoggingFramework>()),
      extended_features_(std::make_unique<ExtendedFeaturesFramework>()),
      processing_pipeline_(std::make_unique<ProcessingPipeline>()),
      alarm_manager_(std::make_unique<AlarmManager>()),
      performance_optimizer_(std::make_unique<PerformanceOptimizer>()) {}

FireDetectionProject::~FireDetectionProject() {
    stop();
    shutdown();
}

// ============================================================================
// initialize
// ============================================================================

ErrorCode FireDetectionProject::initialize(const std::string& config_path) {
    (void)config_path;
    std::cout << "Initializing Fire Detection Project" << std::endl;

    auto status = data_acquisition_->initialize();
    if (status != ErrorCode::SUCCESS) return status;

    status = ai_model_->load_model(MODEL_PATH);
    if (status != ErrorCode::SUCCESS) return status;

    // 注册 PWR_OFF 掉电回调
    extended_features_->set_shutdown_callback([this]() {
        std::cerr << "[PWR_OFF] 火焰检测项目：停止所有线程..." << std::endl;
        running_ = false;
        raw_queue_.stop();
        result_queue_.stop();
    });
    extended_features_->initialize_pwr_off();

    // ── 启动 OLED 菜单 ────────────────────────────────────────
    if (extended_features_->initialize_menu(display_logger_.get()) != ErrorCode::SUCCESS) {
        std::cerr << "[Menu] OLED 菜单初始化失败（可忽略）" << std::endl;
    }

    // 清理超期日志
    display_logger_->purge_old_logs();

    initialized_ = true;
    return ErrorCode::SUCCESS;
}

// ============================================================================
// start / stop / shutdown
// ============================================================================

ErrorCode FireDetectionProject::start() {
    if (!initialized_) return ErrorCode::NOT_INITIALIZED;
    if (running_) return ErrorCode::ALREADY_INITIALIZED;
    running_ = true;
    acquisition_thread_ = std::thread(&FireDetectionProject::acquisition_loop, this);
    processing_thread_  = std::thread(&FireDetectionProject::processing_loop, this);
    logging_thread_     = std::thread(&FireDetectionProject::logging_loop, this);
    return ErrorCode::SUCCESS;
}

ErrorCode FireDetectionProject::stop() {
    running_ = false;
    raw_queue_.stop();
    result_queue_.stop();
    if (acquisition_thread_.joinable()) acquisition_thread_.join();
    if (processing_thread_.joinable())  processing_thread_.join();
    if (logging_thread_.joinable())     logging_thread_.join();
    return ErrorCode::SUCCESS;
}

ErrorCode FireDetectionProject::shutdown() {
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

void FireDetectionProject::acquisition_loop() {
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
        // 限速：模拟模式下图片读取极快，火焰推理约需 0.5~2 秒/帧。
        std::this_thread::sleep_for(std::chrono::milliseconds(200));
    }
}

// ============================================================================
// processing_loop
// 新增：
//   1. 推理成功后更新菜单快照（update_menu_snapshot）
//   2. 火焰告警（class_id=1）：保存 AbnormalRecord + 截图（merged 图像）
//   3. 推理失败时快照状态标为 FAILED
// ============================================================================

void FireDetectionProject::processing_loop() {
    extended_features_->output_standby();

    MenuSnapshot snap;
    snap.run_state = MenuSnapshot::RunState::RUNNING;
    extended_features_->update_menu_snapshot(snap);

    while (running_) {
        ++diag_proc_loop_iter_;

        RawData raw;
        if (!raw_queue_.pop(raw)) break;
        ++diag_proc_got_raw_;

        if (raw.images.size() < 3) continue;

        // ── 融合三路图像 ──────────────────────────────────────────
        ProcessedData processed;
        if (data_processing_->process_data(raw, processed) != ErrorCode::SUCCESS
                || processed.processed_image.empty()) {
            std::cerr << "[Fire] process_data 失败，跳过本帧" << std::endl;
            continue;
        }
        ++diag_proc_fuse_done_;

        // ── AI 推理 ───────────────────────────────────────────────
        ModelInput input;
        input.input_images.push_back(processed.processed_image);
        ModelOutput output;
        ++diag_proc_infer_start_;
        auto status = ai_model_->infer(input, output);
        ++diag_proc_infer_done_;

        if (status == ErrorCode::SUCCESS) {
            int   cid  = output.classification.class_id;
            float conf = output.classification.confidence;

            // ── 阈值过滤 ──────────────────────────────────────────
            const float thresh = extended_features_->get_conf_threshold();
            const int   delay  = extended_features_->get_alarm_delay();
            bool is_anomaly = (cid != 0) && (conf >= thresh);

            static std::chrono::steady_clock::time_point fire_first_tp{};
            static bool fire_in_delay = false;

            if (!is_anomaly) {
                fire_in_delay = false;
                fire_first_tp = {};
            } else if (delay > 0) {
                auto now_tp = std::chrono::steady_clock::now();
                if (!fire_in_delay) {
                    fire_in_delay = true;
                    fire_first_tp = now_tp;
                }
                auto elapsed_s = std::chrono::duration_cast<std::chrono::seconds>(
                    now_tp - fire_first_tp).count();
                if (elapsed_s < delay) {
                    is_anomaly = false;
                    std::cout << "[Fire] 报警延迟中 " << elapsed_s
                              << "/" << delay << "s  (conf=" << conf << ")" << std::endl;
                }
            }

            // ── 输出 4-20mA / RS485 ───────────────────────────────
            if (!is_anomaly) {
                ModelOutput normal_output = output;
                normal_output.classification.class_id = 0;
                extended_features_->output_ai_result_current(normal_output);
            } else {
                extended_features_->output_ai_result_current(output);
            }
            ++diag_proc_output_;

            // ── 菜单快照 ──────────────────────────────────────────
            snap.run_state         = MenuSnapshot::RunState::SUCCESS;
            snap.fail_reason       = "";
            snap.result_label      = fire_class_name(cid);
            snap.result_confidence = conf;
            snap.result_timestamp  = current_time_hhmm();
            snap.relay_bearing     = false;
            snap.relay_fire        = is_anomaly;
            const float FIRE_RATED[2] = {14.0f, 20.0f};
            snap.current_ma = is_anomaly && (cid >= 0 && cid < 2)
                ? 8.0f + (FIRE_RATED[cid] - 8.0f) * conf
                : 14.0f;
            extended_features_->update_menu_snapshot(snap);
            ++diag_proc_snapshot_;

            // ── 火焰告警：保存异常记录 + 截图 ────────────────────
            if (is_anomaly) {
                AbnormalRecord rec;
                rec.timestamp    = current_datetime();
                rec.project_type = ProjectType::FIRE_DETECTION;
                rec.class_id     = cid;
                rec.class_name   = fire_class_name(cid);
                rec.confidence   = conf;
                rec.current_ma   = snap.current_ma;
                display_logger_->save_abnormal_record(rec, processed.processed_image);
                ++diag_proc_save_rec_;
            }

            // ── 推入 result_queue ─────────────────────────────────
            DataLog log;
            log.timestamp    = std::to_string(raw.timestamp);
            log.project_type = ProjectType::FIRE_DETECTION;
            log.ai_results   = output;
            result_queue_.push(log);
            ++diag_proc_pushed_;

        } else {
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

void FireDetectionProject::logging_loop() {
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

ErrorCode FireDetectionProject::calibrate_cameras() {
    return data_acquisition_->adjust_camera_exposure(0, -1.0f);
}
ErrorCode FireDetectionProject::run_self_test() {
    auto status = data_acquisition_->diagnose();
    std::cout << "Hardware: cameras=" << status.cameras_healthy << std::endl;
    return ErrorCode::SUCCESS;
}
bool FireDetectionProject::is_running() const { return running_; }
SystemStatus FireDetectionProject::get_system_status() const {
    std::lock_guard<std::mutex> lock(status_mutex_);
    return current_status_;
}
std::vector<DataLog> FireDetectionProject::get_recent_detections(int count) {
    return display_logger_->get_recent_logs(count);
}
ErrorCode FireDetectionProject::update_config(const std::string&) { return ErrorCode::SUCCESS; }
std::string FireDetectionProject::get_config() const { return "{}"; }
ErrorCode FireDetectionProject::perform_detection(bool) { return ErrorCode::SUCCESS; }
ErrorCode FireDetectionProject::export_results(const std::string& path) {
    return display_logger_->export_logs(path);
}
void FireDetectionProject::enableSimulation(bool enable, const std::string& dataPath) {
    if (data_acquisition_) data_acquisition_->enableSimulation(enable, dataPath);
}

} // namespace MultiProject

