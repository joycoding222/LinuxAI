/**
  ******************************************************************************
  * @file    DisplayLoggingFramework.cpp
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
#include "DisplayLoggingFramework.hpp"
#include "../common/ProjectDefines.hpp"

#include <iostream>
#include <sstream>
#include <iomanip>
#include <ctime>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <algorithm>

namespace fs = std::filesystem;

namespace MultiProject {

// ============================================================================
// 构造 / 析构
// ============================================================================

DisplayLoggingFramework::DisplayLoggingFramework() {
    ensure_dir("../log");
    ensure_dir(LOG_DIR_BEARING);
    ensure_dir(LOG_DIR_FIRE);
    ensure_dir(std::string(LOG_DIR_FIRE) + "/" + IMG_SUBDIR);

    log_file_.open(log_path_, std::ios::app);
    if (!log_file_.is_open())
        std::cerr << "[DisplayLog] 无法打开系统日志: " << log_path_ << std::endl;
}

DisplayLoggingFramework::~DisplayLoggingFramework() {
    if (log_file_.is_open()) log_file_.close();
}

// ============================================================================
// 原有接口
// ============================================================================

ErrorCode DisplayLoggingFramework::display_text(const std::string& text, int /*line*/) {
    std::cout << "[OLED] " << text << std::endl;
    return ErrorCode::SUCCESS;
}
ErrorCode DisplayLoggingFramework::display_image(const cv::Mat& /*image*/) {
    return ErrorCode::SUCCESS;
}
ErrorCode DisplayLoggingFramework::display_results(const ModelOutput& results) {
    std::cout << "[Display] class=" << results.classification.class_id
              << " conf="  << results.classification.confidence << std::endl;
    return ErrorCode::SUCCESS;
}
ErrorCode DisplayLoggingFramework::display_status(const SystemStatus& status) {
    std::cout << "[Display] CPU=" << status.performance.cpu_usage_percent
              << "% MEM=" << status.performance.memory_usage_mb << "MB" << std::endl;
    return ErrorCode::SUCCESS;
}

ErrorCode DisplayLoggingFramework::log_data(const DataLog& data_log) {
    std::lock_guard<std::mutex> lk(log_mutex_);
    if (recent_logs_.size() >= max_logs_) recent_logs_.erase(recent_logs_.begin());
    recent_logs_.push_back(data_log);
    if (log_file_.is_open()) {
        log_file_ << "[" << data_log.timestamp << "] "
                  << "project=" << static_cast<int>(data_log.project_type)
                  << " class="  << data_log.ai_results.classification.class_id
                  << " conf="   << data_log.ai_results.classification.confidence << "\n";
        log_file_.flush();
    }
    return ErrorCode::SUCCESS;
}

std::vector<DataLog> DisplayLoggingFramework::get_recent_logs(int count) {
    std::lock_guard<std::mutex> lk(log_mutex_);
    if (count <= 0 || static_cast<size_t>(count) >= recent_logs_.size())
        return recent_logs_;
    return {recent_logs_.end() - count, recent_logs_.end()};
}

ErrorCode DisplayLoggingFramework::export_logs(const std::string& export_path) {
    return export_week_logs(export_path);
}

TaskType DisplayLoggingFramework::determine_task(const RawData& /*data*/) {
#ifdef FIRE_DETECTION_PROJECT
    return TaskType::DETECTION;
#elif defined(BEARING_VIBRATION_PROJECT)
    return TaskType::ANOMALY_DETECTION;
#else
    return TaskType::UNKNOWN;
#endif
}

// ============================================================================
// 工具函数
// ============================================================================

std::string DisplayLoggingFramework::now_datetime() {
    std::time_t t = std::time(nullptr);
    char buf[24];
    std::strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S", std::localtime(&t));
    return buf;
}

std::string DisplayLoggingFramework::today_date() {
    std::time_t t = std::time(nullptr);
    char buf[12];
    std::strftime(buf, sizeof(buf), "%Y-%m-%d", std::localtime(&t));
    return buf;
}

bool DisplayLoggingFramework::within_days(const std::string& date_str, int days) {
    if (date_str.size() < 10) return false;
    int y = 0, m = 0, d = 0;
    if (sscanf(date_str.c_str(), "%d-%d-%d", &y, &m, &d) != 3) return false;
    std::tm tf{};
    tf.tm_year = y - 1900; tf.tm_mon = m - 1; tf.tm_mday = d;
    std::time_t t_file = std::mktime(&tf);
    std::time_t t_now  = std::time(nullptr);
    return std::difftime(t_now, t_file) / 86400.0 <= static_cast<double>(days);
}

void DisplayLoggingFramework::ensure_dir(const std::string& path) {
    try { fs::create_directories(path); }
    catch (const std::exception& e) {
        std::cerr << "[DisplayLog] 创建目录失败 " << path << ": " << e.what() << std::endl;
    }
}

void DisplayLoggingFramework::copy_file(const std::string& src, const std::string& dst) {
    try { fs::copy_file(src, dst, fs::copy_options::overwrite_existing); }
    catch (const std::exception& e) {
        std::cerr << "[DisplayLog] 复制失败 " << src << ": " << e.what() << std::endl;
    }
}

std::string DisplayLoggingFramework::log_dir_for(ProjectType pt) {
    return (pt == ProjectType::BEARING_VIBRATION) ? LOG_DIR_BEARING : LOG_DIR_FIRE;
}

std::string DisplayLoggingFramework::today_csv(ProjectType pt) {
    return log_dir_for(pt) + "/" + today_date() + ".csv";
}

// ============================================================================
// CSV 序列化 / 反序列化
// 列：timestamp, class_id, class_name, confidence, current_ma, image_path, error_reason
// ============================================================================

std::string DisplayLoggingFramework::record_to_csv(const AbnormalRecord& r) {
    std::ostringstream os;
    os << r.timestamp  << ","
       << r.class_id   << ","
       << r.class_name << ","
       << std::fixed << std::setprecision(4) << r.confidence << ","
       << std::fixed << std::setprecision(2) << r.current_ma << ","
       << r.image_path  << ","
       << r.error_reason;
    return os.str();
}

bool DisplayLoggingFramework::csv_to_record(const std::string& line,
                                             ProjectType pt, AbnormalRecord& r) {
    if (line.empty() || line[0] == '#') return false;
    std::vector<std::string> f;
    std::istringstream ss(line);
    std::string tok;
    while (std::getline(ss, tok, ',')) f.push_back(tok);
    if (f.size() < 7) return false;
    try {
        r.timestamp    = f[0];
        r.project_type = pt;
        r.class_id     = std::stoi(f[1]);
        r.class_name   = f[2];
        r.confidence   = std::stof(f[3]);
        r.current_ma   = std::stof(f[4]);
        r.image_path   = f[5];
        r.error_reason = f[6];
    } catch (...) { return false; }
    return true;
}

// ============================================================================
// 保存异常记录
// ============================================================================

ErrorCode DisplayLoggingFramework::save_abnormal_record(const AbnormalRecord& record,
                                                         const cv::Mat& frame) {
    std::lock_guard<std::mutex> lk(log_mutex_);
    ProjectType pt = record.project_type;
    ensure_dir(log_dir_for(pt));

    AbnormalRecord rec = record;

    // 火焰项目：保存截图
    if (pt == ProjectType::FIRE_DETECTION && !frame.empty()) {
        std::string img_dir = std::string(LOG_DIR_FIRE) + "/" + IMG_SUBDIR;
        ensure_dir(img_dir);
        // 用时间戳命名，冒号/空格替换为横线/下划线（FAT32 兼容）
        std::string ts = rec.timestamp;
        for (char& c : ts) {
            if (c == ':') c = '-';
            else if (c == ' ') c = '_';
        }
        std::string img_path = img_dir + "/" + ts + ".jpg";
        if (cv::imwrite(img_path, frame))
            rec.image_path = img_path;
        else
            std::cerr << "[DisplayLog] 截图保存失败: " << img_path << std::endl;
    }

    // 追加写 CSV
    std::string csv_path  = today_csv(pt);
    bool need_header = !fs::exists(csv_path);
    std::ofstream ofs(csv_path, std::ios::app);
    if (!ofs.is_open()) {
        std::cerr << "[DisplayLog] 无法写入: " << csv_path << std::endl;
        return ErrorCode::FILE_WRITE_ERROR;
    }
    if (need_header)
        ofs << "#timestamp,class_id,class_name,confidence,current_ma,"
               "image_path,error_reason\n";
    ofs << record_to_csv(rec) << "\n";
    ofs.flush();
    std::cout << "[DisplayLog] 异常记录已保存: " << csv_path << std::endl;
    return ErrorCode::SUCCESS;
}

// ============================================================================
// 读取近 7 天异常记录
// ============================================================================

ErrorCode DisplayLoggingFramework::load_week_abnormal(ProjectType pt,
                                                        std::vector<AbnormalRecord>& out) {
    out.clear();
    std::string root = log_dir_for(pt);
    if (!fs::exists(root)) return ErrorCode::SUCCESS;

    std::vector<std::string> csvs;
    for (const auto& e : fs::directory_iterator(root)) {
        if (!e.is_regular_file() || e.path().extension() != ".csv") continue;
        if (within_days(e.path().stem().string(), KEEP_DAYS))
            csvs.push_back(e.path().string());
    }
    std::sort(csvs.begin(), csvs.end());

    for (const auto& p : csvs) {
        std::ifstream ifs(p);
        if (!ifs.is_open()) continue;
        std::string line;
        while (std::getline(ifs, line)) {
            AbnormalRecord r;
            if (csv_to_record(line, pt, r)) out.push_back(r);
        }
    }
    return ErrorCode::SUCCESS;
}

// ============================================================================
// 导出近 7 天日志
// ============================================================================

ErrorCode DisplayLoggingFramework::export_week_logs(const std::string& export_dir) {
    ensure_dir(export_dir);
    int cnt_b = 0, cnt_f = 0;

    // 轴承
    {
        std::string dst = export_dir + "/BearingVibration";
        ensure_dir(dst);
        if (fs::exists(LOG_DIR_BEARING)) {
            for (const auto& e : fs::directory_iterator(LOG_DIR_BEARING)) {
                if (!e.is_regular_file() || e.path().extension() != ".csv") continue;
                if (!within_days(e.path().stem().string(), KEEP_DAYS)) continue;
                copy_file(e.path().string(), dst + "/" + e.path().filename().string());
                std::ifstream ifs(e.path().string());
                std::string ln;
                while (std::getline(ifs, ln))
                    if (!ln.empty() && ln[0] != '#') ++cnt_b;
            }
        }
    }

    // 火焰 + 截图
    {
        std::string dst     = export_dir + "/FireDetection";
        std::string dst_img = dst + "/" + IMG_SUBDIR;
        ensure_dir(dst);
        ensure_dir(dst_img);
        if (fs::exists(LOG_DIR_FIRE)) {
            for (const auto& e : fs::directory_iterator(LOG_DIR_FIRE)) {
                if (e.is_regular_file() && e.path().extension() == ".csv") {
                    if (!within_days(e.path().stem().string(), KEEP_DAYS)) continue;
                    copy_file(e.path().string(), dst + "/" + e.path().filename().string());
                    std::ifstream ifs(e.path().string());
                    std::string ln;
                    while (std::getline(ifs, ln))
                        if (!ln.empty() && ln[0] != '#') ++cnt_f;
                }
                if (e.is_directory() && e.path().filename() == IMG_SUBDIR) {
                    for (const auto& img : fs::directory_iterator(e.path())) {
                        std::string fn = img.path().filename().string();
                        // 文件名前 10 位是日期
                        if (fn.size() >= 10 && within_days(fn.substr(0, 10), KEEP_DAYS))
                            copy_file(img.path().string(), dst_img + "/" + fn);
                    }
                }
            }
        }
    }

    // manifest
    std::ofstream mf(export_dir + "/export_manifest.txt");
    if (mf.is_open()) {
        mf << "Export Time : " << now_datetime() << "\n"
           << "Period      : last " << KEEP_DAYS << " days\n"
           << "Bearing     : " << cnt_b << " abnormal records\n"
           << "Fire        : " << cnt_f << " abnormal records\n";
    }
    std::cout << "[DisplayLog] 导出完成 -> " << export_dir
              << " 轴承:" << cnt_b << " 火焰:" << cnt_f << std::endl;
    return ErrorCode::SUCCESS;
}

// ============================================================================
// 清理超期日志
// ============================================================================

void DisplayLoggingFramework::purge_old_logs() {
    auto purge = [&](const std::string& root) {
        if (!fs::exists(root)) return;
        for (const auto& e : fs::directory_iterator(root)) {
            if (e.is_regular_file() && e.path().extension() == ".csv"
                && !within_days(e.path().stem().string(), KEEP_DAYS)) {
                fs::remove(e.path());
                std::cout << "[DisplayLog] 清理过期: " << e.path() << std::endl;
            }
        }
        std::string img_dir = root + "/" + IMG_SUBDIR;
        if (fs::exists(img_dir)) {
            for (const auto& img : fs::directory_iterator(img_dir)) {
                std::string fn = img.path().filename().string();
                if (fn.size() >= 10 && !within_days(fn.substr(0, 10), KEEP_DAYS))
                    fs::remove(img.path());
            }
        }
    };
    purge(LOG_DIR_BEARING);
    purge(LOG_DIR_FIRE);
}

} // namespace MultiProject