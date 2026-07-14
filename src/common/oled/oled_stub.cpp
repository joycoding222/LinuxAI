#include "oled.h"

// RK3588/通用 Linux 基础框架暂不绑定具体 OLED、I2C 总线和 GPIO 编号。
// 保留同一组接口，使上层菜单与业务代码无需因平台不同而改动。

extern "C" bool initOLED(void) {
    return false;
}

extern "C" void drawOLED(const char*, bool, const char*, bool) {}

extern "C" void drawOLED3(const char*, bool,
                           const char*, bool,
                           const char*, bool) {}

extern "C" void drawOLED4(const char*, bool,
                           const char*, bool,
                           const char*, bool,
                           const char*, bool) {}
