/**
  ******************************************************************************
  * @file    DataAcquisitionFramework.cpp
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
#include "DataAcquisitionFramework.hpp"
#include <chrono>
#include <iostream>
#include <thread>
#include <fcntl.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <linux/spi/spidev.h>
#include <cstring>
#ifdef MULTIPROJECT_ENABLE_RPI_IO
#include <wiringPi.h>
#else
#include "common/platform/HardwareCompat.hpp"
#endif
#include <fstream>
#include <sstream>
#include <algorithm>
#include <array>
#include <atomic>
#include <mutex>
#include <condition_variable>
#include <dirent.h>
#include <regex>
#include <linux/videodev2.h>

namespace fs = std::filesystem;

namespace MultiProject {

// 去除绝对路径前缀，只保留 datas/... 相对路径
// 例：/home/pi/multi_project_system/datas/FireDetection/...
//   → datas/FireDetection/...
static std::string to_relative_path(const std::string& abs_path) {
    const std::string marker = "datas/";
    auto pos = abs_path.find(marker);
    if (pos != std::string::npos)
        return abs_path.substr(pos);
    return abs_path;   // 找不到则原样返回
}

DataAcquisitionFramework::DataAcquisitionFramework() : project_type_(CURRENT_PROJECT) {}

DataAcquisitionFramework::~DataAcquisitionFramework() {
    stop_streaming();
}

ErrorCode DataAcquisitionFramework::initialize() {
    if (simulation_mode_) {
        initialized_ = true;
        return ErrorCode::SUCCESS;
    }

    std::lock_guard<std::mutex> lock(status_mutex_);
    try {
#ifdef FIRE_DETECTION_PROJECT
        return initialize_fire_detection();
#elif defined(BEARING_VIBRATION_PROJECT)
        return initialize_bearing_vibration();
#endif
    } catch (const std::exception& e) {
        error_message_ = e.what();
        last_error_ = ErrorCode::UNKNOWN_ERROR;
        return last_error_;
    }
}

ErrorCode DataAcquisitionFramework::initialize_fire_detection() {
#ifdef FIRE_DETECTION_PROJECT
    fire_acquisition_ = std::make_unique<FireDetectionAcquisition>();
    auto status = fire_acquisition_->initialize();
    if (status != ErrorCode::SUCCESS) return status;
    initialized_ = true;
    return ErrorCode::SUCCESS;
#else
    return ErrorCode::NOT_IMPLEMENTED;
#endif
}

ErrorCode DataAcquisitionFramework::initialize_bearing_vibration() {
#ifdef BEARING_VIBRATION_PROJECT
#ifdef MULTIPROJECT_ENABLE_AD4134
    vibration_acquisition_ = std::make_unique<BearingVibrationAcquisition>();
    auto status = vibration_acquisition_->initialize(SPI_CHANNEL, SPI_SPEED);
    if (status != ErrorCode::SUCCESS) return status;
    initialized_ = true;
    return ErrorCode::SUCCESS;
#else
    error_message_ = "AD4134 hardware backend is disabled; start with --simulate <csv>";
    std::cerr << error_message_ << std::endl;
    last_error_ = ErrorCode::NOT_IMPLEMENTED;
    return last_error_;
#endif
#else
    return ErrorCode::NOT_IMPLEMENTED;
#endif
}

ErrorCode DataAcquisitionFramework::acquire_data(RawData& data) {
    if (!initialized_) return ErrorCode::NOT_INITIALIZED;

    if (simulation_mode_) {
        return readNextSimulationData(data);
    }

    data.timestamp = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::system_clock::now().time_since_epoch()).count();
    data.sequence_number = total_samples_++;

#ifdef FIRE_DETECTION_PROJECT
    if (fire_acquisition_) {
        std::vector<cv::Mat> images;
        auto status = fire_acquisition_->capture_images(images);
        if (status != ErrorCode::SUCCESS) return status;
        data.images = images;
        data.metadata.width = 224;
        data.metadata.height = 224;
        data.metadata.channels = 1;
        data.source_name = "FireCameras";
    }
#elif defined(BEARING_VIBRATION_PROJECT)
    if (vibration_acquisition_) {
        std::vector<float> x_data, y_data, z_data;
        auto status = vibration_acquisition_->read_vibration_data(x_data, y_data, z_data, 5000);
        if (status != ErrorCode::SUCCESS) return status;
        data.sensor_data.insert(data.sensor_data.end(), x_data.begin(), x_data.end());
        data.sensor_data.insert(data.sensor_data.end(), y_data.begin(), y_data.end());
        data.sensor_data.insert(data.sensor_data.end(), z_data.begin(), z_data.end());
        data.metadata.sample_rate = SAMPLE_RATE_HZ;
        data.source_name = "AD4134Sensor";
    }
#endif

    uint64_t current_time = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::system_clock::now().time_since_epoch()).count();
    if (last_sample_time_ > 0) {
        float interval = (current_time - last_sample_time_) / 1000.0f;
        if (interval > 0) {
            acquisition_fps_ = 0.9 * acquisition_fps_ + 0.1 * (1.0f / interval);
        }
    }
    last_sample_time_ = current_time;
    return ErrorCode::SUCCESS;
}

bool DataAcquisitionFramework::is_ready() const {
    return initialized_ && error_message_.empty();
}

ErrorCode DataAcquisitionFramework::configure(const std::string& config_str) {
    (void)config_str;
    return ErrorCode::SUCCESS;
}

SystemStatus::HardwareStatus DataAcquisitionFramework::diagnose() const {
    SystemStatus::HardwareStatus status;
#ifdef FIRE_DETECTION_PROJECT
    if (fire_acquisition_) {
        for (int i = 0; i < NUM_CAMERAS; i++) {
            status.cameras_healthy = fire_acquisition_->is_camera_connected(i);
            if (!status.cameras_healthy) break;
        }
    }
#elif defined(BEARING_VIBRATION_PROJECT)
    if (vibration_acquisition_) {
        status.sensors_healthy = vibration_acquisition_->is_sensor_connected();
        status.spi_healthy = status.sensors_healthy;
    }
#endif
    return status;
}

ErrorCode DataAcquisitionFramework::start_streaming() {
    streaming_ = true;
    return ErrorCode::SUCCESS;
}

ErrorCode DataAcquisitionFramework::stop_streaming() {
    streaming_ = false;
    return ErrorCode::SUCCESS;
}

ErrorCode DataAcquisitionFramework::set_sample_rate(float rate_hz) {
    config_.sample_rate_hz = rate_hz;
    return ErrorCode::SUCCESS;
}

ErrorCode DataAcquisitionFramework::set_resolution(int width, int height) {
    config_.image_width = width;
    config_.image_height = height;
    return ErrorCode::SUCCESS;
}

float DataAcquisitionFramework::get_acquisition_fps() const {
    return acquisition_fps_;
}

uint64_t DataAcquisitionFramework::get_total_samples() const {
    return total_samples_;
}

bool DataAcquisitionFramework::is_streaming() const {
    return streaming_;
}

// 模拟模式
void DataAcquisitionFramework::enableSimulation(bool enable, const std::string& dataPath) {
    simulation_mode_ = enable;
    simulation_data_path_ = dataPath;
    if (enable) {
        if (openSimulationSource() != ErrorCode::SUCCESS) {
            std::cerr << "Failed to open simulation data source: " << dataPath << std::endl;
            simulation_mode_ = false;
        }
    } else {
        sim_state_.reset();
    }
}

ErrorCode DataAcquisitionFramework::openSimulationSource() {
    sim_state_ = std::make_unique<SimulationState>();

#ifdef FIRE_DETECTION_PROJECT
    // ── 火焰检测模拟：扫描原始数据目录结构 ──────────────────────────────
    // 期望 simulation_data_path_ 指向 datas/FireDetection/ 根目录，其下：
    //   fire_images/
    //     ├── left/    (left_1.jpg, left_2.jpg, ...)
    //     ├── center/  (center_1.jpg, center_2.jpg, ...)
    //     └── right/   (right_1.jpg, right_2.jpg, ...)
    //   normal_images/
    //     ├── left/
    //     ├── center/
    //     └── right/
    // 按文件名中"left"替换"center"/"right"匹配三图组合。
    // ─────────────────────────────────────────────────────────────────────

    // 有效图片扩展名（小写）
    auto is_valid_ext = [](const std::string& ext) -> bool {
        return ext == ".jpg" || ext == ".jpeg" ||
               ext == ".png" || ext == ".bmp"  || ext == ".tiff";
    };

    // 辅助：将字符串中第一个 "left" 替换为 to
    auto replace_left = [](std::string s, const std::string& to) -> std::string {
        const std::string from = "left";
        size_t pos = s.find(from);
        if (pos != std::string::npos)
            s.replace(pos, from.size(), to);
        return s;
    };

    // 两个类别目录
    const std::vector<std::pair<std::string, bool>> categories = {
        {"fire_images",   true },   // is_fire = true
        {"normal_images", false}    // is_fire = false
    };

    fs::path base_dir(simulation_data_path_);
    if (!fs::exists(base_dir) || !fs::is_directory(base_dir)) {
        std::cerr << "[火焰模拟] 根目录不存在: " << simulation_data_path_ << std::endl;
        return ErrorCode::FILE_NOT_FOUND;
    }

    int total_fire = 0, total_normal = 0;

    for (const auto& [cat_name, is_fire] : categories) {
        fs::path root      = base_dir / cat_name;
        fs::path left_dir  = root / "left";
        fs::path center_dir= root / "center";
        fs::path right_dir = root / "right";

        if (!fs::exists(root) || !fs::is_directory(root)) {
            std::cerr << "[火焰模拟] 类别目录不存在: " << root << "，跳过" << std::endl;
            continue;
        }
        if (!fs::exists(left_dir) || !fs::exists(center_dir) || !fs::exists(right_dir)) {
            std::cerr << "[火焰模拟] " << cat_name
                      << " 缺少 left/center/right 子文件夹，跳过" << std::endl;
            continue;
        }

        // 遍历 left/ 目录，按编号匹配 center/ 和 right/
        for (const auto& entry : fs::directory_iterator(left_dir)) {
            if (!entry.is_regular_file()) continue;

            std::string fname = entry.path().filename().string();
            std::string ext   = entry.path().extension().string();
            std::transform(ext.begin(), ext.end(), ext.begin(), ::tolower);
            if (!is_valid_ext(ext)) continue;

            std::string stem = entry.path().stem().string(); // e.g. "left_1"

            // 构造配对文件名：将 stem 中的 "left" 替换为 "center"/"right"
            std::string center_fname = replace_left(stem, "center") + ext;
            std::string right_fname  = replace_left(stem, "right")  + ext;

            fs::path center_path = center_dir / center_fname;
            fs::path right_path  = right_dir  / right_fname;

            if (!fs::exists(center_path) || !fs::exists(right_path)) {
                // 配对失败，静默跳过（与 Python 脚本行为一致）
                continue;
            }

            SimulationState::ImageTriplet triplet;
            triplet.left_path   = entry.path().string();
            triplet.center_path = center_path.string();
            triplet.right_path  = right_path.string();
            triplet.is_fire     = is_fire;
            sim_state_->image_triplets.push_back(triplet);

            if (is_fire) ++total_fire;
            else         ++total_normal;
        }
    }

    if (sim_state_->image_triplets.empty()) {
        std::cerr << "[火焰模拟] 未找到任何有效三图组合。\n"
                  << "  请确认目录结构：\n"
                  << "    " << simulation_data_path_ << "/fire_images/{left,center,right}/\n"
                  << "    " << simulation_data_path_ << "/normal_images/{left,center,right}/\n"
                  << "  以及文件命名规范（如 left_1.jpg, center_1.jpg, right_1.jpg）"
                  << std::endl;
        return ErrorCode::FILE_NOT_FOUND;
    }

    // 按路径排序，保证每次运行顺序一致
    std::sort(sim_state_->image_triplets.begin(), sim_state_->image_triplets.end(),
              [](const SimulationState::ImageTriplet& a,
                 const SimulationState::ImageTriplet& b) {
                  return a.left_path < b.left_path;
              });

    sim_state_->current_index = 0;

    std::cout << "[火焰模拟] 数据加载完成: "
              << "fire=" << total_fire << " 组, "
              << "normal=" << total_normal << " 组, "
              << "合计=" << sim_state_->image_triplets.size() << " 组三图组合"
              << std::endl;

    return ErrorCode::SUCCESS;
#endif

#ifdef BEARING_VIBRATION_PROJECT
    // 轴承振动模拟：读取 CSV 文件
    std::ifstream file(simulation_data_path_);
    if (!file.is_open()) {
        std::cerr << "无法打开模拟数据文件: " << simulation_data_path_ << std::endl;
        return ErrorCode::FILE_NOT_FOUND;
    }

    // 读取表头行
    std::string line;
    if (!std::getline(file, line)) {
        return ErrorCode::FILE_READ_ERROR;
    }
    // 去除 UTF-8 BOM（\xEF\xBB\xBF）
    const std::string bom = "\xEF\xBB\xBF";
    if (line.compare(0, bom.size(), bom) == 0) {
        line = line.substr(bom.size());
    }
    // 去除可能的回车符
    if (!line.empty() && line.back() == '\r') line.pop_back();

    // 判断分隔符：尝试制表符和逗号
    std::vector<std::string> headers;
    char delimiter = '\t'; // 默认制表符
    std::stringstream ss(line);
    std::string cell;
    while (std::getline(ss, cell, '\t')) {
        if (!cell.empty() && cell.back() == '\r') cell.pop_back();
        headers.push_back(cell);
    }
    if (headers.size() <= 1) {
        // 制表符分割不成功，尝试逗号
        headers.clear();
        ss.clear();
        ss.str(line);
        delimiter = ',';
        while (std::getline(ss, cell, ',')) {
            if (!cell.empty() && cell.back() == '\r') cell.pop_back();
            headers.push_back(cell);
        }
    }

    // 目标列名
    std::vector<std::string> target_cols = {"de_normal_X", "de_normal_Y", "de_normal_Z"};
    std::vector<int> col_indices;
    for (const auto& col : target_cols) {
        auto it = std::find(headers.begin(), headers.end(), col);
        if (it == headers.end()) {
            std::cerr << "CSV 文件中未找到列: " << col << std::endl;
            std::cerr << "表头内容: ";
            for (const auto& h : headers) std::cerr << "'" << h << "' ";
            std::cerr << std::endl;
            return ErrorCode::CONFIG_PARSE_ERROR;
        }
        col_indices.push_back(std::distance(headers.begin(), it));
    }

    // 读取数据行，最多 5000 行
    const int max_rows = 5000;
    int row_count = 0;
    while (std::getline(file, line) && row_count < max_rows) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        std::stringstream data_stream(line);
        std::string value_str;
        std::vector<float> values;

        // 使用已确定的分隔符解析
        while (std::getline(data_stream, value_str, delimiter)) {
            if (!value_str.empty() && value_str.back() == '\r') value_str.pop_back();
            values.push_back(std::stof(value_str));
        }

        if (values.size() < headers.size()) continue; // 跳过残缺行

        float x = values[col_indices[0]];
        float y = values[col_indices[1]];
        float z = values[col_indices[2]];
        sim_state_->all_data.push_back({x, y, z});
        row_count++;
    }
    file.close();

    if (sim_state_->all_data.empty()) {
        std::cerr << "CSV 文件中没有有效数据" << std::endl;
        return ErrorCode::FILE_READ_ERROR;
    }

    std::cout << "[BEARING] 已加载 " << sim_state_->all_data.size()
              << " 个样本，CSV: " << simulation_data_path_ << std::endl;
    sim_state_->current_index = 0;
    sim_state_->batch_size = 5000;
    return ErrorCode::SUCCESS;
#endif

    return ErrorCode::NOT_IMPLEMENTED;
}

ErrorCode DataAcquisitionFramework::readNextSimulationData(RawData& data) {
    if (!sim_state_) return ErrorCode::NOT_INITIALIZED;

    data.timestamp = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::system_clock::now().time_since_epoch()).count();
    data.sequence_number = total_samples_++;

#ifdef FIRE_DETECTION_PROJECT
    // ── 从已扫描的三图组合列表中取下一组 ────────────────────────────────
    if (sim_state_->image_triplets.empty()) {
        std::cerr << "[火焰模拟] 三图组合列表为空，请先调用 openSimulationSource()" << std::endl;
        return ErrorCode::FILE_NOT_FOUND;
    }

    // 循环遍历
    if (sim_state_->current_index >= sim_state_->image_triplets.size()) {
        sim_state_->current_index = 0;
    }
    const SimulationState::ImageTriplet& triplet =
        sim_state_->image_triplets[sim_state_->current_index++];

    // 将参数编码到 source_name，由 DataProcessingFramework 在写 PNG 时同步写 txt

    data.images.clear();
    data.images.reserve(3);

    // 按 left → center → right 顺序加载（与真实采集顺序一致）
    const std::vector<std::string> paths = {
        triplet.left_path, triplet.center_path, triplet.right_path
    };
    for (const auto& path : paths) {
        // [v3.0] 读取 BGR 彩色图，供 FireLuminanceFusion 做火焰偏向灰度转换
        cv::Mat img = cv::imread(path, cv::IMREAD_COLOR);
        if (img.empty()) {
            std::cerr << "[火焰模拟] 无法读取图片: " << path << std::endl;
            return ErrorCode::FILE_READ_ERROR;
        }
        if (img.cols != 224 || img.rows != 224) {
            cv::resize(img, img, cv::Size(224, 224), 0, 0, cv::INTER_LINEAR);
        }
        data.images.push_back(img.clone());
    }

    data.metadata.width    = 224;
    data.metadata.height   = 224;
    data.metadata.channels = 1;
    // source_name 携带类别标签，供下游处理框架使用
    // source_name 编码参数
    {
        std::string param = "FIRE_PARAM|left=" + to_relative_path(triplet.left_path)
            + "|center=" + to_relative_path(triplet.center_path)
            + "|right=" + to_relative_path(triplet.right_path)
            + "|category=" + std::string(triplet.is_fire ? "fire" : "normal");
        data.source_name = param;
    }

    return ErrorCode::SUCCESS;
#endif

#ifdef BEARING_VIBRATION_PROJECT
    // 从 all_data 中读取一批样本
    size_t batch = sim_state_->batch_size;
    size_t total = sim_state_->all_data.size();
    if (total == 0) return ErrorCode::DATA_VALIDATION_FAILED;

    std::vector<float> x_batch, y_batch, z_batch;
    x_batch.reserve(batch);
    y_batch.reserve(batch);
    z_batch.reserve(batch);

    // 在循环前记录起始行号，保证准确性
    const size_t batch_start_row = sim_state_->current_index;

    for (size_t i = 0; i < batch; ++i) {
        const auto& sample = sim_state_->all_data[sim_state_->current_index];
        x_batch.push_back(sample[0]);
        y_batch.push_back(sample[1]);
        z_batch.push_back(sample[2]);

        sim_state_->current_index++;
        if (sim_state_->current_index >= total) {
            sim_state_->current_index = 0; // 循环
        }
    }

    // 将参数编码到 source_name，由 DataProcessingFramework 在写 PNG 时同步写 txt
    // 格式: "BEARING_PARAM|csv=...|category=de_normal|start_row=N"

    // 按 X, Y, Z 顺序拼接
    data.sensor_data.clear();
    data.sensor_data.insert(data.sensor_data.end(), x_batch.begin(), x_batch.end());
    data.sensor_data.insert(data.sensor_data.end(), y_batch.begin(), y_batch.end());
    data.sensor_data.insert(data.sensor_data.end(), z_batch.begin(), z_batch.end());

    data.metadata.sample_rate = SAMPLE_RATE_HZ;
    // source_name 编码参数，供 DataProcessingFramework 写 PNG 后同步写 txt
    {
        std::string param = "BEARING_PARAM|csv=" + to_relative_path(simulation_data_path_)
            + "|category=de_normal|start_row=" + std::to_string(batch_start_row);
        data.source_name = param;
    }
    return ErrorCode::SUCCESS;
#endif

    return ErrorCode::NOT_IMPLEMENTED;
}

#ifdef FIRE_DETECTION_PROJECT
ErrorCode DataAcquisitionFramework::adjust_camera_exposure(int camera_id, float exposure) {
    (void)camera_id; (void)exposure;
    return ErrorCode::SUCCESS;
}
#endif

#ifdef BEARING_VIBRATION_PROJECT
ErrorCode DataAcquisitionFramework::calibrate_ad4134() {
    if (vibration_acquisition_) {
        return vibration_acquisition_->calibrate_sensor();
    }
    return ErrorCode::NOT_INITIALIZED;
}
#endif

// ============================================================================
// 火焰检测采集类实现（多线程 + 自动识别USB摄像头）
// ============================================================================
#ifdef FIRE_DETECTION_PROJECT

FireDetectionAcquisition::FireDetectionAcquisition() {
    for (int i = 0; i < 3; ++i) {
        queues_[i] = std::make_unique<FrameQueue>();
    }
}

FireDetectionAcquisition::~FireDetectionAcquisition() {
    shutdown();
}

// // 自动查找可用的USB摄像头设备，按数字排序
// std::vector<std::string> FireDetectionAcquisition::findUsbCameraDevices() {
//     std::vector<std::string> usb_devices;
//     const std::string base_path = "/sys/class/video4linux/";

//     if (!fs::exists(base_path)) {
//         std::cerr << "无法访问 " << base_path << std::endl;
//         return usb_devices;
//     }

//     // 遍历 /sys/class/video4linux/video* 目录
//     for (const auto& entry : fs::directory_iterator(base_path)) {
//         std::string name = entry.path().filename().string();
//         if (name.rfind("video", 0) != 0) continue; // 不是 videoX

//         // 读取 name 文件内容
//         fs::path name_file = entry.path() / "name";
//         if (!fs::exists(name_file)) continue;

//         std::ifstream infile(name_file);
//         std::string driver_name;
//         std::getline(infile, driver_name);

//         // 检查是否包含 "uvcvideo"（USB 摄像头驱动）
//         if (driver_name.find("uvcvideo") != std::string::npos) {
//             // 构造设备路径 /dev/videoX
//             std::string dev_path = "/dev/" + name;
//             usb_devices.push_back(dev_path);
//         }
//     }

//     // 按数字排序（提取数字部分）
//     std::sort(usb_devices.begin(), usb_devices.end(), [](const std::string& a, const std::string& b) {
//         auto get_num = [](const std::string& s) {
//             std::regex re(".*/dev/video(\\d+)");
//             std::smatch match;
//             if (std::regex_match(s, match, re)) {
//                 return std::stoi(match[1].str());
//             }
//             return 0;
//         };
//         return get_num(a) < get_num(b);
//     });

//     return usb_devices;
// }
// std::vector<std::string> FireDetectionAcquisition::findUsbCameraDevices() {
//     std::vector<std::string> usb_devices;
//     const std::string base_path = "/sys/class/video4linux/";

//     if (!fs::exists(base_path)) {
//         std::cerr << "无法访问 " << base_path << std::endl;
//         return usb_devices;
//     }

//     for (const auto& entry : fs::directory_iterator(base_path)) {
//         std::string name = entry.path().filename().string();
//         if (name.rfind("video", 0) != 0) continue;

//         // 解析符号链接，检查是否经过 USB 总线路径
//         std::error_code ec;
//         fs::path real_path = fs::canonical(entry.path(), ec);
//         if (ec) continue;

//         // USB 设备的 sysfs 路径中一定包含 "usb"（如 .../usb1/1-1/...）
//         if (real_path.string().find("/usb") == std::string::npos) continue;

//         std::string dev_path = "/dev/" + name;
//         if (fs::exists(dev_path)) {
//             usb_devices.push_back(dev_path);
//         }
//     }

//     // 按数字排序
//     std::sort(usb_devices.begin(), usb_devices.end(), [](const std::string& a, const std::string& b) {
//         auto get_num = [](const std::string& s) -> int {
//             auto pos = s.rfind("video");
//             if (pos == std::string::npos) return 0;
//             try { return std::stoi(s.substr(pos + 5)); }
//             catch (...) { return 0; }
//         };
//         return get_num(a) < get_num(b);
//     });

//     std::cout << "找到 " << usb_devices.size() << " 个USB摄像头设备:" << std::endl;
//     for (const auto& d : usb_devices) std::cout << "  " << d << std::endl;

//     return usb_devices;
// }



std::vector<std::string> FireDetectionAcquisition::findUsbCameraDevices() {
    std::vector<std::string> usb_devices;
    const std::string base_path = "/sys/class/video4linux/";

    if (!fs::exists(base_path)) {
        std::cerr << "无法访问 " << base_path << std::endl;
        return usb_devices;
    }

    for (const auto& entry : fs::directory_iterator(base_path)) {
        std::string name = entry.path().filename().string();
        if (name.rfind("video", 0) != 0) continue;

        // 1. 检查是否为 USB 设备（符号链接路径含 /usb）
        std::error_code ec;
        fs::path real_path = fs::canonical(entry.path(), ec);
        if (ec) continue;
        if (real_path.string().find("/usb") == std::string::npos) continue;

        std::string dev_path = "/dev/" + name;
        if (!fs::exists(dev_path)) continue;

        // 2. 用 VIDIOC_QUERYCAP 过滤：只保留支持视频采集的节点
        int fd = open(dev_path.c_str(), O_RDONLY | O_NONBLOCK);
        if (fd < 0) continue;

        struct v4l2_capability cap{};
        bool is_capture = false;
        if (ioctl(fd, VIDIOC_QUERYCAP, &cap) == 0) {
            // 必须有 VIDEO_CAPTURE 能力，且不是元数据节点
            if ((cap.device_caps & V4L2_CAP_VIDEO_CAPTURE) &&
                !(cap.device_caps & V4L2_CAP_META_CAPTURE)) {
                is_capture = true;
            }
        }
        close(fd);

        if (!is_capture) continue;

        usb_devices.push_back(dev_path);
    }

    // 按数字排序
    std::sort(usb_devices.begin(), usb_devices.end(), [](const std::string& a, const std::string& b) {
        auto get_num = [](const std::string& s) -> int {
            auto pos = s.rfind("video");
            if (pos == std::string::npos) return 0;
            try { return std::stoi(s.substr(pos + 5)); }
            catch (...) { return 0; }
        };
        return get_num(a) < get_num(b);
    });

    std::cout << "找到 " << usb_devices.size() << " 个可用视频采集设备:" << std::endl;
    for (const auto& d : usb_devices) std::cout << "  " << d << std::endl;

    return usb_devices;
}

ErrorCode FireDetectionAcquisition::openCamera(cv::VideoCapture& cap, const std::string& device,
                                               int width, int height, int fps) {
    std::cout << "尝试打开摄像头: " << device << std::endl;
    cap.open(device, cv::CAP_V4L2);
    if (!cap.isOpened()) {
        std::cerr << "打开失败: " << device << std::endl;
        return ErrorCode::CAMERA_OPEN_FAILED;
    }
    cap.set(cv::CAP_PROP_FRAME_WIDTH, width);
    cap.set(cv::CAP_PROP_FRAME_HEIGHT, height);
    cap.set(cv::CAP_PROP_FPS, fps);
    cap.set(cv::CAP_PROP_BUFFERSIZE, 2);
    std::cout << "成功打开: " << device << std::endl;
    return ErrorCode::SUCCESS;
}

void FireDetectionAcquisition::camera_worker(int id) {
    if (id < 0 || id >= (int)device_paths_.size()) {
        std::cerr << "无效的摄像头ID: " << id << std::endl;
        return;
    }

    const std::string& device = device_paths_[id];
    cv::VideoCapture cap;

    if (openCamera(cap, device, width_, height_, fps_) != ErrorCode::SUCCESS) {
        std::cerr << "摄像头 " << id << " (" << device << ") 打开失败，线程退出" << std::endl;
        return;
    }

    // 成功打开，计数器加1
    cameras_opened_++;

    // 计算帧间隔（微秒）
    int frame_interval_us = 1000000 / fps_;

    while (running_) {
        auto start_time = std::chrono::steady_clock::now();

        if (!cap.grab()) {
            std::cerr << "摄像头 " << id << " grab 失败" << std::endl;
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
            continue;
        }

        cv::Mat frame;
        if (!cap.retrieve(frame)) {
            std::cerr << "摄像头 " << id << " retrieve 失败" << std::endl;
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
            continue;
        }

        // 转换为灰度并缩放
        cv::Mat gray;
        if (frame.channels() == 3) {
            cv::cvtColor(frame, gray, cv::COLOR_BGR2GRAY);
        } else {
            gray = frame;
        }
        cv::resize(gray, gray, cv::Size(224, 224));

        FrameData fd;
        fd.image = gray.clone();
        fd.timestamp = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::system_clock::now().time_since_epoch()).count();

        queues_[id]->push(fd);

        // 控制帧率
        auto elapsed = std::chrono::steady_clock::now() - start_time;
        auto elapsed_us = std::chrono::duration_cast<std::chrono::microseconds>(elapsed).count();
        if (elapsed_us < frame_interval_us) {
            std::this_thread::sleep_for(std::chrono::microseconds(frame_interval_us - elapsed_us));
        }
    }

    cap.release();
}

ErrorCode FireDetectionAcquisition::initialize() {
    if (running_) return ErrorCode::ALREADY_INITIALIZED;

    // 自动查找USB摄像头设备
    device_paths_ = findUsbCameraDevices();
    if (device_paths_.size() < 3) {
        std::cerr << "找到 " << device_paths_.size() << " 个USB摄像头，需要至少3个" << std::endl;
        return ErrorCode::CAMERA_NOT_FOUND;
    }

    // 按用户要求分配：最小的为 left，最大的为 right，中间的为 center
    // 由于已经排序，直接取前三个即可
    std::cout << "分配摄像头设备：" << std::endl;
    std::cout << "  left  : " << device_paths_[0] << std::endl;
    std::cout << "  center: " << device_paths_[1] << std::endl;
    std::cout << "  right : " << device_paths_[2] << std::endl;

    cameras_opened_ = 0;
    running_ = true;

    // 启动三个线程
    for (int i = 0; i < 3; ++i) {
        workers_.emplace_back(&FireDetectionAcquisition::camera_worker, this, i);
    }

    // 等待所有线程启动并尝试打开摄像头
    std::this_thread::sleep_for(std::chrono::milliseconds(1000));

    // 检查成功打开的摄像头数量
    if (cameras_opened_ < 3) {
        std::cerr << "只有 " << cameras_opened_ << " 个摄像头成功打开，需要 3 个" << std::endl;
        shutdown();  // 停止所有线程
        return ErrorCode::CAMERA_OPEN_FAILED;
    }

    initialized_ = true;
    return ErrorCode::SUCCESS;
}

ErrorCode FireDetectionAcquisition::shutdown() {
    if (!running_) return ErrorCode::SUCCESS;
    running_ = false;

    // 停止队列，使阻塞的 pop 返回 false
    for (int i = 0; i < 3; ++i) {
        queues_[i]->stop();
    }

    for (auto& t : workers_) {
        if (t.joinable()) t.join();
    }
    workers_.clear();
    initialized_ = false;
    return ErrorCode::SUCCESS;
}

ErrorCode FireDetectionAcquisition::capture_images(std::vector<cv::Mat>& images) {
    if (!initialized_) return ErrorCode::NOT_INITIALIZED;

    images.clear();
    images.reserve(3);

    // 从三个队列中取最新帧
    for (int i = 0; i < 3; ++i) {
        FrameData fd;
        // pop 会阻塞直到有数据或队列停止（shutdown 时停止）
        if (!queues_[i]->pop(fd)) {
            return ErrorCode::CAMERA_READ_FAILED;
        }
        images.push_back(fd.image);
    }

    return ErrorCode::SUCCESS;
}

ErrorCode FireDetectionAcquisition::set_camera_parameters(int, const std::string&, float) {
    return ErrorCode::SUCCESS;
}

bool FireDetectionAcquisition::is_camera_connected(int camera_id) const {
    // 简单判断：如果对应队列有数据或线程还在运行，认为已连接
    return (camera_id >= 0 && camera_id < 3) && running_;
}

float FireDetectionAcquisition::get_camera_fps(int camera_id) const {
    (void)camera_id;
    return fps_;
}

#endif // FIRE_DETECTION_PROJECT

// ============================================================================
// 轴承振动采集类实现
// ============================================================================
#ifdef BEARING_VIBRATION_PROJECT

// ── AD4134 引脚定义（BCM编号，已按原理图H1镜像翻转规律核查）──────────
// 翻转规律：H1奇数Pin → 实物偶数Pin(+1)；H1偶数Pin → 实物奇数Pin(-1)
//
//  信号        H1 Pin  实物 Pin  BCM
//  AD_MOSI     Pin20   Pin19     BCM10  （SPI0 MOSI）
//  AD_MISO     Pin22   Pin21     BCM9   （SPI0 MISO）
//  AD_CS       Pin23   Pin24     BCM8   （SPI0 CE0，片选低有效）
//  AD_SCLK     Pin24   Pin23     BCM11  （SPI0 SCLK）
//  AD_ODR      Pin27   Pin28     BCM1   （数据就绪中断，输入）
//  AD_DCLK     Pin28   Pin27     BCM0   （并行数据同步时钟，输出）
//  AD_RESET    Pin30   Pin29     BCM5   （硬件复位，低有效，输出）
//  AD_PDN      Pin31   Pin32     BCM12  （掉电控制，低有效，输出）
//  AD_DOUT0    Pin32   Pin31     BCM6   （X轴数据，输入）
//  AD_DOUT1    Pin34   Pin33     BCM13  （Y轴数据，输入）
//  AD_DOUT2    Pin36   Pin35     BCM19  （Z轴数据，输入）
//
// 注：H1 Pin21 标注 × = NC（未连接），非 AD_CS。
//     AD_CS 在 H1 Pin23 → 实物 Pin24 → BCM8 = SPI0 CE0（标准片选）。
//     使用 /dev/spidev0.0 时内核自动控制 CE0（BCM8），无需软件手动操作。
static constexpr int AD4134_CS_PIN       = 8;    // SPI0 CE0，内核自动控制
static constexpr int AD4134_RESET_PIN    = 5;
static constexpr int AD4134_PDN_PIN      = 12;
static constexpr int AD4134_DOUT0_PIN    = 6;
static constexpr int AD4134_DOUT1_PIN    = 13;
static constexpr int AD4134_DOUT2_PIN    = 19;
static constexpr int AD4134_ODR_PIN      = 1;
static constexpr int AD4134_DCLK_PIN     = 0;
static constexpr int AD4134_DCLK_HALF_US = 0;
static constexpr float AD4134_VREF  = 4.096f;
static constexpr float AD4134_FS24  = 8388608.0f;

BearingVibrationAcquisition::BearingVibrationAcquisition() {}
BearingVibrationAcquisition::~BearingVibrationAcquisition() { shutdown(); }

ErrorCode BearingVibrationAcquisition::initialize(int spi_channel, int spi_speed) {
    try {
        ad4134_device_ = std::make_unique<AD4134Device>();
        auto status = ad4134_device_->initialize(spi_channel, spi_speed);
        if (status != ErrorCode::SUCCESS) {
            std::cerr << "AD4134设备初始化失败" << std::endl;
            return status;
        }
        initialized_ = true;
        return ErrorCode::SUCCESS;
    } catch (const std::exception& e) {
        std::cerr << "振动采集初始化异常: " << e.what() << std::endl;
        return ErrorCode::SPI_INIT_FAILED;
    }
}

ErrorCode BearingVibrationAcquisition::shutdown() {
    ad4134_device_.reset();
    initialized_ = false;
    return ErrorCode::SUCCESS;
}

ErrorCode BearingVibrationAcquisition::read_vibration_data(
    std::vector<float>& x_data,
    std::vector<float>& y_data,
    std::vector<float>& z_data,
    int samples) {
    if (!initialized_) return ErrorCode::NOT_INITIALIZED;
    return ad4134_device_->read_channels(x_data, y_data, z_data, samples);
}

ErrorCode BearingVibrationAcquisition::calibrate_sensor() {
    return ErrorCode::SUCCESS;
}

ErrorCode BearingVibrationAcquisition::set_sample_rate(float rate_hz) {
    current_sample_rate_ = rate_hz;
    return ErrorCode::SUCCESS;
}

bool BearingVibrationAcquisition::is_sensor_connected() const {
    return initialized_;
}

float BearingVibrationAcquisition::get_current_sample_rate() const {
    return current_sample_rate_;
}

// AD4134Device 实现
BearingVibrationAcquisition::AD4134Device::AD4134Device() {}
BearingVibrationAcquisition::AD4134Device::~AD4134Device() { shutdown(); }

static inline void ad4134_dclk_delay_half() {
    if (AD4134_DCLK_HALF_US > 0) delayMicroseconds(AD4134_DCLK_HALF_US);
}

static inline int32_t ad4134_sign_extend_24(uint32_t x) {
    if (x & 0x800000) return (int32_t)(x | 0xFF000000);
    return (int32_t)x;
}

struct AD4134Frame3 {
    int32_t ch0;
    int32_t ch1;
    int32_t ch2;
};

static AD4134Frame3 ad4134_read_frame_parallel_3ch_24b() {
    while (digitalRead(AD4134_ODR_PIN) == HIGH) {}
    while (digitalRead(AD4134_ODR_PIN) == LOW)  {}

    uint32_t a = 0, b = 0, c = 0;

    for (int i = 0; i < 24; ++i) {
        digitalWrite(AD4134_DCLK_PIN, HIGH);
        ad4134_dclk_delay_half();

        a = (a << 1) | (digitalRead(AD4134_DOUT0_PIN) & 1);
        b = (b << 1) | (digitalRead(AD4134_DOUT1_PIN) & 1);
        c = (c << 1) | (digitalRead(AD4134_DOUT2_PIN) & 1);

        digitalWrite(AD4134_DCLK_PIN, LOW);
        ad4134_dclk_delay_half();
    }

    AD4134Frame3 f;
    f.ch0 = ad4134_sign_extend_24(a);
    f.ch1 = ad4134_sign_extend_24(b);
    f.ch2 = ad4134_sign_extend_24(c);
    return f;
}

ErrorCode BearingVibrationAcquisition::AD4134Device::initialize(int spi_channel, int speed) {
    auto status = init_gpio_pins();
    if (status != ErrorCode::SUCCESS)
        return status;

    // AD_CS 接 BCM8（SPI0 CE0，H1 Pin23→实物Pin24）
    // 使用 /dev/spidev0.0，内核 SPI 驱动自动控制 CE0(BCM8)
    std::string spi_device = "/dev/spidev0." + std::to_string(spi_channel);
    spi_fd_ = open(spi_device.c_str(), O_RDWR);
    if (spi_fd_ < 0) {
        perror("open spi");
        return ErrorCode::SPI_INIT_FAILED;
    }

    // SPI Mode3（CPOL=1 CPHA=1），由内核自动管理 CE0 片选
    uint8_t mode = SPI_MODE_3;
    if (ioctl(spi_fd_, SPI_IOC_WR_MODE, &mode) < 0) {
        close(spi_fd_);
        return ErrorCode::SPI_INIT_FAILED;
    }
    uint8_t bits = 8;
    if (ioctl(spi_fd_, SPI_IOC_WR_BITS_PER_WORD, &bits) < 0) {
        close(spi_fd_);
        return ErrorCode::SPI_INIT_FAILED;
    }
    uint32_t speed_hz = speed;
    if (ioctl(spi_fd_, SPI_IOC_WR_MAX_SPEED_HZ, &speed_hz) < 0) {
        close(spi_fd_);
        return ErrorCode::SPI_INIT_FAILED;
    }

    spi_channel_ = spi_channel;
    spi_speed_ = speed;

    auto cfg = configure_registers();
    if (cfg != ErrorCode::SUCCESS) {
        close(spi_fd_);
        return cfg;
    }

    initialized_ = true;
    return ErrorCode::SUCCESS;
}

ErrorCode BearingVibrationAcquisition::AD4134Device::shutdown() {
    if (spi_fd_ >= 0) {
        close(spi_fd_);
        spi_fd_ = -1;
    }
    initialized_ = false;
    return ErrorCode::SUCCESS;
}

ErrorCode BearingVibrationAcquisition::AD4134Device::init_gpio_pins() {
    if (wiringPiSetupGpio() == -1)
        return ErrorCode::GPIO_INIT_FAILED;

    // ── 数据输入引脚 ─────────────────────────────────────────
    pinMode(AD4134_DOUT0_PIN, INPUT);   // BCM6  X轴
    pinMode(AD4134_DOUT1_PIN, INPUT);   // BCM13 Y轴
    pinMode(AD4134_DOUT2_PIN, INPUT);   // BCM19 Z轴
    pinMode(AD4134_ODR_PIN,   INPUT);   // BCM1  数据就绪

    // ── 数据时钟输出 ─────────────────────────────────────────
    pinMode(AD4134_DCLK_PIN, OUTPUT);   // BCM0
    digitalWrite(AD4134_DCLK_PIN, LOW);

    // ── AD_CS = BCM8（SPI0 CE0）由 /dev/spidev0.0 内核驱动自动控制 ──
    // 无需手动 pinMode，SPI open 后内核接管该引脚

    // ── AD_PDN 掉电控制（BCM12，H1 Pin31→实物Pin32）─────────
    // 低有效，上拉电阻已保持高电平；软件确认置高=使能ADC
    pinMode(AD4134_PDN_PIN, OUTPUT);    // BCM12
    digitalWrite(AD4134_PDN_PIN, HIGH); // HIGH = ADC正常工作
    delay(5);

    // ── AD_RESET 硬件复位（BCM5，H1 Pin30→实物Pin29）────────
    // 低有效：拉低→等待→拉高 完成复位序列
    delay(10);
    digitalWrite(AD4134_RESET_PIN, LOW);
    delay(10);
    digitalWrite(AD4134_RESET_PIN, HIGH);
    delay(20);

    return ErrorCode::SUCCESS;
}

ErrorCode BearingVibrationAcquisition::AD4134Device::configure_registers() {
    ErrorCode status;

    status = write_register(0x00, 0x80);
    if (status != ErrorCode::SUCCESS) return status;
    usleep(10000);

    status = write_register(0x02, 0x01);
    if (status != ErrorCode::SUCCESS) return status;
    {
        uint8_t val;
        status = read_register(0x02, val);
        if (status != ErrorCode::SUCCESS || val != 0x01)
            return ErrorCode::SPI_WRITE_FAILED;
    }

    status = write_register(0x11, 0x20);
    if (status != ErrorCode::SUCCESS) return status;
    {
        uint8_t val;
        status = read_register(0x11, val);
        if (status != ErrorCode::SUCCESS || val != 0x20)
            return ErrorCode::SPI_WRITE_FAILED;
    }

    status = write_register(0x12, 0x02);
    if (status != ErrorCode::SUCCESS) return status;
    {
        uint8_t val;
        status = read_register(0x12, val);
        if (status != ErrorCode::SUCCESS || (val & 0x03) != 0x02)
            return ErrorCode::SPI_WRITE_FAILED;
    }

    status = write_register(0x1E, 0x2A);
    if (status != ErrorCode::SUCCESS) return status;
    {
        uint8_t val;
        status = read_register(0x1E, val);
        if (status != ErrorCode::SUCCESS || val != 0x2A)
            return ErrorCode::SPI_WRITE_FAILED;
    }

    status = write_register(0x1D, 0x54);
    if (status != ErrorCode::SUCCESS) return status;
    {
        uint8_t val;
        status = read_register(0x1D, val);
        if (status != ErrorCode::SUCCESS || val != 0x54)
            return ErrorCode::SPI_WRITE_FAILED;
    }

    status = write_register(0x13, 0x08);
    if (status != ErrorCode::SUCCESS) return status;
    {
        uint8_t val;
        status = read_register(0x13, val);
        if (status != ErrorCode::SUCCESS || val != 0x08)
            return ErrorCode::SPI_WRITE_FAILED;
    }

    usleep(20000);
    return ErrorCode::SUCCESS;
}

ErrorCode BearingVibrationAcquisition::AD4134Device::read_channels(
    std::vector<float>& ch1_data,
    std::vector<float>& ch2_data,
    std::vector<float>& ch3_data,
    int samples) {

    if (!initialized_) return ErrorCode::NOT_INITIALIZED;

    ch1_data.clear();
    ch2_data.clear();
    ch3_data.clear();
    ch1_data.reserve(samples);
    ch2_data.reserve(samples);
    ch3_data.reserve(samples);

    for (int n = 0; n < samples; ++n) {
        AD4134Frame3 f = ad4134_read_frame_parallel_3ch_24b();

        float v0 = (float)f.ch0 * AD4134_VREF / AD4134_FS24;
        float v1 = (float)f.ch1 * AD4134_VREF / AD4134_FS24;
        float v2 = (float)f.ch2 * AD4134_VREF / AD4134_FS24;

        ch1_data.push_back(v0);
        ch2_data.push_back(v1);
        ch3_data.push_back(v2);
    }

    return ErrorCode::SUCCESS;
}

ErrorCode BearingVibrationAcquisition::AD4134Device::set_sample_rate(float rate_hz) {
    (void)rate_hz;
    return ErrorCode::SUCCESS;
}

bool BearingVibrationAcquisition::AD4134Device::is_initialized() const {
    return initialized_;
}

ErrorCode BearingVibrationAcquisition::AD4134Device::write_register(uint8_t reg, uint8_t value) {
    uint8_t tx[2] = {static_cast<uint8_t>(reg & 0x3F), value};
    uint8_t rx[2];
    struct spi_ioc_transfer tr;
    memset(&tr, 0, sizeof(tr));
    tr.tx_buf        = (unsigned long)tx;
    tr.rx_buf        = (unsigned long)rx;
    tr.len           = 2;
    tr.speed_hz      = (uint32_t)spi_speed_;
    tr.bits_per_word = 8;
    // CE0(BCM8) 由内核 SPI 驱动自动控制，无需手动操作
    if (ioctl(spi_fd_, SPI_IOC_MESSAGE(1), &tr) < 0)
        return ErrorCode::SPI_WRITE_FAILED;
    return ErrorCode::SUCCESS;
}

ErrorCode BearingVibrationAcquisition::AD4134Device::read_register(uint8_t reg, uint8_t& value) {
    uint8_t tx[2] = {static_cast<uint8_t>(0x40 | (reg & 0x3F)), 0x00};
    uint8_t rx[2];
    struct spi_ioc_transfer tr;
    memset(&tr, 0, sizeof(tr));
    tr.tx_buf        = (unsigned long)tx;
    tr.rx_buf        = (unsigned long)rx;
    tr.len           = 2;
    tr.speed_hz      = (uint32_t)spi_speed_;
    tr.bits_per_word = 8;
    if (ioctl(spi_fd_, SPI_IOC_MESSAGE(1), &tr) < 0)
        return ErrorCode::SPI_READ_FAILED;
    value = rx[1];
    return ErrorCode::SUCCESS;
}

#endif // BEARING_VIBRATION_PROJECT

} // namespace MultiProject
