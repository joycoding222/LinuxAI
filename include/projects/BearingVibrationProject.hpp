/**
  ******************************************************************************
  * @file    BearingVibrationProject.hpp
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

#include "../common/UnifiedDataTypes.hpp"
#include "../common/ConcurrentQueue.hpp"
#include "../frameworks/DataAcquisitionFramework.hpp"
#include "../frameworks/DataProcessingFramework.hpp"   // 必须包含
#include "../frameworks/AIModelFramework.hpp"
#include "../frameworks/DisplayLoggingFramework.hpp"
#include "../frameworks/ExtendedFeaturesFramework.hpp"
#include <memory>
#include <atomic>
#include <thread>
#include <chrono>

namespace MultiProject {

struct AnomalyDetection {
    std::string type;
    float severity;
};

class BearingVibrationProject {
public:
    BearingVibrationProject();
    ~BearingVibrationProject();

    ErrorCode initialize(const std::string& config_path = "");
    ErrorCode start();
    ErrorCode stop();
    ErrorCode shutdown();

    ErrorCode monitor_vibration(bool continuous = true);
    ErrorCode calibrate_sensors();
    ErrorCode run_diagnostic_test();
    ErrorCode generate_report(const std::string& output_path);

    ErrorCode analyze_vibration_trend(const std::vector<DataLog>& historical_data,
                                     std::string& trend_analysis);
    ErrorCode predict_maintenance_schedule(const std::vector<DataLog>& operational_data,
                                          std::chrono::system_clock::time_point& next_maintenance);

    bool is_running() const;
    SystemStatus get_system_status() const;
    std::vector<DataLog> get_vibration_history(int hours = 24);

    ErrorCode update_config(const std::string& config_json);
    std::string get_config() const;

    void enableSimulation(bool enable, const std::string& dataPath = "");

    // ── 诊断接口（供 main.cpp 心跳打印使用）─────────────────────
    size_t raw_queue_size()    const { return const_cast<ConcurrentQueue<RawData>&>(raw_queue_).size(); }
    size_t result_queue_size() const { return const_cast<ConcurrentQueue<DataLog>&>(result_queue_).size(); }

    // 诊断心跳计数器（public，原子操作，读取无需加锁）
    std::atomic<uint64_t> diag_acq_loop_iter_{0};
    std::atomic<uint64_t> diag_acq_got_data_{0};
    std::atomic<uint64_t> diag_acq_pushed_{0};
    std::atomic<uint64_t> diag_proc_loop_iter_{0};
    std::atomic<uint64_t> diag_proc_got_raw_{0};
    std::atomic<uint64_t> diag_proc_cwt_done_{0};
    std::atomic<uint64_t> diag_proc_infer_start_{0};
    std::atomic<uint64_t> diag_proc_infer_done_{0};
    std::atomic<uint64_t> diag_proc_output_{0};
    std::atomic<uint64_t> diag_proc_snapshot_{0};
    std::atomic<uint64_t> diag_proc_save_rec_{0};
    std::atomic<uint64_t> diag_proc_pushed_{0};
    std::atomic<uint64_t> diag_log_loop_iter_{0};

private:
    std::unique_ptr<DataAcquisitionFramework> data_acquisition_;
    std::unique_ptr<DataProcessingFramework> data_processing_;   // 新增
    std::unique_ptr<AIModelFramework> ai_model_;
    std::unique_ptr<DisplayLoggingFramework> display_logger_;
    std::unique_ptr<ExtendedFeaturesFramework> extended_features_;

    std::thread acquisition_thread_;
    std::thread processing_thread_;
    std::thread logging_thread_;
    std::atomic<bool> running_{false};
    std::atomic<bool> initialized_{false};

    ConcurrentQueue<RawData> raw_queue_;
    ConcurrentQueue<DataLog> result_queue_;

    SystemStatus current_status_;
    mutable std::mutex status_mutex_;

    void acquisition_loop();
    void processing_loop();
    void logging_loop();

    class VibrationAnalyzer;
    class PredictiveMaintenance;
    class VibrationAlarmManager;

    std::unique_ptr<VibrationAnalyzer> vibration_analyzer_;
    std::unique_ptr<PredictiveMaintenance> predictive_maintenance_;
    std::unique_ptr<VibrationAlarmManager> alarm_manager_;
};

} // namespace MultiProject
