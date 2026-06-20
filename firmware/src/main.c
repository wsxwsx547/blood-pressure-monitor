/**
 * @file    main.c
 * @brief   医用血压自测系统 - 主程序
 * @note    基于 STM32F103C8T6, 使用寄存器直接操作
 *
 * 系统主流程:
 * 1. 系统初始化 (时钟、GPIO、外设)
 * 2. 显示开机画面, 等待用户按键
 * 3. 开始测量: 充气 → 恒压 → 放气采样
 * 4. 信号处理: 滤波 → 峰值检测 → 包络分析
 * 5. 显示结果并通过 UART 上传
 * 6. 等待下次测量
 */

#include "stm32f10x_conf.h"
#include "config.h"
#include "sensor.h"
#include "signal_filter.h"
#include "bp_algorithm.h"
#include "display.h"

/* ============================================================
 *  全局变量
 * ============================================================ */
static volatile SystemState_t g_state = STATE_IDLE;
static volatile uint8_t g_timer_flag = 0;   /* 定时器中断标志 */
static volatile uint32_t g_tick_ms = 0;     /* 系统毫秒计数器 */

/* 测量数据缓冲区 */
static MeasurementBuffer_t g_meas_buf;

/* 血压计算结果 */
static BPResult_t g_bp_result;

/* ============================================================
 *  系统时钟配置 (System Clock = 72MHz from 8MHz HSE)
 * ============================================================ */

/**
 * @brief  配置系统时钟到 72MHz
 *         HSE 8MHz -> PLL x9 -> SYSCLK 72MHz
 *         AHB = 72MHz, APB1 = 36MHz, APB2 = 72MHz
 */
static void SystemClock_Config(void)
{
    /* 使能 HSE (外部高速晶振 8MHz) */
    RCC->CR |= RCC_CR_HSEON;

    /* 等待 HSE 就绪 */
    while (!(RCC->CR & RCC_CR_HSERDY)) {
        /* 等待... */
    }

    /* 配置 Flash 等待周期: 72MHz 需要 2 个等待周期 */
    FLASH_R->ACR = FLASH_ACR_LATENCY_2 | FLASH_ACR_PRFTBE;

    /* 配置 APB1 预分频器 = /2 (APB1 最高 36MHz) */
    RCC->CFGR |= RCC_CFGR_PPRE1_DIV2;

    /* 配置 PLL: HSE 作为 PLL 输入, 倍频 x9 */
    RCC->CFGR |= RCC_CFGR_PLLSRC;          /* PLL 输入源 = HSE */
    RCC->CFGR &= ~RCC_CFGR_PLLMULL;        /* 清除 PLL 倍频位 */
    RCC->CFGR |= RCC_CFGR_PLLMULL9;        /* PLL x9 */

    /* 使能 PLL */
    RCC->CR |= RCC_CR_PLLON;

    /* 等待 PLL 锁定 */
    while (!(RCC->CR & RCC_CR_PLLRDY)) {
        /* 等待... */
    }

    /* 切换系统时钟到 PLL */
    RCC->CFGR &= ~RCC_CFGR_SW;
    RCC->CFGR |= RCC_CFGR_SW_PLL;

    /* 等待切换完成 */
    while ((RCC->CFGR & RCC_CFGR_SWS) != RCC_CFGR_SWS_PLL) {
        /* 等待... */
    }
}

/* ============================================================
 *  GPIO 初始化
 * ============================================================ */

/**
 * @brief  初始化所有 GPIO 引脚
 */
static void GPIO_Init_All(void)
{
    /* 使能 GPIOA 和 GPIOB 时钟 */
    RCC->APB2ENR |= RCC_APB2ENR_IOPA | RCC_APB2ENR_IOPB | RCC_APB2ENR_AFIO;

    /* ---- GPIOA 配置 ---- */

    /* PA2: 气泵控制 - 推挽输出 50MHz */
    GPIOA->CRL &= ~(0x0FUL << (PUMP_CTRL_PIN * 4));
    GPIOA->CRL |=  ((GPIO_CNF_PP << 2) | GPIO_MODE_OUT_50MHZ) << (PUMP_CTRL_PIN * 4);
    GPIO_PIN_CLR(GPIOA, PUMP_CTRL_PIN);  /* 默认关闭 */

    /* PA3: 气阀控制 - 推挽输出 50MHz */
    GPIOA->CRL &= ~(0x0FUL << (VALVE_CTRL_PIN * 4));
    GPIOA->CRL |=  ((GPIO_CNF_PP << 2) | GPIO_MODE_OUT_50MHZ) << (VALVE_CTRL_PIN * 4);
    GPIO_PIN_CLR(GPIOA, VALVE_CTRL_PIN);  /* 默认关闭 */

    /* PA9: UART TX - 复用推挽输出 */
    GPIOA->CRH &= ~(0x0FUL << ((UART_TX_PIN - 8) * 4));
    GPIOA->CRH |=  ((GPIO_CNF_AF_PP << 2) | GPIO_MODE_OUT_50MHZ) << ((UART_TX_PIN - 8) * 4);

    /* PA10: UART RX - 浮空输入 */
    GPIOA->CRH &= ~(0x0FUL << ((UART_RX_PIN - 8) * 4));
    GPIOA->CRH |=  ((GPIO_CNF_FLOATING << 2) | GPIO_MODE_INPUT) << ((UART_RX_PIN - 8) * 4);

    /* ---- GPIOB 配置 ---- */

    /* PB0: 测量按键 - 上拉输入 */
    GPIOB->CRL &= ~(0x0FUL << (BTN_START_PIN * 4));
    GPIOB->CRL |=  ((GPIO_CNF_INPUT_PU << 2) | GPIO_MODE_INPUT) << (BTN_START_PIN * 4);
    GPIOB->ODR |= (1UL << BTN_START_PIN);  /* 上拉 */

    /* PB1: LED 状态指示灯 - 推挽输出 */
    GPIOB->CRL &= ~(0x0FUL << (LED_STATUS_PIN * 4));
    GPIOB->CRL |=  ((GPIO_CNF_PP << 2) | GPIO_MODE_OUT_2MHZ) << (LED_STATUS_PIN * 4);
    GPIO_PIN_CLR(GPIOB, LED_STATUS_PIN);
}

/* ============================================================
 *  USART1 初始化 (115200 8N1)
 * ============================================================ */

/**
 * @brief  初始化 USART1 用于串口通信
 */
static void USART1_Init(void)
{
    /* 使能 USART1 时钟 */
    RCC->APB2ENR |= RCC_APB2ENR_USART1;

    /* 设置波特率: BRR = PCLK2 / (16 * Baudrate) */
    /* PCLK2 = 72MHz (APB2 不分频) */
    /* BRR = 72000000 / (16 * 115200) = 39.0625 */
    /* 整数部分 = 39, 小数部分 = 0.0625 * 16 = 1 */
    USART1->BRR = (39 << 4) | 1;

    /* 使能 USART1, 发送和接收 */
    USART1->CR1 = USART_CR1_UE | USART_CR1_TE | USART_CR1_RE;
}

/**
 * @brief  通过 USART1 发送一个字符
 */
static void USART1_SendChar(char c)
{
    /* 等待发送寄存器空 */
    while (!(USART1->SR & USART_SR_TXE));
    USART1->DR = (uint8_t)c;
}

/**
 * @brief  通过 USART1 发送字符串
 */
static void USART1_SendString(const char *str)
{
    if (str == (void *)0) return;
    while (*str) {
        USART1_SendChar(*str++);
    }
}

/**
 * @brief  发送整数转字符串
 */
static void USART1_SendInt(int value)
{
    char buf[12];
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

    if (neg) buf[i++] = '-';
    while (ti > 0) buf[i++] = temp[--ti];
    buf[i] = '\0';

    USART1_SendString(buf);
}

/* ============================================================
 *  定时器初始化 (TIM2 - 采样定时)
 * ============================================================ */

/**
 * @brief  初始化 TIM2 用于产生采样中断
 *         采样率 = SAMPLE_RATE_HZ (80Hz)
 *         TIM2 时钟 = 36MHz (APB1 有 x2 倍频 = 72MHz)
 *         ARR = 72MHz / 80Hz - 1 = 899999
 */
static void TIM2_Init(void)
{
    /* 使能 TIM2 时钟 */
    RCC->APB1ENR |= RCC_APB1ENR_TIM2;

    /* 预分频器 = 0 (不分频, 使用 72MHz) */
    TIM2->PSC = 0;

    /* 自动重装载值: 72MHz / 80Hz = 900000 */
    TIM2->ARR = (SYS_CLOCK_FREQ / SAMPLE_RATE_HZ) - 1;

    /* 使能更新中断 */
    TIM2->DIER |= TIM_DIER_UIE;

    /* 使能 TIM2 中断 (NVIC) */
    NVIC_ISER0 |= (1UL << TIM2_IRQn);

    /* 暂不启动计数器 (测量开始时启动) */
}

/**
 * @brief  启动采样定时器
 */
static void TIM2_Start(void)
{
    TIM2->CNT = 0;
    TIM2->CR1 |= TIM_CR1_CEN;
}

/**
 * @brief  停止采样定时器
 */
static void TIM2_Stop(void)
{
    TIM2->CR1 &= ~TIM_CR1_CEN;
}

/* ============================================================
 *  气泵/气阀控制
 * ============================================================ */

/** 开启气泵 */
static void Pump_On(void)  { GPIO_PIN_SET(GPIOA, PUMP_CTRL_PIN); }
/** 关闭气泵 */
static void Pump_Off(void) { GPIO_PIN_CLR(GPIOA, PUMP_CTRL_PIN); }
/** 开启气阀 (放气) */
static void Valve_Open(void)  { GPIO_PIN_SET(GPIOA, VALVE_CTRL_PIN); }
/** 关闭气阀 */
static void Valve_Close(void) { GPIO_PIN_CLR(GPIOA, VALVE_CTRL_PIN); }

/* ============================================================
 *  按键检测 (带消抖)
 * ============================================================ */

/**
 * @brief  检测测量按键是否被按下 (带 20ms 消抖)
 * @return 1: 按下, 0: 未按下
 */
static uint8_t Button_IsPressed(void)
{
    /* 按键低电平有效 (上拉输入) */
    if (GPIO_PIN_READ(GPIOB, BTN_START_PIN) == 0) {
        delay_ms(20);  /* 消抖延时 */
        if (GPIO_PIN_READ(GPIOB, BTN_START_PIN) == 0) {
            /* 等待按键释放 */
            while (GPIO_PIN_READ(GPIOB, BTN_START_PIN) == 0) {
                delay_ms(10);
            }
            return 1;
        }
    }
    return 0;
}

/* ============================================================
 *  测量流程控制
 * ============================================================ */

/**
 * @brief  执行一次完整的血压测量
 *
 * 流程:
 * 1. 充气阶段: 开启气泵, 充到目标压力 (180mmHg)
 * 2. 恒压阶段: 短暂维持, 等待稳定
 * 3. 放气阶段: 缓慢放气, 同步采集压力数据
 * 4. 数据处理: 滤波 + 计算
 */
static void Measurement_Execute(void)
{
    SensorData_t sensor_data;
    float current_pressure;
    uint16_t sample_idx = 0;
    uint32_t timeout_count = 0;

    /* 清空测量缓冲区 */
    g_meas_buf.sample_count = 0;
    g_meas_buf.complete = 0;

    /* ---- 阶段1: 充气 ---- */
    g_state = STATE_INFLATING;
    Display_ShowStatus("Inflating...", 0);
    Valve_Close();
    Pump_On();

    /* 等待充气到目标压力 */
    while (1) {
        Sensor_GetData(&sensor_data);
        current_pressure = sensor_data.pressure_mmhg;

        /* 更新显示 */
        if ((sample_idx % 10) == 0) {
            Display_ShowStatus("Inflating...", current_pressure);
        }

        if (current_pressure >= (float)INFLATION_TARGET) {
            break;
        }

        /* 超时保护 */
        timeout_count++;
        if (timeout_count > MEASUREMENT_TIMEOUT * 100) {
            Pump_Off();
            Valve_Open();
            g_state = STATE_ERROR;
            Display_ShowError(ERR_INFLATION_FAIL);
            return;
        }

        delay_ms(10);
    }

    Pump_Off();  /* 停止充气 */
    delay_ms(500);  /* 等待压力稳定 */

    /* ---- 阶段2: 放气采样 ---- */
    g_state = STATE_MEASURING;
    Display_ShowStatus("Measuring...", current_pressure);

    /* 缓慢开启气阀, 控制放气速率约 3mmHg/s */
    Valve_Open();

    /* 初始化滤波器 */
    Filter_Init();

    /* 采集压力数据直到压力降到很低 */
    sample_idx = 0;
    timeout_count = 0;

    while (sample_idx < 512) {
        /* 读取传感器 */
        Sensor_GetData(&sensor_data);
        current_pressure = sensor_data.pressure_mmhg;

        /* 记录原始压力数据 */
        g_meas_buf.raw_pressure[sample_idx] = current_pressure;
        sample_idx++;

        /* 每 20 个采样更新一次显示 */
        if ((sample_idx % 20) == 0) {
            Display_ShowStatus("Deflating...", current_pressure);
        }

        /* 压力降到足够低, 停止测量 */
        if (current_pressure < 20.0f && sample_idx > 100) {
            break;
        }

        /* 超时保护 */
        timeout_count++;
        if (timeout_count > MEASUREMENT_TIMEOUT * SAMPLE_RATE_HZ) {
            break;
        }

        /* 等待下一个采样周期 (1/80 = 12.5ms) */
        delay_ms(12);
    }

    Valve_Close();  /* 关闭气阀 */
    g_meas_buf.sample_count = sample_idx;
    g_meas_buf.complete = 1;

    /* LED 闪烁提示测量完成 */
    GPIO_PIN_SET(GPIOB, LED_STATUS_PIN);

    /* ---- 阶段3: 数据处理 ---- */
    g_state = STATE_PROCESSING;
    Display_ShowStatus("Processing...", 0);

    /* 执行血压计算 */
    BP_Calculate(&g_meas_buf, &g_bp_result);

    /* ---- 阶段4: 显示和输出结果 ---- */
    g_state = STATE_DISPLAY_RESULT;

    if (g_bp_result.valid) {
        /* 显示结果到 OLED */
        Display_ShowBPResult(&g_bp_result);

        /* 通过 UART 上传数据 */
        USART1_SendString("BP_RESULT,");
        USART1_SendInt((int)g_bp_result.systolic);
        USART1_SendChar(',');
        USART1_SendInt((int)g_bp_result.diastolic);
        USART1_SendChar(',');
        USART1_SendInt((int)g_bp_result.map);
        USART1_SendChar(',');
        USART1_SendInt((int)g_bp_result.pulse_rate);
        USART1_SendString("\r\n");
    } else {
        Display_ShowError(g_bp_result.error_code);
        USART1_SendString("BP_ERROR,");
        USART1_SendInt(g_bp_result.error_code);
        USART1_SendString("\r\n");
    }

    GPIO_PIN_CLR(GPIOB, LED_STATUS_PIN);
}

/* ============================================================
 *  中断处理函数
 * ============================================================ */

/**
 * @brief  TIM2 中断处理 - 采样定时
 */
void TIM2_IRQHandler(void)
{
    if (TIM2->SR & TIM_SR_UIF) {
        TIM2->SR &= ~TIM_SR_UIF;  /* 清除中断标志 */
        g_timer_flag = 1;
    }
}

/**
 * @brief  USART1 中断处理
 */
void USART1_IRQHandler(void)
{
    if (USART1->SR & USART_SR_RXNE) {
        /* 接收命令 (预留) */
        (void)USART1->DR;
    }
}

/* ============================================================
 *  主函数
 * ============================================================ */

/**
 * @brief  程序入口
 */
int main(void)
{
    /* ---- 系统初始化 ---- */

    /* 1. 配置系统时钟到 72MHz */
    SystemClock_Config();

    /* 2. 初始化 GPIO */
    GPIO_Init_All();

    /* 3. 初始化 USART1 串口通信 */
    USART1_Init();

    /* 4. 初始化定时器 */
    TIM2_Init();

    /* 5. 初始化压力传感器 */
    Sensor_Init();

    /* 6. 初始化信号处理算法 */
    BP_Algorithm_Init();

    /* 7. 初始化 OLED 显示屏 */
    Display_Init();

    /* 8. 显示开机画面 */
    Display_ShowSplash();

    /* 发送开机信息到串口 */
    USART1_SendString("BP Monitor Ready\r\n");

    /* ---- 主循环 ---- */
    g_state = STATE_IDLE;

    while (1) {
        switch (g_state) {
        case STATE_IDLE:
            /* 空闲状态: 等待用户按键启动测量 */
            if (Button_IsPressed()) {
                USART1_SendString("Start measurement\r\n");
                Measurement_Execute();
            }
            break;

        case STATE_DISPLAY_RESULT:
            /* 结果已显示, 等待按键开始下次测量 */
            if (Button_IsPressed()) {
                Display_ShowSplash();
                g_state = STATE_IDLE;
            }
            break;

        case STATE_ERROR:
            /* 错误状态: 等待按键返回空闲 */
            if (Button_IsPressed()) {
                Display_ShowSplash();
                g_state = STATE_IDLE;
            }
            break;

        default:
            /* 其他状态在 Measurement_Execute() 中处理 */
            break;
        }
    }
}
