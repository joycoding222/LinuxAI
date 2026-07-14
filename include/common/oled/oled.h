/**
  ******************************************************************************
  * @file    oled.h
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
#ifndef OLED_H
#define OLED_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>

/* ─────────────────────────────────────────────────────────────────────────
 * OLED 驱动接口  (SSD1306/SSD1309 128×64, I2C 0x3C)
 *
 * 三行模式（drawOLED / drawOLED3）：字体 9x18B / wqy16（高16px）
 *   Row1 baseline y = 14    ≈ 14字符/行（英文9px宽）
 *   Row2 baseline y = 34
 *   Row3 baseline y = 54
 *
 * 四行模式（drawOLED4）：字体 6x13 / wqy16（英文高13px，中文高16px）
 *   Row1 baseline y = 12    ≈ 21字符/行（英文6px宽）
 *   Row2 baseline y = 26
 *   Row3 baseline y = 40
 *   Row4 baseline y = 55
 *   注：中文行高16px，四行中若有中文行需确保内容 ≤ 8个汉字
 * ─────────────────────────────────────────────────────────────────────── */

/** 初始化 OLED（推送全黑帧消除上电雪花），返回 true 表示成功 */
bool initOLED(void);

/**
 * 双行显示（保留向后兼容）
 * @param line1/line2   UTF-8 文本，传 NULL 或 "" 跳过该行
 * @param chinese1/2    true=wqy16 中文字体，false=9x18B 英文字体
 */
void drawOLED(const char* line1, bool chinese1,
              const char* line2, bool chinese2);

/**
 * 三行显示
 * @param line1/2/3     UTF-8 文本，传 NULL 或 "" 跳过该行
 * @param chinese1/2/3  true=wqy16 中文字体，false=9x18B 英文字体
 */
void drawOLED3(const char* line1, bool chinese1,
               const char* line2, bool chinese2,
               const char* line3, bool chinese3);

/**
 * 四行显示（解决菜单内容被截断问题）
 * 英文行使用 6x13 小字体（约21字符/行），中文行使用 wqy16（约8汉字/行）
 * @param line1/2/3/4     UTF-8 文本，传 NULL 或 "" 跳过该行
 * @param chinese1/2/3/4  true=wqy16 中文字体，false=6x13 英文字体
 */
void drawOLED4(const char* line1, bool chinese1,
               const char* line2, bool chinese2,
               const char* line3, bool chinese3,
               const char* line4, bool chinese4);

#ifdef __cplusplus
}
#endif

#endif /* OLED_H */




