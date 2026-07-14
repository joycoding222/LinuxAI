/**
  ******************************************************************************
  * @file    DisplayLoggingFramework.hpp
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
#include <string>
#include <vector>
#include <memory>
#include <mutex>
#include <fstream>
#include <opencv2/opencv.hpp>

namespace MultiProject {

class DisplayLoggingFramework : public IDisplayLogger {
public:
    DisplayLoggingFramework();
    ~DisplayLoggingFramework() override;

    // ── 原有显示 / 日志接口 ──────────────────────────────────
    ErrorCode display_text(const std::string& text, int line = 0) override;
    ErrorCode display_image(const cv::Mat& image) override;
    ErrorCode display_results(const ModelOutput& results) override;
    ErrorCode display_status(const SystemStatus& status) override;

    ErrorCode log_data(const DataLog& data_log) override;
    std::vector<DataLog> get_recent_logs(int count = 100) override;
    ErrorCode export_logs(const std::string& export_path) override;
    TaskType  determine_task(const RawData& data) override;

    // ── 菜单系统：异常记录持久化 ─────────────────────────────

    /**
     * @brief 将一条异常记录追加到当天 CSV 并（可选）保存截图
     *
     * 路径规则：
     *   轴承：log/BearingVibration/YYYY-MM-DD.csv
     *   火焰：log/FireDetection/YYYY-MM-DD.csv
     *         截图：log/FireDetection/images/YYYY-MM-DD_HH-MM-SS.jpg
     * 超过 7 天的文件由 purge_old_logs() 自动清理。
     *
     * @param record  异常条目（project_type 必填）
     * @param frame   火焰检测时传入当前帧；轴承或不需要截图时传 cv::Mat()
     */
    ErrorCode save_abnormal_record(const AbnormalRecord& record,
                                   const cv::Mat& frame = cv::Mat()) override;

    /**
     * @brief 从磁盘读取指定项目近 7 天所有异常记录（按时间升序）
     */
    ErrorCode load_week_abnormal(ProjectType pt,
                                  std::vector<AbnormalRecord>& out) override;

    /**
     * @brief 导出近 7 天两个项目的异常日志与截图到目标目录
     *
     * 输出结构：
     *   <export_dir>/
     *     BearingVibration/YYYY-MM-DD.csv …
     *     FireDetection/YYYY-MM-DD.csv …
     *     FireDetection/images/[*].jpg …
     *     export_manifest.txt
     *
     * @param export_dir  目标根目录（不存在时自动创建）
     */
    ErrorCode export_week_logs(const std::string& export_dir) override;

    /**
     * @brief 清理两个项目目录中超过 7 天的文件（启动时和每天定时调用）
     */
    void purge_old_logs();

private:
    std::ofstream        log_file_;
    std::mutex           log_mutex_;
    std::string          log_path_  = "../log/system.log";
    std::vector<DataLog> recent_logs_;
    const size_t         max_logs_  = 1000;

    // 日志目录常量
    static constexpr const char* LOG_DIR_BEARING = "../log/BearingVibration";
    static constexpr const char* LOG_DIR_FIRE     = "../log/FireDetection";
    static constexpr const char* IMG_SUBDIR       = "images";
    static constexpr int         KEEP_DAYS        = 7;

    // 工具
    static std::string now_datetime();          // "YYYY-MM-DD HH:MM:SS"
    static std::string today_date();            // "YYYY-MM-DD"
    static bool        within_days(const std::string& date_str, int days);
    static void        ensure_dir(const std::string& path);
    static void        copy_file(const std::string& src, const std::string& dst);
    static std::string log_dir_for(ProjectType pt);
    static std::string today_csv(ProjectType pt);

    // CSV 序列化（7 列，逗号分隔）
    static std::string record_to_csv(const AbnormalRecord& r);
    static bool        csv_to_record(const std::string& line,
                                     ProjectType pt, AbnormalRecord& r);
};

} // namespace MultiProject