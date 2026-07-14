/**
  ******************************************************************************
  * @file    DataAcquisitionFramework.hpp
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
#include "../common/ProjectDefines.hpp"
#include "../common/ConcurrentQueue.hpp"
#include <vector>
#include <memory>
#include <atomic>
#include <mutex>
#include <thread>
#include <condition_variable>
#include <fstream>
#include <filesystem>
#include <string>
#include <array>
#include <opencv2/opencv.hpp>

namespace MultiProject {

// 前向声明
#ifdef FIRE_DETECTION_PROJECT
class FireDetectionAcquisition;
#endif
#ifdef BEARING_VIBRATION_PROJECT
class BearingVibrationAcquisition;
#endif

class DataAcquisitionFramework : public IDataAcquisition {
public:
    DataAcquisitionFramework();
    ~DataAcquisitionFramework();

    DataAcquisitionFramework(const DataAcquisitionFramework&) = delete;
    DataAcquisitionFramework& operator=(const DataAcquisitionFramework&) = delete;

    ErrorCode initialize() override;
    ErrorCode acquire_data(RawData& data) override;
    bool is_ready() const override;
    ErrorCode configure(const std::string& config_str) override;
    SystemStatus::HardwareStatus diagnose() const override;

#ifdef FIRE_DETECTION_PROJECT
    ErrorCode capture_flame_images(std::vector<cv::Mat>& images);
    ErrorCode adjust_camera_exposure(int camera_id, float exposure);
#endif

#ifdef BEARING_VIBRATION_PROJECT
    ErrorCode read_vibration_data(std::vector<float>& x_data,
                                 std::vector<float>& y_data,
                                 std::vector<float>& z_data);
    ErrorCode calibrate_ad4134();
#endif

    ErrorCode start_streaming();
    ErrorCode stop_streaming();
    ErrorCode set_sample_rate(float rate_hz);
    ErrorCode set_resolution(int width, int height);

    float get_acquisition_fps() const;
    uint64_t get_total_samples() const;
    bool is_streaming() const;

    // 模拟模式接口
    void enableSimulation(bool enable, const std::string& dataPath = "");
    bool isSimulationEnabled() const { return simulation_mode_; }

private:
    ErrorCode initialize_fire_detection();
    ErrorCode initialize_bearing_vibration();

    ProjectType project_type_;
    std::atomic<bool> initialized_{false};
    std::atomic<bool> streaming_{false};

    uint64_t total_samples_{0};
    uint64_t last_sample_time_{0};
    float acquisition_fps_{0.0f};

    ErrorCode last_error_{ErrorCode::SUCCESS};
    std::string error_message_;

    mutable std::mutex status_mutex_;
    struct AcquisitionConfig {
        float sample_rate_hz = 30.0f;
        int image_width = 320;
        int image_height = 320;
        int buffer_capacity = 100;
        bool auto_exposure = true;
        bool auto_white_balance = true;
    } config_;

#ifdef FIRE_DETECTION_PROJECT
    std::unique_ptr<FireDetectionAcquisition> fire_acquisition_;
#endif
#ifdef BEARING_VIBRATION_PROJECT
    std::unique_ptr<BearingVibrationAcquisition> vibration_acquisition_;
#endif

    // 模拟模式相关
    std::atomic<bool> simulation_mode_{false};
    std::string simulation_data_path_;

    struct SimulationState {
#ifdef FIRE_DETECTION_PROJECT
        // 火焰检测模拟：三图组合 (left/center/right + 类别标签)
        // 对应原始数据目录:
        //   datas/FireDetection/fire_images/{left,center,right}/
        //   datas/FireDetection/normal_images/{left,center,right}/
        struct ImageTriplet {
            std::string left_path;
            std::string center_path;
            std::string right_path;
            bool is_fire = false;  // true = fire 类, false = normal 类
        };
        std::vector<ImageTriplet> image_triplets;
        size_t current_index = 0;
#endif
#ifdef BEARING_VIBRATION_PROJECT
        std::vector<std::array<float, 3>> all_data;
        size_t current_index = 0;
        size_t batch_size = 5000;
#endif
    };
    std::unique_ptr<SimulationState> sim_state_;

    ErrorCode openSimulationSource();
    ErrorCode readNextSimulationData(RawData& data);
};

// ============================================================================
// 火焰检测采集类（多线程实现 + 自动识别USB摄像头）
// ============================================================================
#ifdef FIRE_DETECTION_PROJECT
class FireDetectionAcquisition {
public:
    FireDetectionAcquisition();
    ~FireDetectionAcquisition();

    ErrorCode initialize();
    ErrorCode shutdown();
    ErrorCode capture_images(std::vector<cv::Mat>& images);
    ErrorCode set_camera_parameters(int camera_id, const std::string& param, float value);
    bool is_camera_connected(int camera_id) const;
    float get_camera_fps(int camera_id) const;

private:
    // 每个摄像头的帧数据结构
    struct FrameData {
        cv::Mat image;      // 灰度图，224x224
        uint64_t timestamp; // 毫秒
    };

    // 每个摄像头的独立工作线程
    void camera_worker(int id);

    // 自动查找可用的USB摄像头设备路径（按数字排序）
    std::vector<std::string> findUsbCameraDevices();

    // 存储找到的设备路径
    std::vector<std::string> device_paths_;

    int width_  = CAMERA_RESOLUTION_WIDTH;
    int height_ = CAMERA_RESOLUTION_HEIGHT;
    int fps_    = 30;   // 目标帧率

    // 线程控制
    std::atomic<bool> running_{false};
    std::vector<std::thread> workers_;

    // 每个摄像头的帧队列
    using FrameQueue = ConcurrentQueue<FrameData>;
    std::unique_ptr<FrameQueue> queues_[3];

    // 成功打开的摄像头数量
    std::atomic<int> cameras_opened_{0};

    // 初始化状态标志
    std::atomic<bool> initialized_{false};

    // 辅助函数：打开单个摄像头
    ErrorCode openCamera(cv::VideoCapture& cap, const std::string& device, int width, int height, int fps);
};
#endif // FIRE_DETECTION_PROJECT

// ============================================================================
// 轴承振动采集类（保持不变）
// ============================================================================
#ifdef BEARING_VIBRATION_PROJECT
class BearingVibrationAcquisition {
public:
    BearingVibrationAcquisition();
    ~BearingVibrationAcquisition();

    ErrorCode initialize(int spi_channel = SPI_CHANNEL, int spi_speed = SPI_SPEED);
    ErrorCode shutdown();

    ErrorCode read_vibration_data(std::vector<float>& x_data,
                                 std::vector<float>& y_data,
                                 std::vector<float>& z_data,
                                 int samples = 5000);

    ErrorCode calibrate_sensor();
    ErrorCode set_sample_rate(float rate_hz);

    bool is_sensor_connected() const;
    float get_current_sample_rate() const;

private:
    class AD4134Device {
    public:
        AD4134Device();
        ~AD4134Device();

        ErrorCode initialize(int spi_channel, int speed);
        ErrorCode shutdown();

        ErrorCode read_channels(std::vector<float>& ch1_data,
                               std::vector<float>& ch2_data,
                               std::vector<float>& ch3_data,
                               int samples);
        
        ErrorCode init_gpio_pins();                       
        ErrorCode configure_registers();
        ErrorCode set_sample_rate(float rate_hz);
        bool is_initialized() const;

    private:
        int spi_fd_{-1};
        int spi_channel_{0};
        int spi_speed_{1000000};
        bool initialized_{false};

        ErrorCode read_register(uint8_t reg, uint8_t& value);
        ErrorCode write_register(uint8_t reg, uint8_t value);
    };

    std::unique_ptr<AD4134Device> ad4134_device_;
    std::atomic<bool> initialized_{false};
    float current_sample_rate_{SAMPLE_RATE_HZ};
};
#endif // BEARING_VIBRATION_PROJECT

} // namespace MultiProject