/**
  ******************************************************************************
  * @file    ProjectDefines.hpp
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

#include <iostream>
#include <chrono>
#include <thread>
#include <atomic>
#include <memory>
#include <vector>
#include <string>
#include <cstring>
#include <cmath>
#include <algorithm>
#include <numeric>
#include <functional>
#include <mutex>
#include <condition_variable>
#include <map>
#include <unordered_map>
#include <queue>
#include <deque>
#include <fstream>
#include <sstream>
#include <iomanip>
#include <cstdint>
#include <cfloat>
#include <csignal>
#include <getopt.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/select.h>
#include <linux/videodev2.h>
#include <jpeglib.h>

// 项目选择宏（注释掉不需要的项目，只保留一个激活）
// #define FIRE_DETECTION_PROJECT    // 火焰检测项目
// #define BEARING_VIBRATION_PROJECT  // 轴承故障诊断项目

// 系统版本
#define SYSTEM_VERSION "2.0.0"
#define SYSTEM_NAME "Multi-Project Detection System"

// 调试模式
#ifdef DEBUG
#define LOG_DEBUG(msg) std::cout << "[DEBUG] " << msg << std::endl
#else
#define LOG_DEBUG(msg)
#endif

// 项目类型枚举
enum class ProjectType {
    FIRE_DETECTION = 0,
    BEARING_VIBRATION = 1,
    UNKNOWN = 255
};

// 任务类型枚举
enum class TaskType {
    CLASSIFICATION = 0,
    REGRESSION = 1,
    ANOMALY_DETECTION = 2,
    MULTI_TASK = 3,
    UNKNOWN = 4
};

// 性能监控
#define ENABLE_PERFORMANCE_MONITOR
#define MAX_FPS 30
#define BUFFER_SIZE 10

// 数据记录
#define ENABLE_DATA_LOGGING
#define LOG_FILE_PATH "/var/log/multi_project_system.log"
#define MAX_LOG_FILES 10
#define MAX_LOG_SIZE_MB 100

// 安全特性
#define ENABLE_WATCHDOG
#define WATCHDOG_TIMEOUT_MS 5000
#define ENABLE_CRC_CHECK
#define ENABLE_SECURE_BOOT

// ============================================================================
// 项目特定宏
// ============================================================================

#ifdef FIRE_DETECTION_PROJECT
    #define CURRENT_PROJECT ProjectType::FIRE_DETECTION
    #define PROJECT_NAME "Fire Detection System"
    #define MODEL_PATH "../models/fire_detection/fire_detection_model.onnx"
    #define NUM_CAMERAS 3
    #define CAMERA_RESOLUTION_WIDTH 640
    #define CAMERA_RESOLUTION_HEIGHT 480
    #define DEFAULT_TASK TaskType::CLASSIFICATION
    // 摄像头设备文件
    #define CAMERA_DEVICE_LEFT  "/dev/video0"
    #define CAMERA_DEVICE_CENTER "/dev/video1"
    #define CAMERA_DEVICE_RIGHT  "/dev/video2"
#elif defined(BEARING_VIBRATION_PROJECT)
    #define CURRENT_PROJECT ProjectType::BEARING_VIBRATION
    #define PROJECT_NAME "Bearing Vibration Detection System"
    #define MODEL_PATH "../models/bearing_vibration/bearing_vibration_model.onnx"
    #define SPI_CHANNEL 0
    #define SPI_SPEED 2000000
    #define ADC_CHANNELS 3  // X, Y, Z轴
    #define SAMPLE_RATE_HZ 50000  // 外部时钟6.4MHz, OSR=4 => 50k SPS
    #define DEFAULT_TASK TaskType::ANOMALY_DETECTION
#else
    #error "No project defined! Please define FIRE_DETECTION_PROJECT or BEARING_VIBRATION_PROJECT"
#endif

// ============================================================================
// 通用宏函数
// ============================================================================

#define SAFE_DELETE(ptr) \
    do { \
        if (ptr) { \
            delete ptr; \
            ptr = nullptr; \
        } \
    } while(0)

#define SAFE_DELETE_ARRAY(ptr) \
    do { \
        if (ptr) { \
            delete[] ptr; \
            ptr = nullptr; \
        } \
    } while(0)

#define CHECK_STATUS(status) \
    do { \
        if ((status) != MultiProject::ErrorCode::SUCCESS) { \
            std::cerr << "Error at " << __FILE__ << ":" << __LINE__ << " - Code: " << static_cast<int>(status) << std::endl; \
            return (status); \
        } \
    } while(0)

#ifdef ENABLE_PERFORMANCE_MONITOR
    #define TIME_MEASURE_START(name) \
        auto start_##name = std::chrono::high_resolution_clock::now()
    #define TIME_MEASURE_END(name) \
        auto end_##name = std::chrono::high_resolution_clock::now(); \
        auto duration_##name = std::chrono::duration_cast<std::chrono::microseconds>(end_##name - start_##name); \
        LOG_DEBUG("Timer " #name ": " << duration_##name.count() << "us")
#else
    #define TIME_MEASURE_START(name)
    #define TIME_MEASURE_END(name)
#endif