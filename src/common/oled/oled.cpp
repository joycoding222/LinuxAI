/**
  ******************************************************************************
  * @file    oled.cpp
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
#include "../../../include/common/oled/oled.h"
#include <wiringPi.h>
#include <cstring>

extern "C" {
#include "u8g2.h"
#include "u8x8.h"
#include "linux-i2c.h"
}

// ── 全局 u8g2 实例 ─────────────────────────────────────────────
static u8g2_t u8g2;

// ── 三行基线坐标（字体 16px，屏幕 64px，间距 20px）───────────
static const int ROW_Y[3] = { 14, 34, 54 };

// ── 四行基线坐标（英文 6x13 字体，高13px，间距14px）──────────
// Row1: y=12  Row2: y=26  Row3: y=40  Row4: y=55
// 行顶边: 12-13=-1(~0), 26-13=13, 40-13=27, 55-13=42 → 均在64px内
static const int ROW4_Y[4] = { 12, 26, 40, 55 };

// ── 内部：三行模式画一行文本（9x18B / wqy16）─────────────────
static void draw_line(int y, const char* text, bool chinese) {
    if (!text || text[0] == '\0') return;
    u8g2_SetFont(&u8g2, chinese ? u8g2_font_wqy16_t_gb2312
                                : u8g2_font_9x18B_tf);
    u8g2_DrawUTF8(&u8g2, 0, y, text);
}

// ── 内部：四行模式画一行文本（6x13 / wqy16）─────────────────
static void draw_line_small(int y, const char* text, bool chinese) {
    if (!text || text[0] == '\0') return;
    // 中文行：wqy16（16px高，汉字宽16px，约8字/行）
    // 英文行：6x13（13px高，每字符6px宽，约21字/行）
    u8g2_SetFont(&u8g2, chinese ? u8g2_font_wqy16_t_gb2312
                                : u8g2_font_6x13_tf);
    u8g2_DrawUTF8(&u8g2, 0, y, text);
}

// ── 公共接口实现 ───────────────────────────────────────────────

bool initOLED(void) {
    u8g2_Setup_ssd1306_i2c_128x64_noname_f(
        &u8g2, U8G2_R0,
        u8x8_byte_linux_i2c,
        u8x8_linux_i2c_delay);

    // 7-bit 0x3C → 8-bit 0x78
    u8x8_SetI2CAddress(&u8g2.u8x8, 0x78);
    u8g2_InitDisplay(&u8g2);
    u8g2_SetPowerSave(&u8g2, 0);   // 开启显示

    // 关键：推送全黑帧，消除硬件 GRAM 随机值（雪花/白屏）
    u8g2_ClearBuffer(&u8g2);
    u8g2_SendBuffer(&u8g2);
    return true;
}

// ── 两行显示（向后兼容） ───────────────────────────────────────
void drawOLED(const char* line1, bool chinese1,
              const char* line2, bool chinese2) {
    u8g2_ClearBuffer(&u8g2);
    draw_line(ROW_Y[0], line1, chinese1);
    draw_line(ROW_Y[1], line2, chinese2);
    u8g2_SendBuffer(&u8g2);
}

// ── 三行显示 ──────────────────────────────────────────────────
void drawOLED3(const char* line1, bool chinese1,
               const char* line2, bool chinese2,
               const char* line3, bool chinese3) {
    u8g2_ClearBuffer(&u8g2);
    draw_line(ROW_Y[0], line1, chinese1);
    draw_line(ROW_Y[1], line2, chinese2);
    draw_line(ROW_Y[2], line3, chinese3);
    u8g2_SendBuffer(&u8g2);
}

// ── 四行显示（v3 新增）────────────────────────────────────────
// 英文行：u8g2_font_6x13_tf（约21字符/行，高13px）
// 中文行：u8g2_font_wqy16_t_gb2312（约8汉字/行，高16px）
void drawOLED4(const char* line1, bool chinese1,
               const char* line2, bool chinese2,
               const char* line3, bool chinese3,
               const char* line4, bool chinese4) {
    u8g2_ClearBuffer(&u8g2);
    draw_line_small(ROW4_Y[0], line1, chinese1);
    draw_line_small(ROW4_Y[1], line2, chinese2);
    draw_line_small(ROW4_Y[2], line3, chinese3);
    draw_line_small(ROW4_Y[3], line4, chinese4);
    u8g2_SendBuffer(&u8g2);
}

