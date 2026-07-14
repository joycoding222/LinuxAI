/**
  ******************************************************************************
  * @file    fire_detection_config.hpp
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
// config/fire_detection_config.hpp
#ifndef FIRE_DETECTION_CONFIG_HPP
#define FIRE_DETECTION_CONFIG_HPP

#include <string>
#include <vector>

namespace FireDetectionConfig {

// ============================================================================
// 硬件配置
// ============================================================================

// USB摄像头配置（3个摄像头）
struct CameraConfig {
    struct CameraParams {
        int camera_id = 0;           // 摄像头ID（/dev/video0等）
        std::string name = "Front Camera";
        int width = 640;             // 分辨率宽度
        int height = 480;            // 分辨率高度
        int fps = 30;                // 帧率
        float exposure = -1.0f;      // 曝光值（-1表示自动）
        float gain = -1.0f;          // 增益值（-1表示自动）
        std::string v4l2_params;     // V4L2参数字符串
    };
    
    std::vector<CameraParams> cameras = {
        {0, "Front Camera", 640, 480, 30, -1.0f, -1.0f, ""},
        {1, "Left Camera", 640, 480, 30, -1.0f, -1.0f, ""},
        {2, "Right Camera", 640, 480, 30, -1.0f, -1.0f, ""}
    };
};


// ============================================================================
// AI模型配置
// ============================================================================

struct ModelConfig {
    // ONNX模型路径
    std::string model_path = "../models/fire_detection/fire_detection_model.onnx";
    
    // 模型参数
    struct ModelParams {
        int input_width = 320;       // 模型输入宽度
        int input_height = 320;      // 模型输入高度
        int num_classes = 1;         // 类别数（火焰检测为1）
        
        // YOLO特定参数
        std::vector<float> strides = {8.0f, 16.0f, 32.0f};
        std::vector<std::vector<float>> anchors = {
            {10, 13, 16, 30, 33, 23},
            {30, 61, 62, 45, 59, 119},
            {116, 90, 156, 198, 373, 326}
        };
    } params;
    
    // 推理参数
    struct InferenceParams {
        float confidence_threshold = 0.25f;  // 置信度阈值
        float nms_threshold = 0.45f;         // NMS阈值
        bool use_cuda = false;               // 使用CUDA加速
        int max_batch_size = 1;              // 最大批量大小
    } inference;
    
    // 预处理参数
    struct PreprocessParams {
        bool normalize = true;               // 归一化
        std::vector<float> mean = {0.485f, 0.456f, 0.406f};
        std::vector<float> std = {0.229f, 0.224f, 0.225f};
        bool bgr_to_rgb = true;              // BGR转RGB
        bool letterbox = true;               // 保持宽高比填充
    } preprocess;
};

// ============================================================================
// 检测算法配置
// ============================================================================

struct DetectionConfig {
    // 火焰特征参数
    struct FlameFeatures {
        float min_flame_area = 50.0f;        // 最小火焰面积（像素）
        float max_flame_area = 5000.0f;      // 最大火焰面积（像素）
        float color_threshold = 0.6f;        // 颜色阈值
        float flicker_frequency_min = 1.0f;  // 闪烁频率最小值（Hz）
        float flicker_frequency_max = 20.0f; // 闪烁频率最大值（Hz）
        float movement_threshold = 5.0f;     // 运动阈值
    } flame;
    
    // 多摄像头融合
    struct MultiCamera {
        bool enable_fusion = true;           // 启用多摄像头融合
        float overlap_threshold = 0.3f;      // 重叠区域阈值
        std::vector<std::vector<float>> camera_matrix = {
            {1.0f, 0.0f, 0.0f},
            {0.0f, 1.0f, 0.0f},
            {0.0f, 0.0f, 1.0f}
        }; // 摄像头变换矩阵
    } multicam;
    
    // 时间序列分析
    struct TemporalAnalysis {
        int history_frames = 30;             // 历史帧数
        float persistence_threshold = 0.7f;  // 持续性阈值
        bool enable_temporal_filter = true;  // 启用时间滤波器
    } temporal;
};

// ============================================================================
// 报警配置
// ============================================================================

struct AlarmConfig {
    // 报警阈值
    struct Thresholds {
        float flame_confidence = 0.5f;       // 火焰置信度阈值
        float flame_size = 100.0f;           // 火焰大小阈值（像素）
        int consecutive_frames = 3;          // 连续检测帧数
        float temperature_threshold = 60.0f; // 温度阈值（摄氏度）
        float smoke_density = 50.0f;         // 烟雾浓度阈值
    } thresholds;
    
    // 报警延迟
    struct Delays {
        int initial_alarm_delay = 0;         // 初始报警延迟（秒）
        int repeat_alarm_interval = 30;      // 重复报警间隔（秒）
        int auto_reset_time = 300;           // 自动复位时间（秒）
    } delays;
    
    // 报警方式
    struct Methods {
        bool enable_buzzer = true;           // 启用蜂鸣器
        bool enable_sms = true;              // 启用短信报警
        bool enable_email = true;            // 启用邮件报警
        bool enable_relay = true;            // 启用继电器报警
    } methods;
};

// ============================================================================
// 显示和日志配置
// ============================================================================

struct DisplayConfig {
    // OLED显示配置
    struct OLED {
        bool enabled = true;                  // 启用OLED
        int i2c_address = 0x3C;               // I2C地址
        int width = 128;                      // 屏幕宽度
        int height = 64;                      // 屏幕高度
        int refresh_rate = 2;                 // 刷新率（Hz）
    } oled;
    
    // 视频显示
    struct VideoDisplay {
        bool show_video = true;               // 显示视频流
        bool show_fps = true;                 // 显示FPS
        bool show_bounding_boxes = true;      // 显示边界框
        bool show_confidence = true;          // 显示置信度
        int display_width = 800;              // 显示宽度
        int display_height = 600;             // 显示高度
    } video;
    
    // 日志配置
    struct Logging {
        std::string log_dir = "/var/log/fire_detection";
        bool save_raw_images = false;         // 保存原始图像
        bool save_processed_images = true;    // 保存处理后的图像
        bool save_detection_results = true;   // 保存检测结果
        int max_log_files = 100;              // 最大日志文件数
        int max_file_size_mb = 100;           // 单个文件最大大小（MB）
        std::string log_format = "json";      // 日志格式（json/text）
    } logging;
};

// ============================================================================
// 系统配置
// ============================================================================

struct SystemConfig {
    // 性能配置
    struct Performance {
        int target_fps = 15;                  // 目标帧率
        int buffer_size = 10;                 // 缓冲区大小
        bool enable_multithreading = true;    // 启用多线程
        int num_threads = 4;                  // 线程数
    } performance;
    
    // 自检配置
    struct SelfCheck {
        bool enable_self_check = true;        // 启用自检
        int check_interval = 300;             // 检查间隔（秒）
        float fps_threshold = 5.0f;           // FPS阈值
        float memory_threshold = 80.0f;       // 内存使用阈值（%）
        float temperature_threshold = 85.0f;  // 温度阈值（摄氏度）
    } self_check;
    
    // 网络配置
    struct Network {
        bool enable_remote_monitoring = false; // 启用远程监控
        std::string server_ip = "192.168.1.100";
        int server_port = 8080;
        int heartbeat_interval = 30;          // 心跳间隔（秒）
    } network;
    
    // 电源管理
    struct PowerManagement {
        bool enable_sleep_mode = false;       // 启用睡眠模式
        int sleep_timeout = 300;              // 睡眠超时（秒）
        bool enable_power_saving = true;      // 启用省电模式
    } power;
};

// ============================================================================
// 完整配置结构
// ============================================================================

struct FireDetectionConfig {
    CameraConfig camera;
    ModelConfig model;
    DetectionConfig detection;
    AlarmConfig alarm;
    DisplayConfig display;
    SystemConfig system;
    
    // 版本信息
    std::string version = "2.0.0";
    std::string config_date = "2024-01-01";
    
    // 加载和保存配置
    bool loadFromFile(const std::string& filename);
    bool saveToFile(const std::string& filename);
    std::string toJson() const;
    bool fromJson(const std::string& json_str);
};

} // namespace FireDetectionConfig

#endif // FIRE_DETECTION_CONFIG_HPP