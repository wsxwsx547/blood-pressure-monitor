/**
 * @file    display.c
 * @brief   OLED SSD1306 I2C 显示驱动实现
 * @note    使用 I2C1 (PB6=SCL, PB7=SDA) 驱动 128x64 OLED
 */

#include "display.h"
#include "config.h"
#include "stm32f10x_conf.h"
#include <string.h>

/* 显示缓冲区 */
static uint8_t s_display_buf[DISPLAY_BUF_SIZE];

/* 6x8 像素 ASCII 字体表 (仅包含常用字符, 节省 Flash) */
/* 每个字符 6 字节, 每字节表示一列 (低位在上) */
static const uint8_t font_6x8[][6] = {
    /* 空格 32 */ {0x00, 0x00, 0x00, 0x00, 0x00, 0x00},
    /* !  33 */ {0x00, 0x00, 0x5F, 0x00, 0x00, 0x00},
    /* "  34 */ {0x00, 0x07, 0x00, 0x07, 0x00, 0x00},
    /* #  35 */ {0x14, 0x7F, 0x14, 0x7F, 0x14, 0x00},
    /* $  36 */ {0x24, 0x2A, 0x7F, 0x2A, 0x12, 0x00},
    /* %  37 */ {0x23, 0x13, 0x08, 0x64, 0x62, 0x00},
    /* &  38 */ {0x36, 0x49, 0x55, 0x22, 0x50, 0x00},
    /* '  39 */ {0x00, 0x05, 0x03, 0x00, 0x00, 0x00},
    /* (  40 */ {0x00, 0x1C, 0x22, 0x41, 0x00, 0x00},
    /* )  41 */ {0x00, 0x41, 0x22, 0x1C, 0x00, 0x00},
    /* *  42 */ {0x14, 0x08, 0x3E, 0x08, 0x14, 0x00},
    /* +  43 */ {0x08, 0x08, 0x3E, 0x08, 0x08, 0x00},
    /* ,  44 */ {0x00, 0x50, 0x30, 0x00, 0x00, 0x00},
    /* -  45 */ {0x08, 0x08, 0x08, 0x08, 0x08, 0x00},
    /* .  46 */ {0x00, 0x60, 0x60, 0x00, 0x00, 0x00},
    /* /  47 */ {0x20, 0x10, 0x08, 0x04, 0x02, 0x00},
    /* 0  48 */ {0x3E, 0x51, 0x49, 0x45, 0x3E, 0x00},
    /* 1  49 */ {0x00, 0x42, 0x7F, 0x40, 0x00, 0x00},
    /* 2  50 */ {0x42, 0x61, 0x51, 0x49, 0x46, 0x00},
    /* 3  51 */ {0x21, 0x41, 0x45, 0x4B, 0x31, 0x00},
    /* 4  52 */ {0x18, 0x14, 0x12, 0x7F, 0x10, 0x00},
    /* 5  53 */ {0x27, 0x45, 0x45, 0x45, 0x39, 0x00},
    /* 6  54 */ {0x3C, 0x4A, 0x49, 0x49, 0x30, 0x00},
    /* 7  55 */ {0x01, 0x71, 0x09, 0x05, 0x03, 0x00},
    /* 8  56 */ {0x36, 0x49, 0x49, 0x49, 0x36, 0x00},
    /* 9  57 */ {0x06, 0x49, 0x49, 0x29, 0x1E, 0x00},
    /* :  58 */ {0x00, 0x36, 0x36, 0x00, 0x00, 0x00},
    /* ;  59 */ {0x00, 0x56, 0x36, 0x00, 0x00, 0x00},
    /* <  60 */ {0x08, 0x14, 0x22, 0x41, 0x00, 0x00},
    /* =  61 */ {0x14, 0x14, 0x14, 0x14, 0x14, 0x00},
    /* >  62 */ {0x00, 0x41, 0x22, 0x14, 0x08, 0x00},
    /* ?  63 */ {0x02, 0x01, 0x51, 0x09, 0x06, 0x00},
    /* A  65 */ {0x7E, 0x11, 0x11, 0x11, 0x7E, 0x00},
    /* B  66 */ {0x7F, 0x49, 0x49, 0x49, 0x36, 0x00},
    /* C  67 */ {0x3E, 0x41, 0x41, 0x41, 0x22, 0x00},
    /* D  68 */ {0x7F, 0x41, 0x41, 0x22, 0x1C, 0x00},
    /* E  69 */ {0x7F, 0x49, 0x49, 0x49, 0x41, 0x00},
    /* F  70 */ {0x7F, 0x09, 0x09, 0x09, 0x01, 0x00},
    /* G  71 */ {0x3E, 0x41, 0x49, 0x49, 0x7A, 0x00},
    /* H  72 */ {0x7F, 0x08, 0x08, 0x08, 0x7F, 0x00},
    /* I  73 */ {0x00, 0x41, 0x7F, 0x41, 0x00, 0x00},
    /* J  74 */ {0x20, 0x40, 0x41, 0x3F, 0x01, 0x00},
    /* K  75 */ {0x7F, 0x08, 0x14, 0x22, 0x41, 0x00},
    /* L  76 */ {0x7F, 0x40, 0x40, 0x40, 0x40, 0x00},
    /* M  77 */ {0x7F, 0x02, 0x0C, 0x02, 0x7F, 0x00},
    /* N  78 */ {0x7F, 0x04, 0x08, 0x10, 0x7F, 0x00},
    /* O  79 */ {0x3E, 0x41, 0x41, 0x41, 0x3E, 0x00},
    /* P  80 */ {0x7F, 0x09, 0x09, 0x09, 0x06, 0x00},
    /* Q  81 */ {0x3E, 0x41, 0x51, 0x21, 0x5E, 0x00},
    /* R  82 */ {0x7F, 0x09, 0x19, 0x29, 0x46, 0x00},
    /* S  83 */ {0x46, 0x49, 0x49, 0x49, 0x31, 0x00},
    /* T  84 */ {0x01, 0x01, 0x7F, 0x01, 0x01, 0x00},
    /* U  85 */ {0x3F, 0x40, 0x40, 0x40, 0x3F, 0x00},
    /* V  86 */ {0x1F, 0x20, 0x40, 0x20, 0x1F, 0x00},
    /* W  87 */ {0x3F, 0x40, 0x38, 0x40, 0x3F, 0x00},
    /* X  88 */ {0x63, 0x14, 0x08, 0x14, 0x63, 0x00},
    /* Y  89 */ {0x07, 0x08, 0x70, 0x08, 0x07, 0x00},
    /* Z  90 */ {0x61, 0x51, 0x49, 0x45, 0x43, 0x00},
    /* a  97 */ {0x20, 0x54, 0x54, 0x54, 0x78, 0x00},
    /* b  98 */ {0x7F, 0x48, 0x44, 0x44, 0x38, 0x00},
    /* c  99 */ {0x38, 0x44, 0x44, 0x44, 0x20, 0x00},
    /* d 100 */ {0x38, 0x44, 0x44, 0x48, 0x7F, 0x00},
    /* e 101 */ {0x38, 0x54, 0x54, 0x54, 0x18, 0x00},
    /* m 109 */ {0x7C, 0x04, 0x18, 0x04, 0x78, 0x00},
    /* p 112 */ {0x7C, 0x14, 0x14, 0x14, 0x08, 0x00},
    /* r 114 */ {0x08, 0x54, 0x54, 0x40, 0x00, 0x00},
    /* u 117 */ {0x3C, 0x40, 0x40, 0x20, 0x7C, 0x00},
};

#define FONT_CHAR_COUNT (sizeof(font_6x8) / sizeof(font_6x8[0]))
#define FONT_FIRST_CHAR 32

/* ============================================================
 *  I2C 底层通信函数
 * ============================================================ */

/**
 * @brief  初始化 I2C1 外设
 *         PB6 = SCL, PB7 = SDA, 400kHz Fast Mode
 */
static void I2C_Init(void)
{
    /* 使能 GPIOB 和 I2C1 时钟 */
    RCC->APB2ENR |= RCC_APB2ENR_IOPB;
    RCC->APB1ENR |= RCC_APB1ENR_I2C1;

    /* 配置 PB6 (SCL) 和 PB7 (SDA) 为复用开漏输出 */
    GPIOB->CRL &= ~(0xFFUL << (I2C_SCL_PIN * 4));
    GPIOB->CRL |=  ((GPIO_CNF_AF_OD << 2) | GPIO_MODE_OUT_50MHZ) << (I2C_SCL_PIN * 4);
    GPIOB->CRL |=  ((GPIO_CNF_AF_OD << 2) | GPIO_MODE_OUT_50MHZ) << (I2C_SDA_PIN * 4);

    /* I2C1 软件复位 */
    I2C1->CR1 = 0x8000;  /* SWRST */
    I2C1->CR1 = 0x0000;

    /* 配置 I2C1 */
    I2C1->CR2  = 36;     /* APB1 时钟频率 = 36MHz */
    I2C1->CCR  = 45;     /* 400kHz: CCR = 36MHz / (400kHz * 3) = 30 (Fast Mode) */
    I2C1->CCR |= 0x8000; /* Fast Mode */
    I2C1->TRISE = 11;    /* 上升时间 */

    /* 使能 I2C1 */
    I2C1->CR1 |= I2C_CR1_PE;
}

/**
 * @brief  I2C 发送起始信号
 */
static uint8_t I2C_Start(void)
{
    uint32_t timeout;

    /* 等待总线空闲 */
    timeout = 10000;
    while (I2C1->SR2 & I2C_SR2_BUSY) {
        if (--timeout == 0) return 1;
    }

    /* 发送起始信号 */
    I2C1->CR1 |= I2C_CR1_START;

    /* 等待 SB 标志 */
    timeout = 10000;
    while (!(I2C1->SR1 & I2C_SR1_SB)) {
        if (--timeout == 0) return 1;
    }

    return 0;
}

/**
 * @brief  I2C 发送地址字节
 * @param  addr: 7 位从机地址 (左移 1 位 + R/W 位)
 */
static uint8_t I2C_SendAddr(uint8_t addr)
{
    uint32_t timeout;

    I2C1->DR = addr;

    timeout = 10000;
    while (!(I2C1->SR1 & I2C_SR1_ADDR)) {
        if (I2C1->SR1 & 0x0100) {  /* AF 标志 (应答失败) */
            I2C1->SR1 &= ~0x0100;
            return 1;
        }
        if (--timeout == 0) return 1;
    }

    /* 读取 SR2 清除 ADDR 标志 */
    (void)I2C1->SR2;

    return 0;
}

/**
 * @brief  I2C 发送一个数据字节
 */
static uint8_t I2C_SendByte(uint8_t data)
{
    uint32_t timeout;

    /* 等待数据寄存器空 */
    timeout = 10000;
    while (!(I2C1->SR1 & I2C_SR1_TXE)) {
        if (--timeout == 0) return 1;
    }

    I2C1->DR = data;

    /* 等待 BTF (字节传输完成) */
    timeout = 10000;
    while (!(I2C1->SR1 & I2C_SR1_BTF)) {
        if (--timeout == 0) return 1;
    }

    return 0;
}

/**
 * @brief  I2C 发送停止信号
 */
static void I2C_Stop(void)
{
    I2C1->CR1 |= I2C_CR1_STOP;
}

/**
 * @brief  向 SSD1306 发送命令
 */
static void SSD1306_WriteCmd(uint8_t cmd)
{
    I2C_Start();
    I2C_SendAddr(OLED_I2C_ADDR << 1);    /* 写模式 */
    I2C_SendByte(0x00);                   /* Co=0, D/C#=0 (命令) */
    I2C_SendByte(cmd);
    I2C_Stop();
}

/**
 * @brief  向 SSD1306 发送数据
 */
static void SSD1306_WriteData(uint8_t data)
{
    I2C_Start();
    I2C_SendAddr(OLED_I2C_ADDR << 1);
    I2C_SendByte(0x40);                   /* Co=0, D/C#=1 (数据) */
    I2C_SendByte(data);
    I2C_Stop();
}

/* ============================================================
 *  SSD1306 初始化和显示控制
 * ============================================================ */

/**
 * @brief  SSD1306 初始化序列
 */
void Display_Init(void)
{
    /* 初始化 I2C 外设 */
    I2C_Init();

    delay_ms(100);  /* 等待 OLED 上电稳定 */

    /* SSD1306 初始化命令序列 */
    SSD1306_WriteCmd(SSD1306_DISPLAY_OFF);      /* 关闭显示 */
    SSD1306_WriteCmd(0xD5);                      /* 设置显示时钟分频比 */
    SSD1306_WriteCmd(0x80);                      /* 默认值 */
    SSD1306_WriteCmd(SSD1306_SET_MUX_RATIO);     /* 设置多路复用比 */
    SSD1306_WriteCmd(0x3F);                      /* 1/64 duty */
    SSD1306_WriteCmd(SSD1306_SET_OFFSET);        /* 设置显示偏移 */
    SSD1306_WriteCmd(0x00);                      /* 无偏移 */
    SSD1306_WriteCmd(SSD1306_SET_START_LINE);    /* 设置起始行 */
    SSD1306_WriteCmd(SSD1306_CHARGE_PUMP);       /* 设置电荷泵 */
    SSD1306_WriteCmd(0x14);                      /* 启用电荷泵 */
    SSD1306_WriteCmd(SSD1306_SET_MEM_MODE);      /* 设置内存寻址模式 */
    SSD1306_WriteCmd(0x00);                      /* 水平寻址模式 */
    SSD1306_WriteCmd(SSD1306_SEG_REMAP);         /* 段重映射 */
    SSD1306_WriteCmd(SSD1306_COM_SCAN_DEC);      /* COM 扫描方向 */
    SSD1306_WriteCmd(SSD1306_SET_COM_PINS);      /* 设置 COM 引脚 */
    SSD1306_WriteCmd(0x12);
    SSD1306_WriteCmd(SSD1306_SET_CONTRAST);      /* 设置对比度 */
    SSD1306_WriteCmd(0xCF);
    SSD1306_WriteCmd(SSD1306_SET_PRECHARGE);     /* 设置预充电周期 */
    SSD1306_WriteCmd(0xF1);
    SSD1306_WriteCmd(SSD1306_SET_VCOMH);         /* 设置 VCOMH 电压 */
    SSD1306_WriteCmd(0x40);
    SSD1306_WriteCmd(SSD1306_DISPLAY_ALL_ON);    /* 恢复正常显示 */
    SSD1306_WriteCmd(SSD1306_DISPLAY_NORMAL);    /* 正常显示 (非反色) */
    SSD1306_WriteCmd(SSD1306_DISPLAY_ON);        /* 开启显示 */

    /* 清除显示 */
    Display_Clear();
    Display_Update();
}

/**
 * @brief  清除显示缓冲区 (全黑)
 */
void Display_Clear(void)
{
    memset(s_display_buf, 0x00, DISPLAY_BUF_SIZE);
}

/**
 * @brief  将缓冲区内容刷新到 OLED 屏幕
 */
void Display_Update(void)
{
    uint16_t i;

    /* 设置列地址范围 */
    SSD1306_WriteCmd(SSD1306_SET_COL_ADDR);
    SSD1306_WriteCmd(0);              /* 起始列 */
    SSD1306_WriteCmd(OLED_WIDTH - 1); /* 结束列 */

    /* 设置页地址范围 */
    SSD1306_WriteCmd(SSD1306_SET_PAGE_ADDR);
    SSD1306_WriteCmd(0);              /* 起始页 */
    SSD1306_WriteCmd(OLED_PAGES - 1); /* 结束页 */

    /* 发送全部缓冲区数据 */
    for (i = 0; i < DISPLAY_BUF_SIZE; i++) {
        SSD1306_WriteData(s_display_buf[i]);
    }
}

/**
 * @brief  设置单个像素
 */
void Display_SetPixel(uint8_t x, uint8_t y, uint8_t on)
{
    uint16_t index;
    uint8_t  bit;

    if (x >= OLED_WIDTH || y >= OLED_HEIGHT) return;

    index = x + (y / 8) * OLED_WIDTH;
    bit = y % 8;

    if (on) {
        s_display_buf[index] |= (1 << bit);
    } else {
        s_display_buf[index] &= ~(1 << bit);
    }
}

/**
 * @brief  绘制单个字符 (6x8 像素字体)
 */
void Display_DrawChar(uint8_t x, uint8_t y, char c)
{
    uint8_t i;
    uint8_t col_data;
    int16_t font_idx;

    font_idx = (int16_t)c - FONT_FIRST_CHAR;

    /* 检查字符是否在字体表中 */
    if (font_idx < 0 || font_idx >= (int16_t)FONT_CHAR_COUNT) {
        font_idx = 0;  /* 未知字符显示为空格 */
    }

    for (i = 0; i < 6; i++) {
        col_data = font_6x8[font_idx][i];
        if ((x + i) < OLED_WIDTH) {
            uint8_t bit;
            for (bit = 0; bit < 8; bit++) {
                if (col_data & (1 << bit)) {
                    Display_SetPixel(x + i, y + bit, 1);
                }
            }
        }
    }
}

/**
 * @brief  绘制字符串
 */
void Display_DrawString(uint8_t x, uint8_t y, const char *str)
{
    if (str == (void *)0) return;

    while (*str && x < OLED_WIDTH) {
        Display_DrawChar(x, y, *str);
        x += 6;  /* 字符宽度 6 像素 */
        str++;
    }
}

/**
 * @brief  绘制水平线
 */
void Display_DrawHLine(uint8_t x, uint8_t y, uint8_t width)
{
    uint8_t i;
    for (i = 0; i < width && (x + i) < OLED_WIDTH; i++) {
        Display_SetPixel(x + i, y, 1);
    }
}

/**
 * @brief  将整数转换为字符串 (简易 itoa)
 */
static void IntToStr(int value, char *buf, uint8_t max_len)
{
    uint8_t i = 0;
    uint8_t neg = 0;
    char temp[12];
    uint8_t ti = 0;

    if (value < 0) {
        neg = 1;
        value = -value;
    }

    do {
        temp[ti++] = '0' + (char)(value % 10);
        value /= 10;
    } while (value > 0 && ti < 10);

    if (neg && i < max_len - 1) {
        buf[i++] = '-';
    }

    while (ti > 0 && i < max_len - 1) {
        buf[i++] = temp[--ti];
    }
    buf[i] = '\0';
}

/**
 * @brief  显示血压测量结果
 *
 * 显示布局:
 * ┌────────────────────────┐
 * │  Blood Pressure  mmHg  │  (y=0)
 * │                        │
 * │  SYS: 120              │  (y=16)
 * │  DIA:  80              │  (y=24)
 * │  PUL:  72 bpm          │  (y=32)
 * │                        │
 * │  MAP:  93 mmHg         │  (y=48)
 * └────────────────────────┘
 */
void Display_ShowBPResult(const BPResult_t *result)
{
    char buf[16];

    if (result == (void *)0) return;

    Display_Clear();

    /* 标题行 */
    Display_DrawString(2, 0, "Blood Pressure");

    /* 分隔线 */
    Display_DrawHLine(0, 10, 128);

    if (result->valid) {
        /* 收缩压 */
        Display_DrawString(2, 16, "SYS:");
        IntToStr((int)result->systolic, buf, sizeof(buf));
        Display_DrawString(38, 16, buf);
        Display_DrawString(80, 16, "mmHg");

        /* 舒张压 */
        Display_DrawString(2, 28, "DIA:");
        IntToStr((int)result->diastolic, buf, sizeof(buf));
        Display_DrawString(38, 28, buf);
        Display_DrawString(80, 28, "mmHg");

        /* 脉率 */
        Display_DrawString(2, 40, "PUL:");
        IntToStr((int)result->pulse_rate, buf, sizeof(buf));
        Display_DrawString(38, 40, buf);
        Display_DrawString(80, 40, "bpm");

        /* MAP */
        Display_DrawHLine(0, 50, 128);
        Display_DrawString(2, 54, "MAP:");
        IntToStr((int)result->map, buf, sizeof(buf));
        Display_DrawString(38, 54, buf);
    } else {
        Display_DrawString(10, 24, "Measurement");
        Display_DrawString(22, 36, "Failed!");
    }

    Display_Update();
}

/**
 * @brief  显示测量状态
 */
void Display_ShowStatus(const char *status, float pressure)
{
    char buf[16];

    Display_Clear();

    Display_DrawString(2, 0, "Measuring...");
    Display_DrawHLine(0, 10, 128);

    if (status != (void *)0) {
        Display_DrawString(2, 20, status);
    }

    /* 显示当前压力值 */
    IntToStr((int)pressure, buf, sizeof(buf));
    Display_DrawString(2, 40, "P:");
    Display_DrawString(20, 40, buf);
    Display_DrawString(62, 40, "mmHg");

    Display_Update();
}

/**
 * @brief  绘制简易波形
 */
void Display_DrawWaveform(const float *data, uint16_t length,
                          uint8_t x_offset, uint8_t y_offset)
{
    uint16_t i;
    float min_val, max_val, range;
    uint8_t y_pixel;
    uint8_t height = 30;  /* 波形区域高度 */

    if (data == (void *)0 || length == 0) return;

    /* 找数据范围 */
    min_val = data[0];
    max_val = data[0];
    for (i = 1; i < length; i++) {
        if (data[i] < min_val) min_val = data[i];
        if (data[i] > max_val) max_val = data[i];
    }
    range = max_val - min_val;
    if (range < 0.001f) range = 1.0f;

    /* 绘制波形 (降采样到 128 像素宽) */
    for (i = 0; i < OLED_WIDTH - x_offset; i++) {
        uint16_t data_idx = (uint16_t)((float)i * (float)length /
                                        (float)(OLED_WIDTH - x_offset));
        if (data_idx >= length) data_idx = length - 1;

        /* 映射到像素 Y 坐标 */
        y_pixel = y_offset + height -
            (uint8_t)((data[data_idx] - min_val) / range * (float)height);

        if (y_pixel < OLED_HEIGHT) {
            Display_SetPixel(x_offset + i, y_pixel, 1);
        }
    }
}

/**
 * @brief  显示错误信息
 */
void Display_ShowError(uint8_t error_code)
{
    char buf[8];

    Display_Clear();
    Display_DrawString(30, 0, "ERROR");
    Display_DrawHLine(0, 10, 128);

    Display_DrawString(10, 24, "Error Code:");
    IntToStr((int)error_code, buf, sizeof(buf));
    Display_DrawString(80, 24, buf);

    Display_DrawString(2, 48, "Check sensor!");

    Display_Update();
}

/**
 * @brief  显示开机画面
 */
void Display_ShowSplash(void)
{
    Display_Clear();

    Display_DrawString(16, 0, "BP Monitor");
    Display_DrawHLine(0, 10, 128);
    Display_DrawString(4, 20, "Medical Grade");
    Display_DrawString(4, 36, "Press to Start");
    Display_DrawString(20, 52, "v1.0");

    Display_Update();
}
