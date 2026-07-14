/**
  ******************************************************************************
  * @file    main.cpp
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
#include "../include/common/ProjectDefines.hpp"
#include "../include/projects/FireDetectionProject.hpp"
#include "../include/projects/BearingVibrationProject.hpp"
#ifdef MULTIPROJECT_ENABLE_OLED
#include "../include/common/oled/oled.h"
#endif
#include <iostream>
#include <csignal>
#include <cstdlib>
#include <getopt.h>
#include <filesystem>
#include <thread>
#ifdef MULTIPROJECT_ENABLE_RPI_IO
#include <wiringPi.h>
#endif

namespace fs = std::filesystem;
std::atomic<bool> g_running(true);

#ifdef FIRE_DETECTION_PROJECT
std::unique_ptr<MultiProject::FireDetectionProject> fire_project;
#endif
#ifdef BEARING_VIBRATION_PROJECT
std::unique_ptr<MultiProject::BearingVibrationProject> vibration_project;
#endif

void signal_handler(int signum) {
    const char* prefix = "\n接收到信号 ";
    const char* suffix = ", 正在关闭系统...\n";

    char num_buf[16];
    int num_len = 0;
    int num = signum;
    if (num < 0) { num_buf[0] = '-'; num_len = 1; num = -num; }
    if (num == 0) {
        num_buf[num_len++] = '0';
    } else {
        char temp[16]; int temp_len = 0;
        while (num > 0) { temp[temp_len++] = '0' + (num % 10); num /= 10; }
        for (int i = temp_len - 1; i >= 0; i--) num_buf[num_len++] = temp[i];
    }
    write(STDERR_FILENO, prefix, strlen(prefix));
    write(STDERR_FILENO, num_buf, num_len);
    write(STDERR_FILENO, suffix, strlen(suffix));
    g_running = false;
}

void print_help() {
    std::cout << "多项目检测系统 - 版本 " << SYSTEM_VERSION << "\n"
              << "用法: multi_project_system [选项]\n\n"
              << "选项:\n"
              << "  -h, --help             显示帮助信息\n"
              << "  -c, --config FILE      配置文件路径\n"
              << "  -l, --log-level LEVEL  日志级别 (debug, info, warn, error)\n"
              << "  -d, --data-dir DIR     数据目录路径\n"
              << "  -m, --mode MODE        运行模式 (normal, calibration, test)\n"
              << "  -p, --project PROJECT  指定项目 (fire, vibration)\n"
              << "  --simulate PATH        启用模拟模式并从 PATH 读取数据\n\n"
              << "示例:\n"
              << "  ./multi_project_system --project fire --config config/fire.json\n"
              << "  ./multi_project_system --project vibration --mode calibration\n"
              << "  ./multi_project_system --project fire --simulate ./datas/fire/\n";
}

int main(int argc, char* argv[]) {
    std::string config_path    = "";
    std::string data_dir       = "./data";
    std::string log_level      = "info";
    std::string mode           = "normal";
    std::string project_override = "";
    bool  simulation_enabled   = false;
    std::string simulation_path = "";

    static struct option long_options[] = {
        {"help",     no_argument,       0, 'h'},
        {"config",   required_argument, 0, 'c'},
        {"log-level",required_argument, 0, 'l'},
        {"data-dir", required_argument, 0, 'd'},
        {"mode",     required_argument, 0, 'm'},
        {"project",  required_argument, 0, 'p'},
        {"simulate", required_argument, 0, 2000},
        {0, 0, 0, 0}
    };

    int opt, opt_idx = 0;
    while ((opt = getopt_long(argc, argv, "hc:l:d:m:p:", long_options, &opt_idx)) != -1) {
        switch (opt) {
            case 'h': print_help(); return EXIT_SUCCESS;
            case 'c': config_path = optarg; break;
            case 'l': log_level   = optarg; break;
            case 'd': data_dir    = optarg; break;
            case 'm': mode        = optarg; break;
            case 'p': project_override = optarg;
                      std::cout << "警告: 项目切换需要重新编译\n"; break;
            case 2000: simulation_enabled = true; simulation_path = optarg; break;
            default: print_help(); return EXIT_FAILURE;
        }
    }

    signal(SIGINT,  signal_handler);
    signal(SIGTERM, signal_handler);
    // SIGSEGV 不能"优雅处理"：段错误说明程序状态已损坏，
    // 继续运行会掩盖真正的 bug。恢复默认行为（生成 core dump），
    // 便于用 GDB 定位崩溃位置。
    // signal(SIGSEGV, signal_handler);  // ← 已移除，不再掩盖崩溃

    // ── 初始化树莓派 wiringPi（BCM 编号模式）和 OLED ─────────
#if defined(MULTIPROJECT_ENABLE_RPI_IO) && defined(MULTIPROJECT_ENABLE_OLED)
    // 注意：pigpio 由 ExtendedFeaturesFramework 构造时自动初始化；
    //       wiringPiSetupGpio 仅用于 OLED 的 u8g2 I2C 驱动。
    if (wiringPiSetupGpio() == -1) {
        std::cerr << "wiringPi(GPIO模式) 初始化失败" << std::endl;
    } else {
        if (!initOLED()) {
            std::cerr << "OLED 初始化失败，显示功能不可用" << std::endl;
        }
        // 不再手动 drawOLED，由菜单系统接管
    }
#else
    std::cout << "平台硬件扩展已关闭：跳过 wiringPi/OLED 初始化" << std::endl;
#endif

    try {
        // ── 创建项目对象 ──────────────────────────────────────
#ifdef FIRE_DETECTION_PROJECT
        fire_project = std::make_unique<MultiProject::FireDetectionProject>();
        std::cout << "已创建火焰检测项目对象" << std::endl;
#elif defined(BEARING_VIBRATION_PROJECT)
        vibration_project = std::make_unique<MultiProject::BearingVibrationProject>();
        std::cout << "已创建轴承振动项目对象" << std::endl;
#endif

        // ── 模拟模式 ──────────────────────────────────────────
        if (simulation_enabled) {
#ifdef FIRE_DETECTION_PROJECT
            if (fire_project) { fire_project->enableSimulation(true, simulation_path); }
#elif defined(BEARING_VIBRATION_PROJECT)
            if (vibration_project) { vibration_project->enableSimulation(true, simulation_path); }
#endif
            std::cout << "已启用模拟模式，数据源: " << simulation_path << std::endl;
        }

        // ── 创建数据目录 ──────────────────────────────────────
        if (!data_dir.empty()) {
            try {
                fs::create_directories(data_dir + "/logs");
                fs::create_directories(data_dir + "/models");
                fs::create_directories(data_dir + "/config");
            } catch (const std::exception& e) {
                std::cerr << "创建数据目录失败: " << e.what() << std::endl;
                return EXIT_FAILURE;
            }
        }

        // ── 初始化项目（内部自动启动 OLED 菜单）─────────────
        std::cout << "初始化 " << PROJECT_NAME << "..." << std::endl;
        MultiProject::ErrorCode status;
#ifdef FIRE_DETECTION_PROJECT
        status = fire_project->initialize(config_path);
#elif defined(BEARING_VIBRATION_PROJECT)
        status = vibration_project->initialize(config_path);
#endif
        if (status != MultiProject::ErrorCode::SUCCESS) {
            std::cerr << "系统初始化失败: " << static_cast<int>(status) << std::endl;
            return EXIT_FAILURE;
        }

        // ── 运行系统 ──────────────────────────────────────────
#ifdef FIRE_DETECTION_PROJECT
        if (mode == "calibration")      status = fire_project->calibrate_cameras();
        else if (mode == "test")        status = fire_project->run_self_test();
        else                            status = fire_project->start();
#elif defined(BEARING_VIBRATION_PROJECT)
        if (mode == "calibration")      status = vibration_project->calibrate_sensors();
        else if (mode == "test")        status = vibration_project->run_diagnostic_test();
        else                            status = vibration_project->start();
#endif
        if (status != MultiProject::ErrorCode::SUCCESS) {
            std::cerr << "系统启动失败: " << static_cast<int>(status) << std::endl;
            return EXIT_FAILURE;
        }

        std::cout << "\n系统运行中，按 Ctrl+C 停止\n"
                  << std::string(50, '=') << std::endl;

        // ── 主循环（含诊断心跳）────────────────────────────────
        // 每 DIAG_INTERVAL_S 秒打印一次各线程关键步骤计数快照。
        // 若某计数器长期不变，说明线程卡在其后面的步骤。
        // 正常运行时 infer_done 约每 3~6s +1（CWT耗时），
        // 若连续两次快照 proc_got_raw 不变说明 raw_queue 空/阻塞，
        // 若 proc_cwt_done 不变说明 CWT 卡死，
        // 若 proc_infer_done 不变说明推理卡死，
        // 若 proc_output 不变说明 output_ai_result_current 卡死（PWM/RS485）。
        static constexpr int DIAG_INTERVAL_S = 5;
        auto diag_last = std::chrono::steady_clock::now();

        while (g_running) {
            std::this_thread::sleep_for(std::chrono::milliseconds(100));

            auto now = std::chrono::steady_clock::now();
            if (std::chrono::duration_cast<std::chrono::seconds>(
                    now - diag_last).count() >= DIAG_INTERVAL_S) {
                diag_last = now;

#ifdef BEARING_VIBRATION_PROJECT
                if (vibration_project) {
                    auto acq_iter    = vibration_project->diag_acq_loop_iter_.load();
                    auto acq_got     = vibration_project->diag_acq_got_data_.load();
                    auto acq_push    = vibration_project->diag_acq_pushed_.load();
                    auto proc_iter   = vibration_project->diag_proc_loop_iter_.load();
                    auto proc_raw    = vibration_project->diag_proc_got_raw_.load();
                    auto proc_cwt    = vibration_project->diag_proc_cwt_done_.load();
                    auto proc_istart = vibration_project->diag_proc_infer_start_.load();
                    auto proc_idone  = vibration_project->diag_proc_infer_done_.load();
                    auto proc_out    = vibration_project->diag_proc_output_.load();
                    auto proc_snap   = vibration_project->diag_proc_snapshot_.load();
                    auto proc_save   = vibration_project->diag_proc_save_rec_.load();
                    auto proc_push   = vibration_project->diag_proc_pushed_.load();
                    auto log_iter    = vibration_project->diag_log_loop_iter_.load();

                    std::cout << "\n[DIAG " << DIAG_INTERVAL_S << "s心跳] ──────────────────────────\n"
                              << "  采集线程:  loop=" << acq_iter
                              << "  got_data=" << acq_got
                              << "  pushed=" << acq_push << "\n"
                              << "  处理线程:  loop=" << proc_iter
                              << "  got_raw=" << proc_raw
                              << "  cwt_done=" << proc_cwt << "\n"
                              << "             infer_start=" << proc_istart
                              << "  infer_done=" << proc_idone
                              << "  output=" << proc_out << "\n"
                              << "             snapshot=" << proc_snap
                              << "  save_rec=" << proc_save
                              << "  pushed=" << proc_push << "\n"
                              << "  日志线程:  loop=" << log_iter << "\n"
                              << "  raw_queue=" << vibration_project->raw_queue_size()
                              << "  result_queue=" << vibration_project->result_queue_size()
                              << "\n──────────────────────────────────────\n";
                }
#elif defined(FIRE_DETECTION_PROJECT)
                if (fire_project) {
                    auto acq_iter    = fire_project->diag_acq_loop_iter_.load();
                    auto acq_got     = fire_project->diag_acq_got_data_.load();
                    auto acq_push    = fire_project->diag_acq_pushed_.load();
                    auto proc_iter   = fire_project->diag_proc_loop_iter_.load();
                    auto proc_raw    = fire_project->diag_proc_got_raw_.load();
                    auto proc_fuse   = fire_project->diag_proc_fuse_done_.load();
                    auto proc_istart = fire_project->diag_proc_infer_start_.load();
                    auto proc_idone  = fire_project->diag_proc_infer_done_.load();
                    auto proc_out    = fire_project->diag_proc_output_.load();
                    auto proc_snap   = fire_project->diag_proc_snapshot_.load();
                    auto proc_save   = fire_project->diag_proc_save_rec_.load();
                    auto proc_push   = fire_project->diag_proc_pushed_.load();
                    auto log_iter    = fire_project->diag_log_loop_iter_.load();

                    std::cout << "\n[DIAG " << DIAG_INTERVAL_S << "s心跳] ──────────────────────────\n"
                              << "  采集线程:  loop=" << acq_iter
                              << "  got_data=" << acq_got
                              << "  pushed=" << acq_push << "\n"
                              << "  处理线程:  loop=" << proc_iter
                              << "  got_raw=" << proc_raw
                              << "  fuse_done=" << proc_fuse << "\n"
                              << "             infer_start=" << proc_istart
                              << "  infer_done=" << proc_idone
                              << "  output=" << proc_out << "\n"
                              << "             snapshot=" << proc_snap
                              << "  save_rec=" << proc_save
                              << "  pushed=" << proc_push << "\n"
                              << "  日志线程:  loop=" << log_iter << "\n"
                              << "  raw_queue=" << fire_project->raw_queue_size()
                              << "  result_queue=" << fire_project->result_queue_size()
                              << "\n──────────────────────────────────────\n";
                }
#endif
            }
        }

    } catch (const std::exception& e) {
        std::cerr << "系统异常: " << e.what() << std::endl;
        return EXIT_FAILURE;
    }

    // ── 关机 ──────────────────────────────────────────────────
    std::cout << "\n正在关闭系统..." << std::endl;

#ifdef FIRE_DETECTION_PROJECT
    if (fire_project) { fire_project->stop(); fire_project->shutdown(); }
#elif defined(BEARING_VIBRATION_PROJECT)
    if (vibration_project) { vibration_project->stop(); vibration_project->shutdown(); }
#endif

    std::cout << "系统关闭完成" << std::endl;
    return EXIT_SUCCESS;
}

