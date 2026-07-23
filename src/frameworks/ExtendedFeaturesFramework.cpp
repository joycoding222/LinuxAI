/**
  ******************************************************************************
  * @file    ExtendedFeaturesFramework.cpp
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
#include "ExtendedFeaturesFramework.hpp"
#include "DisplayLoggingFramework.hpp"
#include "../common/ProjectDefines.hpp"

#include <iostream>
#include <cmath>
#include <algorithm>
#include <cstring>
#include <cstdio>
#include <ctime>
#include <sstream>
#include <iomanip>

#include <fcntl.h>
#include <unistd.h>
#include <termios.h>
#include <sys/ioctl.h>

#ifdef MULTIPROJECT_ENABLE_RPI_IO
extern "C" {
#include <pigpio.h>
}
#else
#include "common/platform/HardwareCompat.hpp"
#endif

extern "C" {
#include "oled.h"
}

namespace MultiProject {

// ============================================================================
// 常量 / GPIO 定义
// ============================================================================

static constexpr unsigned int PWM_PIN      = 18;
static constexpr unsigned int PWM_FREQ_HZ  = 1000;
static constexpr float        LINEAR_K     = 50.580f;
static constexpr float        LINEAR_B     = -0.0153f;
static constexpr float        MA_MIN       = 4.0f;
static constexpr float        MA_MAX       = 20.0f;

static constexpr float MA_STANDBY          = 4.0f;
static constexpr float MA_INFER_FAIL       = 5.0f;
static constexpr float MA_RESERVED_6       = 6.0f;
static constexpr float MA_RESERVED_7       = 7.0f;
static constexpr float MA_CLASS_BASE       = 8.0f;

static constexpr float BEARING_DENORMAL    = 11.0f;
static constexpr float BEARING_BALLFAULT   = 14.0f;
static constexpr float BEARING_CAGEFAULT   = 17.0f;
static constexpr float BEARING_OUTERRACE   = 20.0f;
static constexpr float FIRE_NORMAL_MA      = 14.0f;
static constexpr float FIRE_FIRE_MA        = 20.0f;

static constexpr unsigned int PWR_OFF_PIN  = 4;

static constexpr unsigned int RS485_DE_PIN = 24;
static constexpr const char*  RS485_PORT   = "/dev/ttyAMA0";
static constexpr int          RS485_BAUD   = B9600;
static constexpr uint8_t      FRAME_H1     = 0x55;
static constexpr uint8_t      FRAME_H2     = 0xAA;
static constexpr uint8_t      FRAME_STATUS = 0x01;
static constexpr uint8_t      FRAME_RESULT = 0x02;
static constexpr size_t       FRAME_LEN    = 8;

static constexpr unsigned int RELAY_BEARING_PIN = 17;
static constexpr unsigned int RELAY_FIRE_PIN    = 27;

static constexpr unsigned int HC595_DS   = 23;
static constexpr unsigned int HC595_STCP = 26;
static constexpr unsigned int HC595_SHCP = 22;
static constexpr uint8_t CH_WORK    = 0;
static constexpr uint8_t CH_B_OUTER = 1;
static constexpr uint8_t CH_F_OK    = 2;
static constexpr uint8_t CH_B_CAGE  = 3;
static constexpr uint8_t CH_B_BALL  = 4;
static constexpr uint8_t CH_F_ALARM = 5;
static constexpr uint8_t CH_DEV_ERR = 6;
static constexpr uint8_t CH_BEE     = 7;

static constexpr unsigned int KEY_MODE_PIN  = 5;
static constexpr unsigned int KEY_LEFT_PIN  = 6;
static constexpr unsigned int KEY_RIGHT_PIN = 13;

// 刷新间隔：100ms，保证按键响应及时、光标闪烁流畅
// （原500ms会让RIGHT键感觉"无反应"）
static constexpr int MENU_PERIOD_MS = 100;

// ============================================================================
// PWM 工具
// ============================================================================

static unsigned int ma_to_duty(float ma) {
    ma  = std::max(MA_MIN, std::min(MA_MAX, ma));
    float pct = 100.0f - (150.0f / 120.0f) * 2.0f * (ma - LINEAR_B) / LINEAR_K * 100.0f;
    pct = std::max(0.0f, std::min(100.0f, pct));
    unsigned int d = static_cast<unsigned int>(pct * 10000.0f + 0.5f);
    return d > 1000000u ? 1000000u : d;
}

static bool pwm_output(float ma) {
    int r = gpioHardwarePWM(PWM_PIN, PWM_FREQ_HZ, ma_to_duty(ma));
    if (r != 0) { std::cerr << "[PWM] 失败 ma=" << ma << " ret=" << r << std::endl; return false; }
    std::cout << "[PWM] " << ma << "mA" << std::endl;
    return true;
}

// ============================================================================
// 构造 / 析构
// ============================================================================

ExtendedFeaturesFramework::ExtendedFeaturesFramework() {
#ifdef MULTIPROJECT_ENABLE_RPI_IO
    if (gpioInitialise() < 0) {
        std::cerr << "[EXT] pigpio 初始化失败" << std::endl;
        pigpio_initialized_ = false;
    } else {
        pigpio_initialized_ = true;
        pwm_output(MA_STANDBY);
    }
    if (initialize_rs485()  == ErrorCode::SUCCESS) std::cout << "[RS485] 就绪" << std::endl;
    if (initialize_relay()  == ErrorCode::SUCCESS) std::cout << "[RELAY] 就绪" << std::endl;
    if (initialize_hc595()  == ErrorCode::SUCCESS) std::cout << "[HC595] 就绪" << std::endl;
#else
    std::cout << "[EXT] 通用 Linux 模式：GPIO/PWM/RS485/OLED 扩展已关闭" << std::endl;
#endif
}

ExtendedFeaturesFramework::~ExtendedFeaturesFramework() {
    shutdown_menu();
    led_all_off();
    relay_reset_all();
    if (pigpio_initialized_) { pwm_output(MA_STANDBY); gpioTerminate(); }
    if (serial_fd_ >= 0) { rs485_receive_enable(); close(serial_fd_); }
}

// ============================================================================
// RS485
// ============================================================================

ErrorCode ExtendedFeaturesFramework::initialize_rs485() {
    if (pigpio_initialized_) {
        gpioSetMode(RS485_DE_PIN, PI_OUTPUT);
        gpioWrite(RS485_DE_PIN, 0);
    }
    serial_fd_ = open(RS485_PORT, O_RDWR | O_NOCTTY | O_NDELAY);
    if (serial_fd_ < 0) return ErrorCode::HARDWARE_INIT_FAILED;

    struct termios opt{};
    tcgetattr(serial_fd_, &opt);
    cfsetispeed(&opt, RS485_BAUD);  cfsetospeed(&opt, RS485_BAUD);
    opt.c_cflag &= ~CSIZE;  opt.c_cflag |= CS8;
    opt.c_cflag |= PARENB;  opt.c_cflag &= ~PARODD;
    opt.c_cflag &= ~CSTOPB; opt.c_cflag |= CREAD | CLOCAL;
    opt.c_iflag &= ~(IXON | IXOFF | IXANY); opt.c_iflag |= INPCK;
    opt.c_oflag = 0; opt.c_lflag = 0;
    opt.c_cc[VMIN] = 0; opt.c_cc[VTIME] = 10;
    tcflush(serial_fd_, TCIFLUSH);
    if (tcsetattr(serial_fd_, TCSANOW, &opt) != 0) {
        close(serial_fd_); serial_fd_ = -1;
        return ErrorCode::HARDWARE_INIT_FAILED;
    }
    rs485_initialized_ = true;
    return ErrorCode::SUCCESS;
}

void ExtendedFeaturesFramework::rs485_send_enable() {
    if (pigpio_initialized_) gpioWrite(RS485_DE_PIN, 1);
    if (serial_fd_ >= 0) tcdrain(serial_fd_);
}
void ExtendedFeaturesFramework::rs485_receive_enable() {
    if (pigpio_initialized_) gpioWrite(RS485_DE_PIN, 0);
}

ErrorCode ExtendedFeaturesFramework::rs485_send_frame(uint8_t type, uint8_t class_id,
                                                        float conf, float ma) {
    if (!rs485_initialized_ || serial_fd_ < 0) return ErrorCode::NOT_INITIALIZED;
    uint16_t cf = static_cast<uint16_t>(
        std::max(0.0f, std::min(1.0f, conf)) * 10000.0f + 0.5f);
    uint8_t frame[FRAME_LEN] = {
        FRAME_H1, FRAME_H2, type, class_id,
        static_cast<uint8_t>(cf >> 8), static_cast<uint8_t>(cf & 0xFF),
        static_cast<uint8_t>(std::floor(ma)),
        static_cast<uint8_t>(std::round((ma - std::floor(ma)) * 100.0f))
    };
    rs485_send_enable();
    ssize_t w = write(serial_fd_, frame, FRAME_LEN);
    tcdrain(serial_fd_);
    rs485_receive_enable();
    return (w == static_cast<ssize_t>(FRAME_LEN)) ? ErrorCode::SUCCESS
                                                   : ErrorCode::GPIO_WRITE_FAILED;
}

// ============================================================================
// 继电器
// ============================================================================

ErrorCode ExtendedFeaturesFramework::initialize_relay() {
    if (!pigpio_initialized_) return ErrorCode::GPIO_INIT_FAILED;
    gpioSetMode(RELAY_BEARING_PIN, PI_OUTPUT); gpioWrite(RELAY_BEARING_PIN, 0);
    gpioSetMode(RELAY_FIRE_PIN,    PI_OUTPUT); gpioWrite(RELAY_FIRE_PIN, 0);
    relay_initialized_ = true;
    return ErrorCode::SUCCESS;
}
ErrorCode ExtendedFeaturesFramework::relay_set(unsigned int gpio, bool on) {
    if (!relay_initialized_) return ErrorCode::NOT_INITIALIZED;
    return gpioWrite(gpio, on ? 1 : 0) == 0 ? ErrorCode::SUCCESS : ErrorCode::GPIO_WRITE_FAILED;
}
ErrorCode ExtendedFeaturesFramework::relay_reset_all() {
    if (!pigpio_initialized_) return ErrorCode::GPIO_INIT_FAILED;
    gpioWrite(RELAY_BEARING_PIN, 0);
    gpioWrite(RELAY_FIRE_PIN, 0);
    return ErrorCode::SUCCESS;
}
void ExtendedFeaturesFramework::relay_update(int class_id) {
    if (!relay_initialized_) return;
#ifdef BEARING_VIBRATION_PROJECT
    gpioWrite(RELAY_BEARING_PIN, class_id != 0 ? 1 : 0);
#elif defined(FIRE_DETECTION_PROJECT)
    gpioWrite(RELAY_FIRE_PIN, class_id != 0 ? 1 : 0);
#endif
}

// ============================================================================
// 74HC595D
// ============================================================================

ErrorCode ExtendedFeaturesFramework::initialize_hc595() {
    if (!pigpio_initialized_) return ErrorCode::GPIO_INIT_FAILED;
    gpioSetMode(HC595_DS,   PI_OUTPUT); gpioWrite(HC595_DS,   0);
    gpioSetMode(HC595_STCP, PI_OUTPUT); gpioWrite(HC595_STCP, 0);
    gpioSetMode(HC595_SHCP, PI_OUTPUT); gpioWrite(HC595_SHCP, 0);
    hc595_shadow_.fill(false);
    hc595_initialized_ = true;
    hc595_flush();
    return ErrorCode::SUCCESS;
}
void ExtendedFeaturesFramework::hc595_shift_bit(bool data) {
    gpioWrite(HC595_DS,   data ? 1 : 0);
    gpioWrite(HC595_SHCP, 0);
    gpioWrite(HC595_SHCP, 1);
}
void ExtendedFeaturesFramework::hc595_flush() {
    if (!hc595_initialized_ && !pigpio_initialized_) return;
    for (int i = 0; i < 8; ++i) hc595_shift_bit(!hc595_shadow_[i]);
    gpioWrite(HC595_STCP, 1);
    gpioWrite(HC595_STCP, 0);
}
ErrorCode ExtendedFeaturesFramework::led_set(LedChannel ch, bool on) {
    if (!hc595_initialized_) return ErrorCode::NOT_INITIALIZED;
    uint8_t idx = static_cast<uint8_t>(ch);
    if (idx >= 8) return ErrorCode::INVALID_PARAMETER;
    hc595_shadow_[idx] = on;
    hc595_flush();
    return ErrorCode::SUCCESS;
}
ErrorCode ExtendedFeaturesFramework::led_all_off() {
    if (!pigpio_initialized_) return ErrorCode::GPIO_INIT_FAILED;
    hc595_shadow_.fill(false);
    hc595_flush();
    return ErrorCode::SUCCESS;
}
ErrorCode ExtendedFeaturesFramework::led_write_raw(uint8_t state) {
    if (!hc595_initialized_) return ErrorCode::NOT_INITIALIZED;
    for (int i = 0; i < 8; ++i) hc595_shadow_[i] = (state >> (7 - i)) & 0x01;
    hc595_flush();
    return ErrorCode::SUCCESS;
}
void ExtendedFeaturesFramework::led_update(int class_id) {
    if (!hc595_initialized_) return;
    hc595_shadow_.fill(false);
#ifdef BEARING_VIBRATION_PROJECT
    switch (class_id) {
        case 0: hc595_shadow_[CH_WORK]    = true; break;
        case 1: hc595_shadow_[CH_DEV_ERR] = true; hc595_shadow_[CH_B_BALL]  = true; hc595_shadow_[CH_BEE] = true; break;
        case 2: hc595_shadow_[CH_DEV_ERR] = true; hc595_shadow_[CH_B_CAGE]  = true; hc595_shadow_[CH_BEE] = true; break;
        case 3: hc595_shadow_[CH_DEV_ERR] = true; hc595_shadow_[CH_B_OUTER] = true; hc595_shadow_[CH_BEE] = true; break;
        default: break;
    }
#elif defined(FIRE_DETECTION_PROJECT)
    switch (class_id) {
        case 0: hc595_shadow_[CH_WORK] = true; hc595_shadow_[CH_F_OK]    = true; break;
        case 1: hc595_shadow_[CH_DEV_ERR] = true; hc595_shadow_[CH_F_ALARM] = true; hc595_shadow_[CH_BEE] = true; break;
        default: break;
    }
#endif
    hc595_flush();
}

// ============================================================================
// 状态信号
// ============================================================================

ErrorCode ExtendedFeaturesFramework::output_status_signal(float ma, uint8_t code) {
    ErrorCode r = ErrorCode::SUCCESS;
    if (pigpio_initialized_ && !pwm_output(ma)) r = ErrorCode::GPIO_WRITE_FAILED;
    if (relay_initialized_) { gpioWrite(RELAY_BEARING_PIN, 0); gpioWrite(RELAY_FIRE_PIN, 0); }
    led_all_off();
    rs485_send_frame(FRAME_STATUS, code, 0.0f, ma);
    return r;
}
ErrorCode ExtendedFeaturesFramework::output_standby()     { if (!pigpio_initialized_) return ErrorCode::GPIO_INIT_FAILED; return output_status_signal(MA_STANDBY,    0x04); }
ErrorCode ExtendedFeaturesFramework::output_infer_failed(){ if (!pigpio_initialized_) return ErrorCode::GPIO_INIT_FAILED; return output_status_signal(MA_INFER_FAIL, 0x05); }
ErrorCode ExtendedFeaturesFramework::output_reserved_6()  { if (!pigpio_initialized_) return ErrorCode::GPIO_INIT_FAILED; return output_status_signal(MA_RESERVED_6, 0x06); }
ErrorCode ExtendedFeaturesFramework::output_reserved_7()  { if (!pigpio_initialized_) return ErrorCode::GPIO_INIT_FAILED; return output_status_signal(MA_RESERVED_7, 0x07); }

ErrorCode ExtendedFeaturesFramework::output_ai_result_current(int class_id, float conf) {
    if (!pigpio_initialized_) return ErrorCode::GPIO_INIT_FAILED;
    conf = std::max(0.0f, std::min(1.0f, conf));
    float rated = MA_CLASS_BASE;
#ifdef BEARING_VIBRATION_PROJECT
    switch (class_id) {
        case 0: rated = BEARING_DENORMAL;  break;
        case 1: rated = BEARING_BALLFAULT; break;
        case 2: rated = BEARING_CAGEFAULT; break;
        case 3: rated = BEARING_OUTERRACE; break;
        default: return output_infer_failed();
    }
#elif defined(FIRE_DETECTION_PROJECT)
    switch (class_id) {
        case 0: rated = FIRE_NORMAL_MA; break;
        case 1: rated = FIRE_FIRE_MA;   break;
        default: return output_infer_failed();
    }
#else
    return output_standby();
#endif
    float ma = MA_CLASS_BASE + (rated - MA_CLASS_BASE) * conf;
    bool ok = pwm_output(ma);
    relay_update(class_id);
    led_update(class_id);
    rs485_send_frame(FRAME_RESULT, static_cast<uint8_t>(class_id), conf, ma);
    return ok ? ErrorCode::SUCCESS : ErrorCode::GPIO_WRITE_FAILED;
}
ErrorCode ExtendedFeaturesFramework::output_ai_result_current(const ModelOutput& o) {
    return output_ai_result_current(o.classification.class_id, o.classification.confidence);
}

// ============================================================================
// PWR_OFF
// ============================================================================

void ExtendedFeaturesFramework::set_shutdown_callback(std::function<void()> cb) {
    shutdown_callback_ = std::move(cb);
}
ErrorCode ExtendedFeaturesFramework::initialize_pwr_off() {
    if (!pigpio_initialized_) return ErrorCode::GPIO_INIT_FAILED;
    gpioSetMode(PWR_OFF_PIN, PI_INPUT);
    if (gpioSetAlertFuncEx(PWR_OFF_PIN, pwr_off_alert, this) != 0)
        return ErrorCode::GPIO_INIT_FAILED;
    std::cout << "[PWR_OFF] BCM4 监听已启动" << std::endl;
    return ErrorCode::SUCCESS;
}
void ExtendedFeaturesFramework::pwr_off_alert(int, int level, uint32_t, void* ud) {
    if (level == 1) static_cast<ExtendedFeaturesFramework*>(ud)->on_pwr_off();
}
void ExtendedFeaturesFramework::on_pwr_off() {
    bool expected = false;
    if (!pwr_off_triggered_.compare_exchange_strong(expected, true)) return;
    std::cerr << "[PWR_OFF] 意外断电，执行安全关机..." << std::endl;
    if (pigpio_initialized_) pwm_output(MA_STANDBY);
    led_all_off();
    relay_reset_all();
    rs485_send_frame(FRAME_STATUS, 0xFF, 0.0f, MA_STANDBY);
    {
        std::time_t now = std::time(nullptr);
        char buf[32];
        std::strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S", std::localtime(&now));
        FILE* f = fopen("log/system.log", "a");
        if (f) { fprintf(f, "%s Power-off protection triggered!\n", buf); fclose(f); }
    }
    if (shutdown_callback_) shutdown_callback_();
    std::system("sudo shutdown now");
}

// ============================================================================
// 设置值对外接口
// ============================================================================

float ExtendedFeaturesFramework::get_conf_threshold() const {
    std::lock_guard<std::mutex> lk(menu_mtx_);
    return conf_threshold_;
}
int ExtendedFeaturesFramework::get_alarm_delay() const {
    std::lock_guard<std::mutex> lk(menu_mtx_);
    return alarm_delay_;
}

// ============================================================================
// OLED 菜单工具
// ============================================================================

uint32_t ExtendedFeaturesFramework::mono_ms() {
    using namespace std::chrono;
    return static_cast<uint32_t>(
        duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count());
}
std::string ExtendedFeaturesFramework::fmt_conf(float c) {
    char buf[10]; snprintf(buf, sizeof(buf), "%.1f%%", c * 100.0f); return buf;
}
std::string ExtendedFeaturesFramework::fmt_ma(float ma) {
    char buf[12]; snprintf(buf, sizeof(buf), "%.2fmA", ma); return buf;
}
void ExtendedFeaturesFramework::oled2(const std::string& l1, bool cn1,
                                      const std::string& l2, bool cn2) {
    drawOLED(l1.c_str(), cn1, l2.c_str(), cn2);
}
void ExtendedFeaturesFramework::oled3(const std::string& l1, bool cn1,
                                      const std::string& l2, bool cn2,
                                      const std::string& l3, bool cn3) {
    drawOLED3(l1.c_str(), cn1, l2.c_str(), cn2, l3.c_str(), cn3);
}
void ExtendedFeaturesFramework::oled4(const std::string& l1, bool cn1,
                                      const std::string& l2, bool cn2,
                                      const std::string& l3, bool cn3,
                                      const std::string& l4, bool cn4) {
    drawOLED4(l1.c_str(), cn1, l2.c_str(), cn2, l3.c_str(), cn3, l4.c_str(), cn4);
}

// ============================================================================
// initialize_menu / shutdown_menu / update_menu_snapshot
// ============================================================================

ErrorCode ExtendedFeaturesFramework::initialize_menu(DisplayLoggingFramework* dl) {
    if (!pigpio_initialized_) {
        std::cerr << "[Menu] pigpio 未初始化，菜单不可用" << std::endl;
        return ErrorCode::GPIO_INIT_FAILED;
    }
    dl_ = dl;

    for (unsigned int pin : {KEY_MODE_PIN, KEY_LEFT_PIN, KEY_RIGHT_PIN}) {
        gpioSetMode(pin, PI_INPUT);
        gpioSetPullUpDown(pin, PI_PUD_UP);
    }
    gpioSetAlertFuncEx(KEY_MODE_PIN,  cb_key_mode,  this);
    gpioSetAlertFuncEx(KEY_LEFT_PIN,  cb_key_left,  this);
    gpioSetAlertFuncEx(KEY_RIGHT_PIN, cb_key_right, this);

    cur_page_         = MenuPage::STANDBY;
    menu_mode_        = MenuMode::NORMAL;
    shutdown_confirm_ = false;
    log_idx_          = 0;
    log_cache_page_   = MenuPage::PAGE_COUNT;
    cursor_visible_   = true;
    last_blink_ms_    = 0;

    menu_inited_  = true;
    menu_running_.store(true);
    menu_thread_  = std::thread([this]{ menu_loop(); });

    std::cout << "[Menu] 初始化完成  MODE=BCM" << KEY_MODE_PIN
              << "  LEFT=BCM" << KEY_LEFT_PIN
              << "  RIGHT=BCM" << KEY_RIGHT_PIN << std::endl;
    return ErrorCode::SUCCESS;
}

void ExtendedFeaturesFramework::shutdown_menu() {
    if (!menu_inited_) return;
    menu_running_.store(false);
    if (menu_thread_.joinable()) menu_thread_.join();
    if (pigpio_initialized_) {
        gpioSetAlertFuncEx(KEY_MODE_PIN,  nullptr, nullptr);
        gpioSetAlertFuncEx(KEY_LEFT_PIN,  nullptr, nullptr);
        gpioSetAlertFuncEx(KEY_RIGHT_PIN, nullptr, nullptr);
    }
    menu_inited_ = false;
    std::cout << "[Menu] 已停止" << std::endl;
}

void ExtendedFeaturesFramework::update_menu_snapshot(const MenuSnapshot& snap) {
    std::lock_guard<std::mutex> lk(menu_mtx_);
    snap_ = snap;
}

// ============================================================================
// 菜单后台刷新线程
// ============================================================================

void ExtendedFeaturesFramework::menu_loop() {
    while (menu_running_.load()) {
        // ── 第一步：在锁内快速复制所有需要渲染的状态（纯内存操作）───
        MenuPage     page_snap;
        MenuMode     mode_snap;
        MenuSnapshot data_snap;
        bool         cursor_snap;
        bool         shutdown_snap;
        int          log_idx_snap;
        SettingsItem settings_snap;
        float        conf_snap;
        int          delay_snap;
        std::vector<AbnormalRecord> log_cache_snap;  // 日志本地副本（无竞态）
        bool         log_needs_reload = false;
        MenuPage     log_reload_page  = MenuPage::PAGE_COUNT;

        {
            std::lock_guard<std::mutex> lk(menu_mtx_);

            if (menu_mode_ == MenuMode::EDIT) {
                uint32_t now = mono_ms();
                if (now - last_blink_ms_ >= BLINK_PERIOD_MS) {
                    cursor_visible_ = !cursor_visible_;
                    last_blink_ms_  = now;
                }
            }

            page_snap      = cur_page_;
            mode_snap      = menu_mode_;
            data_snap      = snap_;
            cursor_snap    = cursor_visible_;
            shutdown_snap  = shutdown_confirm_;
            log_idx_snap   = log_idx_;
            settings_snap  = settings_item_;
            conf_snap      = conf_threshold_;
            delay_snap     = alarm_delay_;
            log_cache_snap = log_cache_;  // 值拷贝，锁内完成，之后无竞态

            if ((page_snap == MenuPage::LOG_BEARING || page_snap == MenuPage::LOG_FIRE)
                && log_cache_page_ != page_snap) {
                log_needs_reload = true;
                log_reload_page  = page_snap;
            }
        }
        // ── 锁已释放 ──────────────────────────────────────────────

        // ── 第二步：如需重载日志，在锁外执行文件IO ───────────────
        if (log_needs_reload && dl_) {
            std::vector<AbnormalRecord> new_cache;
            ProjectType pt = (log_reload_page == MenuPage::LOG_BEARING)
                                 ? ProjectType::BEARING_VIBRATION
                                 : ProjectType::FIRE_DETECTION;
            dl_->load_week_abnormal(pt, new_cache);  // 文件IO，锁外

            {
                std::lock_guard<std::mutex> lk(menu_mtx_);
                log_cache_      = std::move(new_cache);
                log_cache_page_ = log_reload_page;
                log_idx_        = log_cache_.empty() ? 0
                                  : static_cast<int>(log_cache_.size()) - 1;
                log_idx_snap    = log_idx_;
                log_cache_snap  = log_cache_;  // 更新本地副本
            }
        }

        // ── 第三步：完全在锁外执行 I²C OLED 渲染 ────────────────
        render_page_unlocked(page_snap, mode_snap, data_snap,
                             cursor_snap, shutdown_snap,
                             log_idx_snap, settings_snap,
                             conf_snap, delay_snap,
                             log_cache_snap);   // ← 传入本地副本，无竞态

        std::this_thread::sleep_for(std::chrono::milliseconds(MENU_PERIOD_MS));
    }
}

void ExtendedFeaturesFramework::render_page_unlocked(
        MenuPage page, MenuMode mode,
        const MenuSnapshot& snap,
        bool cursor_visible, bool shutdown_confirm,
        int log_idx,
        SettingsItem settings_item,
        float conf_threshold, int alarm_delay,
        const std::vector<AbnormalRecord>& log_cache)
{
    // EDIT 模式：渲染设置页（参数化，无需持锁）
    if (mode == MenuMode::EDIT) {
        const char* cur_mark = cursor_visible ? ">" : " ";
        std::string r2, r3;
        switch (settings_item) {
            case SettingsItem::CONF_THRESHOLD: {
                r2 = std::string(cur_mark) + "Conf threshold";
                char buf[20]; snprintf(buf, sizeof(buf), "< %.2f >", conf_threshold);
                r3 = buf; break;
            }
            case SettingsItem::ALARM_DELAY: {
                r2 = std::string(cur_mark) + "Alarm delay";
                char buf[20]; snprintf(buf, sizeof(buf), "< %ds >", alarm_delay);
                r3 = buf; break;
            }
            default: r2 = ">Settings"; r3 = ""; break;
        }
        drawOLED4("Settings [EDIT]",     false,
                  r2.c_str(),            false,
                  r3.c_str(),            false,
                  "L/R:adj M:next 2s:exit", false);
        return;
    }

    // 普通页面渲染
    switch (page) {
        // ── STANDBY ──────────────────────────────────────────────
        case MenuPage::STANDBY: {
#ifdef FIRE_DETECTION_PROJECT
            const char* NAME = "Fire Detection";
#elif defined(BEARING_VIBRATION_PROJECT)
            const char* NAME = "Bearing Diag.";
#else
            const char* NAME = "Multi-Detect";
#endif
            const char* hint = (mode == MenuMode::VIEW)
                               ? "MODE:Back  L/R:page"
                               : "L:Prev  R:Next";
            drawOLED4(NAME,              false,
                      "Running...",      false,
                      hint,              false,
                      "MODE:Enter page", false);
            break;
        }

        // ── PROJECT_STATUS ────────────────────────────────────────
        case MenuPage::PROJECT_STATUS: {
            std::string r2;
            bool r2_cn = false;
            switch (snap.run_state) {
                case MenuSnapshot::RunState::RUNNING:
                    r2 = "Running..."; break;
                case MenuSnapshot::RunState::SUCCESS:
                    r2 = snap.result_label + " " + fmt_conf(snap.result_confidence);
                    r2_cn = true; break;
                case MenuSnapshot::RunState::FAILED:
                    r2 = "Fail:" + snap.fail_reason.substr(
                             0, std::min<size_t>(snap.fail_reason.size(), 8)); break;
            }
            std::string ts5 = snap.result_timestamp.size() >= 5
                                  ? snap.result_timestamp.substr(0, 5) : "--:--";
            std::string r3 = ts5 + "  " + fmt_ma(snap.current_ma);
            std::string r4 = std::string("BRG:")
                           + (snap.relay_bearing ? "ON " : "OFF")
                           + "  FIRE:"
                           + (snap.relay_fire ? "ON " : "OFF");
            drawOLED4("Project Status", false,
                      r2.c_str(), r2_cn,
                      r3.c_str(), false,
                      r4.c_str(), false);
            break;
        }

        // ── LOG_BEARING / LOG_FIRE ────────────────────────────────
        case MenuPage::LOG_BEARING:
        case MenuPage::LOG_FIRE: {
            const bool is_bearing = (page == MenuPage::LOG_BEARING);
            const char* title = is_bearing ? "Bearing Log" : "Fire Log";

            if (log_cache.empty()) {
                drawOLED4(title,          false,
                          "No records",   false,
                          "in past week", false,
                          (mode == MenuMode::VIEW) ? "MODE:Back" : "MODE:Enter",
                          false);
                break;
            }

            int total = static_cast<int>(log_cache.size());
            int idx   = std::max(0, std::min(log_idx, total - 1));
            const AbnormalRecord& r = log_cache[static_cast<size_t>(idx)];

            char nbuf[32];            snprintf(nbuf, sizeof(nbuf), " %d/%d", idx + 1, total);
            std::string r1 = std::string(title) + nbuf;
            std::string ts = r.timestamp.size() >= 16
                                 ? r.timestamp.substr(5, 11) : r.timestamp;
            std::string r3 = r.class_name;
            std::string r4;
            if (mode == MenuMode::VIEW) {
                char cbuf[8], mbuf[10];
                snprintf(cbuf, sizeof(cbuf), "%.0f%%", r.confidence * 100.0f);
                snprintf(mbuf, sizeof(mbuf), "%.1fmA", r.current_ma);
                r4 = std::string(cbuf) + "  " + mbuf + " L/R:flip";
            } else {
                char cbuf[8];
                snprintf(cbuf, sizeof(cbuf), "%.0f%%", r.confidence * 100.0f);
                r4 = std::string(cbuf) + "  MODE:Enter";
            }
            drawOLED4(r1.c_str(), false, ts.c_str(), false,
                      r3.c_str(), is_bearing, r4.c_str(), false);
            break;
        }

        // ── EXPORT_LOG ────────────────────────────────────────────
        case MenuPage::EXPORT_LOG:
            if (mode == MenuMode::NORMAL) {
                drawOLED4("Export Log",        false,
                          "L:Prev  R:Next",    false,
                          "MODE:Enter",        false,
                          "to confirm export", false);
            } else {
                drawOLED4("Export Log",       false,
                          "MODE: Do export",  false,
                          "L/R: Back",        false,
                          "",                 false);
            }
            break;

        // ── SHUTDOWN ──────────────────────────────────────────────
        case MenuPage::SHUTDOWN:
            if (mode == MenuMode::NORMAL) {
                drawOLED4("Shutdown",           false,
                          "L:Prev  R:Next",     false,
                          "MODE:Enter",         false,
                          "to confirm",         false);
            } else if (!shutdown_confirm) {
                drawOLED4("Shutdown",           false,
                          "MODE: Confirm",      false,
                          "L/R: Back",          false,
                          "",                   false);
            } else {
                drawOLED4("Are you sure?",      false,
                          "Press MODE again",   false,
                          "to power off",       false,
                          "L/R: Cancel",        false);
            }
            break;

        default:
            drawOLED4("Bearing Diag.", false, "Running...", false,
                      "L:Prev  R:Next", false, "MODE:Enter page", false);
            break;
    }
}

// render_page：按键回调持锁时调用，快速刷新当前页面
// 注意：必须已持有 menu_mtx_
void ExtendedFeaturesFramework::render_page() {
    render_page_unlocked(cur_page_, menu_mode_, snap_,
                         cursor_visible_, shutdown_confirm_,
                         log_idx_, settings_item_,
                         conf_threshold_, alarm_delay_,
                         log_cache_);  // 持锁时直接传成员变量，安全
}

// ============================================================================
// 页面渲染
// ============================================================================

// ── STANDBY（待机）────────────────────────────────────────────────────
// NORMAL模式下：LEFT/RIGHT 切换页面，MODE 进入当前页的 VIEW 模式
void ExtendedFeaturesFramework::render_standby() {
#ifdef FIRE_DETECTION_PROJECT
    static const std::string NAME = "Fire Detection";
#elif defined(BEARING_VIBRATION_PROJECT)
    static const std::string NAME = "Bearing Diag.";
#else
    static const std::string NAME = "Multi-Detect";
#endif
    const char* hint = (menu_mode_ == MenuMode::VIEW)
                       ? "MODE:Back  L/R:page"   // VIEW 模式下提示
                       : "L:Prev  R:Next";
    oled4(NAME,               false,
          "Running...",       false,
          hint,               false,
          "MODE:Enter page",  false);
}

// ── Project Status（运行状态）─────────────────────────────────────────
// 四行布局（6x13 英文，中文行用 wqy16）：
//   Row1(y=12): "Project Status"  标题（英文小字体）
//   Row2(y=26): 检测结果 + 置信度（中文 wqy16，若有中文标签）
//   Row3(y=40): "HH:MM  XX.XXmA"  时间+电流（英文）
//   Row4(y=55): "BRG:ON  FIRE:OFF" 继电器（英文）
void ExtendedFeaturesFramework::render_project_status() {
    // ── Row1：页面标题 ──────────────────────────────────────────
    const std::string r1 = "Project Status";

    // ── Row2：检测状态 / 最新结果 + 置信度 ─────────────────────
    std::string r2;
    bool r2_chinese = false;
    switch (snap_.run_state) {
        case MenuSnapshot::RunState::RUNNING:
            r2 = "Running...";
            break;
        case MenuSnapshot::RunState::SUCCESS:
            r2 = snap_.result_label + " " + fmt_conf(snap_.result_confidence);
            r2_chinese = true;   // result_label 可能含中文
            break;
        case MenuSnapshot::RunState::FAILED:
            r2 = "Fail:" + snap_.fail_reason.substr(
                     0, std::min<size_t>(snap_.fail_reason.size(), 8));
            break;
    }

    // ── Row3：时间 + 电流 ───────────────────────────────────────
    // "22:48  12.43mA" ≈ 14字符 × 6px = 84px，绰绰有余
    std::string ts5 = snap_.result_timestamp.size() >= 5
                          ? snap_.result_timestamp.substr(0, 5)
                          : "--:--";
    std::string r3 = ts5 + "  " + fmt_ma(snap_.current_ma);

    // ── Row4：继电器状态 ────────────────────────────────────────
    // "BRG:ON  FIRE:OFF" = 16字符 × 6px = 96px ✓（原9x18B会超限）
    std::string r4 = std::string("BRG:")
                   + (snap_.relay_bearing ? "ON " : "OFF")
                   + "  FIRE:"
                   + (snap_.relay_fire ? "ON " : "OFF");

    oled4(r1, false, r2, r2_chinese, r3, false, r4, false);
}

// ── Log Bearing / Log Fire（异常日志）────────────────────────────────
// Row1: 序号/总数  MM-DD HH:MM
// Row2: 类别名称（中文/英文）
// Row3: 置信度%  电流mA
void ExtendedFeaturesFramework::reload_log_cache(MenuPage page) {
    if (!dl_) { log_cache_.clear(); log_cache_page_ = page; return; }
    log_cache_.clear();
    ProjectType pt = (page == MenuPage::LOG_BEARING)
                         ? ProjectType::BEARING_VIBRATION
                         : ProjectType::FIRE_DETECTION;
    dl_->load_week_abnormal(pt, log_cache_);
    log_cache_page_ = page;
    log_idx_ = log_cache_.empty() ? 0 : static_cast<int>(log_cache_.size()) - 1;
}

void ExtendedFeaturesFramework::render_log_page(MenuPage page) {
    if (log_cache_page_ != page) reload_log_cache(page);

    const bool is_bearing = (page == MenuPage::LOG_BEARING);
    const char* title = is_bearing ? "Bearing Log" : "Fire Log";

    if (log_cache_.empty()) {
        oled4(title,          false,
              "No records",   false,
              "in past week", false,
              (menu_mode_ == MenuMode::VIEW) ? "MODE:Back" : "MODE:Enter",
              false);
        return;
    }

    int total = static_cast<int>(log_cache_.size());
    int idx   = std::max(0, std::min(log_idx_, total - 1));
    const AbnormalRecord& r = log_cache_[static_cast<size_t>(idx)];

    // Row1: "Bearing Log  3/7"
    char nbuf[32];
    snprintf(nbuf, sizeof(nbuf), " %d/%d", idx + 1, total);
    std::string r1 = std::string(title) + nbuf;

    // Row2: "MM-DD HH:MM"
    std::string ts = r.timestamp.size() >= 16
                         ? r.timestamp.substr(5, 11)
                         : r.timestamp;

    // Row3: 类别名称
    std::string r3 = r.class_name;

    // Row4: VIEW模式显示翻页提示 + 置信度，NORMAL模式显示进入提示
    std::string r4;
    if (menu_mode_ == MenuMode::VIEW) {
        char cbuf[8], mbuf[10];
        snprintf(cbuf, sizeof(cbuf), "%.0f%%", r.confidence * 100.0f);
        snprintf(mbuf, sizeof(mbuf), "%.1fmA", r.current_ma);
        r4 = std::string(cbuf) + "  " + mbuf + " L/R:flip";
    } else {
        char cbuf[8];
        snprintf(cbuf, sizeof(cbuf), "%.0f%%", r.confidence * 100.0f);
        r4 = std::string(cbuf) + "  MODE:Enter";
    }

    oled4(r1, false, ts, false, r3, is_bearing, r4, false);
}

// ── Export Log ────────────────────────────────────────────────────────
// NORMAL模式：显示切换提示，不显示确认按钮
// VIEW模式  ：显示 MODE:Export  L/R:Back
void ExtendedFeaturesFramework::render_export_page() {
    if (menu_mode_ == MenuMode::NORMAL) {
        oled4("Export Log",        false,
              "L:Prev  R:Next",    false,
              "MODE:Enter",        false,
              "to confirm export", false);
    } else {
        oled4("Export Log",       false,
              "MODE: Do export",  false,
              "L/R: Back",        false,
              "",                 false);
    }
}

void ExtendedFeaturesFramework::do_export() {
    // 注意：此函数必须在 menu_mtx_ 释放后调用（锁外），避免死锁
    // 更新显示：导出中
    drawOLED4("Exporting...", false, "Please wait", false, "", false, "", false);

    ErrorCode r = dl_ ? dl_->export_week_logs("/tmp/log_export")
                      : ErrorCode::NOT_INITIALIZED;
    if (r == ErrorCode::SUCCESS) {
        drawOLED4("Export done!",    false, "/tmp/log_export", false,
                  "", false, "MODE:Back", false);
        std::cout << "[Menu] 日志已导出到 /tmp/log_export" << std::endl;
    } else {
        drawOLED4("Export failed",  false, "Check storage",  false,
                  "", false, "MODE:Back", false);
    }
    // sleep 在锁外，不会阻塞任何其他线程
    std::this_thread::sleep_for(std::chrono::seconds(2));
}

// ── Shutdown ──────────────────────────────────────────────────────────
// NORMAL模式：仅提示进入
// VIEW模式  ：显示确认/二次确认界面
void ExtendedFeaturesFramework::render_shutdown_page() {
    if (menu_mode_ == MenuMode::NORMAL) {
        oled4("Shutdown",           false,
              "L:Prev  R:Next",     false,
              "MODE:Enter",         false,
              "to confirm",         false);
    } else if (!shutdown_confirm_) {
        oled4("Shutdown",           false,
              "MODE: Confirm",      false,
              "L/R: Back",          false,
              "",                   false);
    } else {
        oled4("Are you sure?",      false,
              "Press MODE again",   false,
              "to power off",       false,
              "L/R: Cancel",        false);
    }
}

// ── Settings (EDIT模式) ───────────────────────────────────────────────
// 光标闪烁：cursor_visible_ 每500ms翻转，当前值行用 "[" / "]" 或 ">" 标记
void ExtendedFeaturesFramework::render_settings() {
    // 光标标记：EDIT模式下当前值行加闪烁符号
    const char* cur_mark = cursor_visible_ ? ">" : " ";

    std::string r2, r3;
    switch (settings_item_) {
        case SettingsItem::CONF_THRESHOLD: {
            r2 = std::string(cur_mark) + "Conf threshold";
            char buf[20];
            snprintf(buf, sizeof(buf), "< %.2f >", conf_threshold_);
            r3 = buf;
            break;
        }
        case SettingsItem::ALARM_DELAY: {
            r2 = std::string(cur_mark) + "Alarm delay";
            char buf[20];
            snprintf(buf, sizeof(buf), "< %ds >", alarm_delay_);
            r3 = buf;
            break;
        }
        default:
            r2 = ">Settings";
            r3 = "";
            break;
    }
    // Row4: 操作提示
    oled4("Settings [EDIT]",    false,
          r2,                   false,
          r3,                   false,
          "L/R:adj M:next 2s:exit", false);
}

// ============================================================================
// 页面切换辅助（普通模式）
// ============================================================================

// 菜单顺序：STANDBY → STATUS → LOG_BEARING → LOG_FIRE → EXPORT → SHUTDOWN → STANDBY
static MenuPage next_page(MenuPage p) {
    switch (p) {
        case MenuPage::STANDBY:        return MenuPage::PROJECT_STATUS;
        case MenuPage::PROJECT_STATUS: return MenuPage::LOG_BEARING;
        case MenuPage::LOG_BEARING:    return MenuPage::LOG_FIRE;
        case MenuPage::LOG_FIRE:       return MenuPage::EXPORT_LOG;
        case MenuPage::EXPORT_LOG:     return MenuPage::SHUTDOWN;
        case MenuPage::SHUTDOWN:       return MenuPage::STANDBY;
        default:                       return MenuPage::STANDBY;
    }
}
static MenuPage prev_page(MenuPage p) {
    switch (p) {
        case MenuPage::STANDBY:        return MenuPage::SHUTDOWN;
        case MenuPage::PROJECT_STATUS: return MenuPage::STANDBY;
        case MenuPage::LOG_BEARING:    return MenuPage::PROJECT_STATUS;
        case MenuPage::LOG_FIRE:       return MenuPage::LOG_BEARING;
        case MenuPage::EXPORT_LOG:     return MenuPage::LOG_FIRE;
        case MenuPage::SHUTDOWN:       return MenuPage::EXPORT_LOG;
        default:                       return MenuPage::STANDBY;
    }
}

void ExtendedFeaturesFramework::page_next() {
    // 切换到下一页时重置临时状态
    if (cur_page_ == MenuPage::SHUTDOWN) shutdown_confirm_ = false;
    MenuPage np = next_page(cur_page_);
    // 进入日志页时重载缓存
    if (np == MenuPage::LOG_BEARING || np == MenuPage::LOG_FIRE)
        log_cache_page_ = MenuPage::PAGE_COUNT;
    cur_page_ = np;
}
void ExtendedFeaturesFramework::page_prev() {
    if (cur_page_ == MenuPage::SHUTDOWN) shutdown_confirm_ = false;
    MenuPage pp = prev_page(cur_page_);
    if (pp == MenuPage::LOG_BEARING || pp == MenuPage::LOG_FIRE)
        log_cache_page_ = MenuPage::PAGE_COUNT;
    cur_page_ = pp;
}

// ============================================================================
// 按键响应逻辑（重构 v2）
//
// 三种交互模式（MenuMode）：
//   NORMAL : LEFT/RIGHT 切换页面，MODE 短按进入 VIEW 模式
//   VIEW   : 已进入某页查看（Log 翻页，Export/Shutdown 确认）
//            MODE 短按 = 退出 VIEW 回 NORMAL；
//            VIEW 页内操作：
//              Log    → LEFT:上一条  RIGHT:下一条（循环）
//              Export → MODE:执行导出  LEFT/RIGHT:退出 VIEW
//              Shutdown → MODE:确认/关机  LEFT/RIGHT:取消
//   EDIT   : 长按2s进入，调整设置值，光标闪烁
//            LEFT:减  RIGHT:加  MODE短按:切换下一项  MODE长按:退出EDIT
//
// 按键汇总：
//   LEFT  → NORMAL:上一页  VIEW/Log:上一条(循环)  VIEW/其他:退出  EDIT:减值
//   RIGHT → NORMAL:下一页  VIEW/Log:下一条(循环)  VIEW/其他:退出  EDIT:加值
//   MODE短按 → NORMAL:进VIEW  VIEW:退NORMAL/确认  EDIT:切换项
//   MODE长按(≥600ms) → 特殊确认（Shutdown二次确认保留，普通页不处理）
//   MODE超长按(≥2000ms) → NORMAL/VIEW:进EDIT  EDIT:退EDIT
// ============================================================================

// ── MODE 短按 ─────────────────────────────────────────────────────────
void ExtendedFeaturesFramework::on_key_mode_short() {
    bool do_export_flag    = false;
    bool do_shutdown_flag  = false;

    {
        std::lock_guard<std::mutex> lk(menu_mtx_);

        // ── EDIT 模式：短按切换下一设置项 ──────────────────────────
        if (menu_mode_ == MenuMode::EDIT) {
            int next_idx = (static_cast<int>(settings_item_) + 1)
                           % static_cast<int>(SettingsItem::ITEM_COUNT);
            settings_item_ = static_cast<SettingsItem>(next_idx);
            cursor_visible_ = true;
            last_blink_ms_  = mono_ms();
            render_page();
            return;
        }

        // ── NORMAL 模式：进入 VIEW 模式 ─────────────────────────────
        if (menu_mode_ == MenuMode::NORMAL) {
            menu_mode_ = MenuMode::VIEW;
            if (cur_page_ == MenuPage::LOG_BEARING || cur_page_ == MenuPage::LOG_FIRE) {
                reload_log_cache(cur_page_);
                if (!log_cache_.empty())
                    log_idx_ = static_cast<int>(log_cache_.size()) - 1;
            }
            render_page();
            return;
        }

        // ── VIEW 模式：页面专属操作，仅设置标志，不在锁内执行 ───────
        switch (cur_page_) {
            case MenuPage::EXPORT_LOG:
                do_export_flag = true;   // ← 锁外执行
                break;

            case MenuPage::SHUTDOWN:
                if (!shutdown_confirm_) {
                    shutdown_confirm_ = true;
                    render_page();
                } else {
                    do_shutdown_flag = true;  // ← 锁外执行
                }
                break;

            default:
                menu_mode_ = MenuMode::NORMAL;
                if (cur_page_ == MenuPage::LOG_BEARING || cur_page_ == MenuPage::LOG_FIRE)
                    log_cache_page_ = MenuPage::PAGE_COUNT;
                render_page();
                break;
        }
    }  // ← 锁在此处释放

    // 锁外执行耗时操作，避免死锁
    if (do_export_flag) {
        do_export();                 // 内部含 sleep_for(2s)
        std::lock_guard<std::mutex> lk(menu_mtx_);
        cur_page_  = MenuPage::STANDBY;
        menu_mode_ = MenuMode::NORMAL;
        render_page();
    }

    if (do_shutdown_flag) {
        // 关机前显示提示，同样不能持锁
        drawOLED("Shutting down", false, "Goodbye~", false);
        std::this_thread::sleep_for(std::chrono::milliseconds(800));
        on_pwr_off();    // on_pwr_off 内部可能加锁，必须在 menu_mtx_ 释放后调用
    }
}

// ── MODE 长按（600ms ≤ duration < 2000ms）─────────────────────────────
// 仅用于 Shutdown 页的二次保留（防止误触关机）
// 其他页面长按不做特殊响应（超长按2s才进EDIT）
void ExtendedFeaturesFramework::on_key_mode_long() {
    std::lock_guard<std::mutex> lk(menu_mtx_);
    // 此函数现在不处理进入EDIT（已移到超长按），保留空实现
    // 只做日志记录
    std::cout << "[Menu] MODE long press (<2s), no action" << std::endl;
}

// ── MODE 超长按（≥ 2000ms）：进入 / 退出 EDIT 模式 ───────────────────
void ExtendedFeaturesFramework::on_key_mode_very_long() {
    std::lock_guard<std::mutex> lk(menu_mtx_);

    if (menu_mode_ == MenuMode::EDIT) {
        menu_mode_ = MenuMode::NORMAL;
        std::cout << "[Menu] 退出EDIT  conf=" << conf_threshold_
                  << "  delay=" << alarm_delay_ << "s" << std::endl;
    } else {
        menu_mode_      = MenuMode::EDIT;
        settings_item_  = SettingsItem::CONF_THRESHOLD;
        cursor_visible_ = true;
        last_blink_ms_  = mono_ms();
        std::cout << "[Menu] 进入EDIT设置模式" << std::endl;
    }
    render_page();
}

// ── LEFT 键 ──────────────────────────────────────────────────────────
void ExtendedFeaturesFramework::on_key_left() {
    std::lock_guard<std::mutex> lk(menu_mtx_);

    // EDIT 模式：减小当前设置值
    if (menu_mode_ == MenuMode::EDIT) {
        switch (settings_item_) {
            case SettingsItem::CONF_THRESHOLD:
                conf_threshold_ = std::max(CONF_MIN, conf_threshold_ - CONF_STEP);
                conf_threshold_ = std::round(conf_threshold_ / CONF_STEP) * CONF_STEP;
                break;
            case SettingsItem::ALARM_DELAY:
                alarm_delay_ = std::max(DELAY_MIN, alarm_delay_ - DELAY_STEP);
                break;
            default: break;
        }
        render_page();
        return;
    }

    // VIEW 模式
    if (menu_mode_ == MenuMode::VIEW) {
        switch (cur_page_) {
            // Log 页：向前翻记录（更旧），到头后循环到最新
            case MenuPage::LOG_BEARING:
            case MenuPage::LOG_FIRE: {
                int total = static_cast<int>(log_cache_.size());
                if (total > 0) {
                    log_idx_ = (log_idx_ - 1 + total) % total;
                }
                break;
            }
            // Shutdown：取消确认，退出 VIEW
            case MenuPage::SHUTDOWN:
                shutdown_confirm_ = false;
                menu_mode_ = MenuMode::NORMAL;
                break;
            // Export / 其他 VIEW 页：退出 VIEW
            default:
                menu_mode_ = MenuMode::NORMAL;
                break;
        }
        render_page();
        return;
    }

    // NORMAL 模式：切换到上一页
    page_prev();
    render_page();
}

// ── RIGHT 键 ─────────────────────────────────────────────────────────
void ExtendedFeaturesFramework::on_key_right() {
    std::lock_guard<std::mutex> lk(menu_mtx_);

    // EDIT 模式：增大当前设置值
    if (menu_mode_ == MenuMode::EDIT) {
        switch (settings_item_) {
            case SettingsItem::CONF_THRESHOLD:
                conf_threshold_ = std::min(CONF_MAX, conf_threshold_ + CONF_STEP);
                conf_threshold_ = std::round(conf_threshold_ / CONF_STEP) * CONF_STEP;
                break;
            case SettingsItem::ALARM_DELAY:
                alarm_delay_ = std::min(DELAY_MAX, alarm_delay_ + DELAY_STEP);
                break;
            default: break;
        }
        render_page();
        return;
    }

    // VIEW 模式
    if (menu_mode_ == MenuMode::VIEW) {
        switch (cur_page_) {
            // Log 页：向后翻记录（更新），到头后循环到最旧
            case MenuPage::LOG_BEARING:
            case MenuPage::LOG_FIRE: {
                int total = static_cast<int>(log_cache_.size());
                if (total > 0) {
                    log_idx_ = (log_idx_ + 1) % total;
                }
                break;
            }
            // Shutdown：取消确认，退出 VIEW
            case MenuPage::SHUTDOWN:
                shutdown_confirm_ = false;
                menu_mode_ = MenuMode::NORMAL;
                break;
            // Export / 其他 VIEW 页：退出 VIEW
            default:
                menu_mode_ = MenuMode::NORMAL;
                break;
        }
        render_page();
        return;
    }

    // NORMAL 模式：切换到下一页
    page_next();
    render_page();
}

// ============================================================================
// pigpio alert 回调 — KEY_MODE 三级判定（短按/长按/超长按）
// ============================================================================

void ExtendedFeaturesFramework::cb_key_mode(int, int level, uint32_t, void* ud) {
    auto* s = static_cast<ExtendedFeaturesFramework*>(ud);
    uint32_t now = mono_ms();

    if (level == 0) {
        // 下降沿 = 按下：防抖后记录时刻
        if (now - s->key_mode_last_ms_.load() < DEBOUNCE_MS) return;
        s->key_mode_press_ms_.store(now);
    } else {
        // 上升沿 = 松开：计算持续时长，三级判定
        uint32_t press_ts = s->key_mode_press_ms_.load();
        if (press_ts == 0) return;
        uint32_t duration = now - press_ts;
        s->key_mode_press_ms_.store(0);

        if (now - s->key_mode_last_ms_.load() < DEBOUNCE_MS) return;
        s->key_mode_last_ms_.store(now);

        if (duration >= LONG_PRESS_EDIT) {
            // ≥ 2000ms：超长按 → 进入/退出 EDIT 模式
            s->on_key_mode_very_long();
        } else if (duration >= LONG_PRESS_MS) {
            // 600ms ≤ duration < 2000ms：长按（保留但不做特殊动作）
            s->on_key_mode_long();
        } else {
            // < 600ms：短按
            s->on_key_mode_short();
        }
    }
}

void ExtendedFeaturesFramework::cb_key_left(int, int level, uint32_t, void* ud) {
    if (level != 0) return;
    auto* s = static_cast<ExtendedFeaturesFramework*>(ud);
    uint32_t now = mono_ms();
    if (now - s->key_left_last_ms_.load() < DEBOUNCE_MS) return;
    s->key_left_last_ms_.store(now);
    s->on_key_left();
}

void ExtendedFeaturesFramework::cb_key_right(int, int level, uint32_t, void* ud) {
    if (level != 0) return;
    auto* s = static_cast<ExtendedFeaturesFramework*>(ud);
    uint32_t now = mono_ms();
    if (now - s->key_right_last_ms_.load() < DEBOUNCE_MS) return;
    s->key_right_last_ms_.store(now);
    s->on_key_right();
}

// ============================================================================
// 原有存根接口
// ============================================================================

ErrorCode ExtendedFeaturesFramework::check_for_updates()     { return ErrorCode::SUCCESS; }
ErrorCode ExtendedFeaturesFramework::perform_update()        { return ErrorCode::SUCCESS; }
ErrorCode ExtendedFeaturesFramework::switch_to_bootloader()  { return ErrorCode::SUCCESS; }
ErrorCode ExtendedFeaturesFramework::switch_to_application() { return ErrorCode::SUCCESS; }
ErrorCode ExtendedFeaturesFramework::verify_checksum()       { return ErrorCode::SUCCESS; }
ErrorCode ExtendedFeaturesFramework::send_sms_alert(const std::string& m, const std::vector<std::string>&)
    { std::cout << "[EXT] SMS: " << m << std::endl; return ErrorCode::SUCCESS; }
ErrorCode ExtendedFeaturesFramework::send_email_alert(const std::string& s, const std::string&)
    { std::cout << "[EXT] Email: " << s << std::endl; return ErrorCode::SUCCESS; }
ErrorCode ExtendedFeaturesFramework::connect_to_server(const std::string& u)
    { std::cout << "[EXT] Connect: " << u << std::endl; return ErrorCode::SUCCESS; }
ErrorCode ExtendedFeaturesFramework::send_diagnostic_data(const SystemStatus&)
    { return ErrorCode::SUCCESS; }
ErrorCode ExtendedFeaturesFramework::auto_calibrate()        { return ErrorCode::SUCCESS; }
ErrorCode ExtendedFeaturesFramework::set_power_mode(int)     { return ErrorCode::SUCCESS; }
float     ExtendedFeaturesFramework::get_battery_level()     { return 100.0f; }

} // namespace MultiProject
