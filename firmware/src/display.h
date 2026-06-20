/**
 * @file    display.h
 * @brief   OLED SSD1306 I2C 显示驱动接口
 */

#ifndef __DISPLAY_H
#define __DISPLAY_H

#include <stdint.h>
#include "bp_algorithm.h"

/* SSD1306 命令定义 */
#define SSD1306_DISPLAY_OFF       0xAE
#define SSD1306_DISPLAY_ON        0xAF
#define SSD1306_SET_CONTRAST      0x81
#define SSD1306_DISPLAY_NORMAL    0xA6
#define SSD1306_DISPLAY_INVERT    0xA7
#define SSD1306_SET_MUX_RATIO     0xA8
#define SSD1306_SET_OFFSET        0xD3
#define SSD1306_SET_START_LINE    0x40
#define SSD1306_CHARGE_PUMP       0x8D
#define SSD1306_SET_MEM_MODE      0x20
#define SSD1306_SEG_REMAP         0xA1
#define SSD1306_COM_SCAN_DEC      0xC8
#define SSD1306_SET_COM_PINS      0xDA
#define SSD1306_SET_PRECHARGE     0xD9
#define SSD1306_SET_VCOMH         0xDB
#define SSD1306_DISPLAY_ALL_ON    0xA4
#define SSD1306_SET_COL_ADDR      0x21
#define SSD1306_SET_PAGE_ADDR     0x22

/* 显示缓冲区大小 */
#define DISPLAY_BUF_SIZE          (OLED_WIDTH * OLED_HEIGHT / 8)

/**
 * @brief  初始化 I2C 外设和 OLED 显示屏
 */
void Display_Init(void);

/**
 * @brief  清除显示缓冲区并刷新
 */
void Display_Clear(void);

/**
 * @brief  将缓冲区内容刷新到屏幕
 */
void Display_Update(void);

/**
 * @brief  设置缓冲区中某个像素点
 * @param  x: X 坐标 (0-127)
 * @param  y: Y 坐标 (0-63)
 * @param  on: 1=点亮, 0=熄灭
 */
void Display_SetPixel(uint8_t x, uint8_t y, uint8_t on);

/**
 * @brief  在指定位置绘制字符 (6x8 字体)
 * @param  x: X 起始位置
 * @param  y: Y 起始位置
 * @param  c: ASCII 字符
 */
void Display_DrawChar(uint8_t x, uint8_t y, char c);

/**
 * @brief  在指定位置绘制字符串
 * @param  x: X 起始位置
 * @param  y: Y 起始位置
 * @param  str: 字符串指针
 */
void Display_DrawString(uint8_t x, uint8_t y, const char *str);

/**
 * @brief  绘制水平线
 * @param  x: X 起始位置
 * @param  y: Y 位置
 * @param  width: 线宽
 */
void Display_DrawHLine(uint8_t x, uint8_t y, uint8_t width);

/**
 * @brief  绘制血压测量结果
 * @param  result: 血压结果结构体
 */
void Display_ShowBPResult(const BPResult_t *result);

/**
 * @brief  显示测量状态信息
 * @param  status: 状态字符串
 * @param  pressure: 当前压力值 (mmHg)
 */
void Display_ShowStatus(const char *status, float pressure);

/**
 * @brief  显示脉搏波形 (简易版)
 * @param  data: 波形数据数组
 * @param  length: 数据长度
 * @param  x_offset: X 偏移
 * @param  y_offset: Y 偏移
 */
void Display_DrawWaveform(const float *data, uint16_t length,
                          uint8_t x_offset, uint8_t y_offset);

/**
 * @brief  显示错误信息
 * @param  error_code: 错误码
 */
void Display_ShowError(uint8_t error_code);

/**
 * @brief  显示开机画面
 */
void Display_ShowSplash(void);

#endif /* __DISPLAY_H */
