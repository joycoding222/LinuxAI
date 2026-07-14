/**
  ******************************************************************************
  * @file    FireDetectionProject.hpp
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

namespace MultiProject {

class FireDetectionProject {
public:
    FireDetectionProject();
    ~FireDetectionProject();

    ErrorCode initialize(const std::string& config_path = "");
    ErrorCode start();
    ErrorCode stop();
    ErrorCode shutdown();

    ErrorCode perform_detection(bool continuous = true);
    ErrorCode calibrate_cameras();
    ErrorCode run_self_test();
    ErrorCode export_results(const std::string& output_path);

    bool is_running() const;
    SystemStatus get_system_status() const;
    std::vector<DataLog> get_recent_detections(int count = 10);

    ErrorCode update_config(const std::string& config_json);
    std::string get_config() const;

    void enableSimulation(bool enable, const std::string& dataPath = "");

    // ── 诊断接口（供 main.cpp 心跳打印使用）─────────────────────
    size_t raw_queue_size()    const { return const_cast<ConcurrentQueue<RawData>&>(raw_queue_).size(); }
    size_t result_queue_size() const { return const_cast<ConcurrentQueue<DataLog>&>(result_queue_).size(); }

    // 诊断心跳计数器（public，原子操作，读取无需加锁）
    std::atomic<uint64_t> diag_acq_loop_iter_{0};    // acquisition_loop 每轮迭代
    std::atomic<uint64_t> diag_acq_got_data_{0};     // 成功获取到三路图像帧
    std::atomic<uint64_t> diag_acq_pushed_{0};       // 数据推入 raw_queue_
    std::atomic<uint64_t> diag_proc_loop_iter_{0};   // processing_loop 每轮迭代
    std::atomic<uint64_t> diag_proc_got_raw_{0};     // 从 raw_queue_ 取到数据
    std::atomic<uint64_t> diag_proc_fuse_done_{0};   // 三路图像融合完成（process_data）
    std::atomic<uint64_t> diag_proc_infer_start_{0}; // 开始 AI 推理
    std::atomic<uint64_t> diag_proc_infer_done_{0};  // 推理完成（成功+失败）
    std::atomic<uint64_t> diag_proc_output_{0};      // output_ai_result_current 完成
    std::atomic<uint64_t> diag_proc_snapshot_{0};    // update_menu_snapshot 完成
    std::atomic<uint64_t> diag_proc_save_rec_{0};    // save_abnormal_record 完成（火焰告警）
    std::atomic<uint64_t> diag_proc_pushed_{0};      // 结果推入 result_queue_
    std::atomic<uint64_t> diag_log_loop_iter_{0};    // logging_loop 每轮迭代

private:
    std::unique_ptr<DataAcquisitionFramework>  data_acquisition_;
    std::unique_ptr<DataProcessingFramework>   data_processing_;   // 融合预处理
    std::unique_ptr<AIModelFramework>          ai_model_;
    std::unique_ptr<DisplayLoggingFramework>   display_logger_;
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

    class ProcessingPipeline;
    class AlarmManager;
    class PerformanceOptimizer;

    std::unique_ptr<ProcessingPipeline> processing_pipeline_;
    std::unique_ptr<AlarmManager> alarm_manager_;
    std::unique_ptr<PerformanceOptimizer> performance_optimizer_;
};

} // namespace MultiProject

