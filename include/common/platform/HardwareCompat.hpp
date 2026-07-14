#pragma once

// 通用 Linux/RK3588 第一阶段的编译兼容层。
//
// 这些函数只用于让树莓派硬件代码通过编译，不模拟真实 GPIO。未定义
// MULTIPROJECT_ENABLE_RPI_IO 时，上层必须关闭 AD4134、OLED、PWM、继电器
// 和按键功能。后续 RK3588 GPIO 应以独立后端接入。

#include <cstdint>

inline constexpr int INPUT = 0;
inline constexpr int OUTPUT = 1;
inline constexpr int LOW = 0;
inline constexpr int HIGH = 1;

inline constexpr unsigned PI_INPUT = 0;
inline constexpr unsigned PI_OUTPUT = 1;
inline constexpr unsigned PI_PUD_UP = 2;

using GpioAlertFuncEx = void (*)(int gpio, int level, std::uint32_t tick, void* userdata);

inline int wiringPiSetupGpio() { return -1; }
inline void pinMode(int, int) {}
inline int digitalRead(int) { return LOW; }
inline void digitalWrite(int, int) {}
inline void delay(unsigned int) {}
inline void delayMicroseconds(unsigned int) {}

inline int gpioInitialise() { return -1; }
inline void gpioTerminate() {}
inline int gpioSetMode(unsigned int, unsigned int) { return -1; }
inline int gpioSetPullUpDown(unsigned int, unsigned int) { return -1; }
inline int gpioWrite(unsigned int, unsigned int) { return -1; }
inline int gpioHardwarePWM(unsigned int, unsigned int, unsigned int) { return -1; }
inline int gpioSetAlertFuncEx(unsigned int, GpioAlertFuncEx, void*) { return -1; }
