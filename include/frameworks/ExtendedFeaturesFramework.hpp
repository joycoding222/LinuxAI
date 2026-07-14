/**
  ******************************************************************************
  * @file    ExtendedFeaturesFramework.hpp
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
#include <atomic>
#include <functional>
#include <array>
#include <mutex>
#include <thread>
#include <chrono>

namespace MultiProject {

class DisplayLoggingFramework;

// ── 74HC595 通道索引 ─────────────────────────────────────────────────
enum class LedChannel : uint8_t {
    WORKING_NORMAL = 0,
    BEARING_OUTER  = 1,
    FIRE_NORMAL    = 2,
    BEARING_INNER  = 3,
    BEARING_BALL   = 4,
    FIRE_ALARM     = 5,
    DEVICE_ERROR   = 6,
    BUZZER         = 7,
};

// ── OLED 菜单页枚举 ──────────────────────────────────────────────────
enum class MenuPage : uint8_t {
    STANDBY        = 0,  // 待机界面（系统名称 + 操作提示）
    PROJECT_STATUS = 1,  // 项目运行状态
    LOG_BEARING    = 2,  // 轴承异常日志（近一周）
    LOG_FIRE       = 3,  // 火焰异常日志（近一周）
    EXPORT_LOG     = 4,  // 导出日志
    SHUTDOWN       = 5,  // 关机确认
    SETTINGS       = 6,  // 设置菜单（长按 2s 进入）
    PAGE_COUNT     = 7,
};

// ── 设置菜单项枚举 ───────────────────────────────────────────────────
enum class SettingsItem : uint8_t {
    CONF_THRESHOLD = 0,  // 置信度阈值（0.10~0.95，步进0.05）
    ALARM_DELAY    = 1,  // 报警延迟秒数（0~60，步进5）
    ITEM_COUNT     = 2,
};

// ── 菜单交互模式 ─────────────────────────────────────────────────────
// NORMAL   : LEFT/RIGHT 切换页面，MODE 进入查看模式
// VIEW     : 已进入某页查看（Log翻页）；MODE 短按退出；长按2s进入 EDIT
// EDIT     : 设置模式，光标闪烁；LEFT/RIGHT 调值；MODE 短按切换项，长按退出
enum class MenuMode : uint8_t {
    NORMAL = 0,
    VIEW   = 1,
    EDIT   = 2,
};

// ────────────────────────────────────────────────────────────────────
class ExtendedFeaturesFramework : public IExtendedFeatures {
public:
    ExtendedFeaturesFramework();
    ~ExtendedFeaturesFramework() override;

    // ── PWR_OFF ────────────────────────────────────────────────────
    void      set_shutdown_callback(std::function<void()> cb);
    ErrorCode initialize_pwr_off();

    // ── 4-8mA 状态信号 ─────────────────────────────────────────────
    ErrorCode output_standby();
    ErrorCode output_infer_failed();
    ErrorCode output_reserved_6();
    ErrorCode output_reserved_7();

    // ── 8-20mA 分类结果 ────────────────────────────────────────────
    ErrorCode output_ai_result_current(int class_id, float confidence);
    ErrorCode output_ai_result_current(const ModelOutput& output);

    // ── 继电器 ─────────────────────────────────────────────────────
    ErrorCode initialize_relay();
    ErrorCode relay_set(unsigned int gpio, bool on);
    ErrorCode relay_reset_all();

    // ── 74HC595D LED / 蜂鸣器 ──────────────────────────────────────
    ErrorCode initialize_hc595();
    ErrorCode led_set(LedChannel ch, bool on);
    ErrorCode led_all_off();
    ErrorCode led_write_raw(uint8_t state);

    // ── OLED 菜单系统 ──────────────────────────────────────────────

    /**
     * @brief 初始化菜单：配置三个按键、启动刷新线程
     *
     * 调用后 OLED 显示 STANDBY 画面，等待用户按键进入菜单。
     * 必须在 pigpio 初始化后调用。
     *
     * @param dl  DisplayLoggingFramework 指针（不转移所有权）
     */
    ErrorCode initialize_menu(DisplayLoggingFramework* dl);

    /** 停止菜单刷新线程并释放按键中断 */
    void shutdown_menu();

    /**
     * @brief 更新 Project Status 快照（每次 AI 推理后调用，线程安全）
     * @param snap  最新状态快照
     */
    void update_menu_snapshot(const MenuSnapshot& snap);

    // ── 设置值读取接口（供推理模块使用）──────────────────────────
    float get_conf_threshold() const;   // 当前置信度阈值
    int   get_alarm_delay()    const;   // 当前报警延迟（秒）

    // ── 原有接口 ───────────────────────────────────────────────────
    ErrorCode check_for_updates()  override;
    ErrorCode perform_update()     override;
    ErrorCode switch_to_bootloader()  override;
    ErrorCode switch_to_application() override;
    ErrorCode verify_checksum()    override;
    ErrorCode send_sms_alert(const std::string& message,
                             const std::vector<std::string>& phone_numbers) override;
    ErrorCode send_email_alert(const std::string& subject,
                               const std::string& message) override;
    ErrorCode connect_to_server(const std::string& server_url) override;
    ErrorCode send_diagnostic_data(const SystemStatus& status) override;
    ErrorCode auto_calibrate()     override;
    ErrorCode set_power_mode(int mode) override;
    float     get_battery_level()  override;

private:
    // ── pigpio ─────────────────────────────────────────────────────
    bool pigpio_initialized_{false};

    // ── PWR_OFF ────────────────────────────────────────────────────
    std::function<void()> shutdown_callback_;
    std::atomic<bool>     pwr_off_triggered_{false};
    static void pwr_off_alert(int gpio, int level, uint32_t tick, void* ud);
    void        on_pwr_off();

    // ── RS485 ──────────────────────────────────────────────────────
    int  serial_fd_{-1};
    bool rs485_initialized_{false};
    ErrorCode initialize_rs485();
    void      rs485_send_enable();
    void      rs485_receive_enable();
    ErrorCode rs485_send_frame(uint8_t type, uint8_t class_id,
                               float conf, float ma);
    ErrorCode output_status_signal(float ma, uint8_t code);

    // ── 继电器 ─────────────────────────────────────────────────────
    bool relay_initialized_{false};
    void relay_update(int class_id);

    // ── 74HC595D ───────────────────────────────────────────────────
    bool hc595_initialized_{false};
    std::array<bool, 8> hc595_shadow_{};
    void hc595_shift_bit(bool data);
    void hc595_flush();
    void led_update(int class_id);

    // ── OLED 菜单状态 ──────────────────────────────────────────────
    DisplayLoggingFramework* dl_{nullptr};

    mutable std::mutex  menu_mtx_;
    MenuPage            cur_page_{MenuPage::STANDBY};
    MenuMode            menu_mode_{MenuMode::NORMAL};  // 当前交互模式
    bool                menu_inited_{false};
    std::atomic<bool>   menu_running_{false};
    std::thread         menu_thread_;

    // Project Status 快照
    MenuSnapshot snap_;

    // 日志翻页（VIEW 模式下生效）
    int                         log_idx_{0};
    std::vector<AbnormalRecord> log_cache_;      // 真实缓存（受 menu_mtx_ 保护）
    MenuPage                    log_cache_page_{MenuPage::PAGE_COUNT};

    // 关机二次确认
    bool shutdown_confirm_{false};

    // 设置菜单（EDIT 模式）
    SettingsItem settings_item_{SettingsItem::CONF_THRESHOLD};
    float        conf_threshold_{0.50f};      // 置信度阈值（0.10~0.95）
    int          alarm_delay_{0};             // 报警延迟（0~60s）
    static constexpr float CONF_STEP  = 0.05f;
    static constexpr float CONF_MIN   = 0.10f;
    static constexpr float CONF_MAX   = 0.95f;
    static constexpr int   DELAY_STEP = 5;
    static constexpr int   DELAY_MIN  = 0;
    static constexpr int   DELAY_MAX  = 60;

    // 光标闪烁（EDIT 模式，menu_loop 每 500ms 翻转）
    bool cursor_visible_{true};
    uint32_t last_blink_ms_{0};
    static constexpr uint32_t BLINK_PERIOD_MS = 500;

    // ── 按键防抖 & 长按检测 ────────────────────────────────────────
    static constexpr uint32_t DEBOUNCE_MS      = 50;    // 去抖时间
    static constexpr uint32_t LONG_PRESS_MS    = 600;   // 普通长按（关机）
    static constexpr uint32_t LONG_PRESS_EDIT  = 2000;  // 长按2s进入EDIT模式

    // KEY_MODE：下降沿记录按下时刻，上升沿判定短/长按
    std::atomic<uint32_t> key_mode_press_ms_{0};
    std::atomic<uint32_t> key_mode_last_ms_{0};

    // KEY_LEFT / KEY_RIGHT：下降沿触发
    std::atomic<uint32_t> key_left_last_ms_{0};
    std::atomic<uint32_t> key_right_last_ms_{0};

    // ── 菜单内部方法 ───────────────────────────────────────────────
    void menu_loop();
    void render_page();

    // 渲染函数
    void render_standby();
    void render_project_status();
    void render_log_page(MenuPage page);
    void render_export_page();
    void render_shutdown_page();
    void render_settings();           // EDIT 模式下渲染设置页（含光标闪烁）

    // 锁外渲染（menu_loop 使用，所有状态通过参数传入，无竞态）
    void render_page_unlocked(MenuPage page, MenuMode mode,
                              const MenuSnapshot& snap,
                              bool cursor_visible, bool shutdown_confirm,
                              int log_idx,
                              SettingsItem settings_item,
                              float conf_threshold, int alarm_delay,
                              const std::vector<AbnormalRecord>& log_cache);

    // 日志操作（reload_log_cache 改为仅在锁外调用）
    void reload_log_cache(MenuPage page);
    void do_export();

    // 按键响应（重构后的三键逻辑）
    void on_key_mode_short();         // MODE 短按
    void on_key_mode_long();          // MODE 长按（≥600ms，关机确认/切换项）
    void on_key_mode_very_long();     // MODE 超长按（≥2000ms，进入/退出EDIT）
    void on_key_left();               // LEFT：上一页 / 上一条记录 / 减小值
    void on_key_right();              // RIGHT：下一页 / 下一条记录 / 增大值

    // 页面切换（NORMAL 模式）
    void page_next();
    void page_prev();

    // pigpio alert 静态回调
    static void cb_key_mode (int gpio, int level, uint32_t tick, void* ud);
    static void cb_key_left (int gpio, int level, uint32_t tick, void* ud);
    static void cb_key_right(int gpio, int level, uint32_t tick, void* ud);

    // OLED 工具
    static void oled2(const std::string& l1, bool cn1,
                      const std::string& l2, bool cn2);
    static void oled3(const std::string& l1, bool cn1,
                      const std::string& l2, bool cn2,
                      const std::string& l3, bool cn3);
    static void oled4(const std::string& l1, bool cn1,
                      const std::string& l2, bool cn2,
                      const std::string& l3, bool cn3,
                      const std::string& l4, bool cn4);
    static std::string fmt_conf(float c);
    static std::string fmt_ma(float ma);
    static uint32_t    mono_ms();
};

} // namespace MultiProject
