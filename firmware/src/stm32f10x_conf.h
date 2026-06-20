/**
 * @file    stm32f10x_conf.h
 * @brief   STM32F103C8T6 最小寄存器定义 (直接寄存器操作版本)
 * @note    不依赖 HAL/标准外设库，直接使用寄存器定义
 */

#ifndef __STM32F10X_CONF_H
#define __STM32F10X_CONF_H

#include <stdint.h>

/* ============================================================
 *  基础类型定义
 * ============================================================ */
typedef volatile uint32_t vu32;
typedef volatile uint16_t vu16;
typedef volatile uint8_t  vu8;

/* ============================================================
 *  基地址定义 (Base Addresses)
 * ============================================================ */

/* APB1 外设基地址 */
#define PERIPH_BASE           0x40000000UL
#define APB1_BASE             (PERIPH_BASE)
#define APB2_BASE             (PERIPH_BASE + 0x10000UL)
#define AHB_BASE              (PERIPH_BASE + 0x20000UL)

/* GPIO 基地址 */
#define GPIOA_BASE            (APB2_BASE + 0x0800UL)
#define GPIOB_BASE            (APB2_BASE + 0x0C00UL)
#define GPIOC_BASE            (APB2_BASE + 0x1000UL)

/* 其他外设基地址 */
#define RCC_BASE              (AHB_BASE + 0x1000UL)
#define FLASH_BASE            (AHB_BASE + 0x2000UL)
#define USART1_BASE           (APB2_BASE + 0x3800UL)
#define I2C1_BASE             (APB1_BASE + 0x5400UL)
#define TIM2_BASE             (APB1_BASE + 0x0000UL)

/* Cortex-M3 内核外设 */
#define SCS_BASE              0xE000E000UL
#define SysTick_BASE          (SCS_BASE + 0x0010UL)

/* ============================================================
 *  RCC 寄存器结构 (Reset and Clock Control)
 * ============================================================ */
typedef struct {
    vu32 CR;            /* 时钟控制寄存器, 偏移 0x00 */
    vu32 CFGR;          /* 时钟配置寄存器, 偏移 0x04 */
    vu32 CIR;           /* 时钟中断寄存器, 偏移 0x08 */
    vu32 APB2RSTR;      /* APB2 外设复位寄存器, 偏移 0x0C */
    vu32 APB1RSTR;      /* APB1 外设复位寄存器, 偏移 0x10 */
    vu32 AHBENR;        /* AHB 外设时钟使能寄存器, 偏移 0x14 */
    vu32 APB2ENR;       /* APB2 外设时钟使能寄存器, 偏移 0x18 */
    vu32 APB1ENR;       /* APB1 外设时钟使能寄存器, 偏移 0x1C */
    vu32 BDCR;          /* 备份域控制寄存器, 偏移 0x20 */
    vu32 CSR;           /* 控制/状态寄存器, 偏移 0x24 */
} RCC_TypeDef;

#define RCC                   ((RCC_TypeDef *)RCC_BASE)

/* RCC_CR 位定义 */
#define RCC_CR_HSION          ((uint32_t)0x00000001)
#define RCC_CR_HSEON          ((uint32_t)0x00010000)
#define RCC_CR_HSERDY         ((uint32_t)0x00020000)
#define RCC_CR_PLLON          ((uint32_t)0x01000000)
#define RCC_CR_PLLRDY         ((uint32_t)0x02000000)

/* RCC_CFGR 位定义 */
#define RCC_CFGR_SW           ((uint32_t)0x00000003)
#define RCC_CFGR_SW_PLL       ((uint32_t)0x00000002)
#define RCC_CFGR_SWS          ((uint32_t)0x0000000C)
#define RCC_CFGR_SWS_PLL      ((uint32_t)0x00000008)
#define RCC_CFGR_PLLMULL      ((uint32_t)0x003C0000)
#define RCC_CFGR_PLLMULL9     ((uint32_t)0x001C0000)
#define RCC_CFGR_PLLSRC       ((uint32_t)0x00010000)
#define RCC_CFGR_PPRE1_DIV2   ((uint32_t)0x00000400)  /* APB1 = HCLK/2 */
#define RCC_CFGR_HPRE         ((uint32_t)0x000000F0)

/* RCC 外设时钟使能位 */
#define RCC_APB2ENR_IOPA      ((uint32_t)0x00000004)  /* GPIOA 时钟使能 */
#define RCC_APB2ENR_IOPB      ((uint32_t)0x00000008)  /* GPIOB 时钟使能 */
#define RCC_APB2ENR_IOPC      ((uint32_t)0x0000000C)  /* GPIOC 时钟使能 */
#define RCC_APB2ENR_USART1    ((uint32_t)0x00004000)  /* USART1 时钟使能 */
#define RCC_APB2ENR_AFIO      ((uint32_t)0x00000001)  /* AFIO 时钟使能 */
#define RCC_APB1ENR_I2C1      ((uint32_t)0x00200000)  /* I2C1 时钟使能 */
#define RCC_APB1ENR_TIM2      ((uint32_t)0x00000001)  /* TIM2 时钟使能 */

/* ============================================================
 *  GPIO 寄存器结构 (General Purpose I/O)
 * ============================================================ */
typedef struct {
    vu32 CRL;           /* 端口配置低寄存器, 偏移 0x00 */
    vu32 CRH;           /* 端口配置高寄存器, 偏移 0x04 */
    vu32 IDR;           /* 端口输入数据寄存器, 偏移 0x08 */
    vu32 ODR;           /* 端口输出数据寄存器, 偏移 0x0C */
    vu32 BSRR;          /* 端口位设置/复位寄存器, 偏移 0x10 */
    vu32 BRR;           /* 端口位复位寄存器, 偏移 0x14 */
    vu32 LCKR;          /* 端口配置锁定寄存器, 偏移 0x18 */
} GPIO_TypeDef;

#define GPIOA                 ((GPIO_TypeDef *)GPIOA_BASE)
#define GPIOB                 ((GPIO_TypeDef *)GPIOB_BASE)
#define GPIOC                 ((GPIO_TypeDef *)GPIOC_BASE)

/* GPIO 模式定义 (CRL/CRH 位域) */
#define GPIO_MODE_INPUT       0x0         /* 输入模式 */
#define GPIO_MODE_OUT_10MHZ   0x1         /* 输出模式, 10MHz */
#define GPIO_MODE_OUT_2MHZ    0x2         /* 输出模式, 2MHz */
#define GPIO_MODE_OUT_50MHZ   0x3         /* 输出模式, 50MHz */

#define GPIO_CNF_ANALOG       0x0         /* 模拟模式 */
#define GPIO_CNF_FLOATING     0x1         /* 浮空输入 */
#define GPIO_CNF_INPUT_PD     0x2         /* 下拉输入 */
#define GPIO_CNF_INPUT_PU     0x3         /* 上拉输入 (配合 MODE=00) */
#define GPIO_CNF_PP           0x0         /* 推挽输出 */
#define GPIO_CNF_OD           0x1         /* 开漏输出 */
#define GPIO_CNF_AF_PP        0x2         /* 复用推挽输出 */
#define GPIO_CNF_AF_OD        0x3         /* 复用开漏输出 */

/* GPIO 辅助宏 */
#define GPIO_PIN_SET(port, pin)    ((port)->BSRR = (1UL << (pin)))
#define GPIO_PIN_CLR(port, pin)    ((port)->BRR  = (1UL << (pin)))
#define GPIO_PIN_READ(port, pin)   (((port)->IDR >> (pin)) & 0x01UL)
#define GPIO_PIN_TOGGLE(port, pin) ((port)->ODR ^= (1UL << (pin)))

/* ============================================================
 *  USART 寄存器结构
 * ============================================================ */
typedef struct {
    vu32 SR;            /* 状态寄存器, 偏移 0x00 */
    vu32 DR;            /* 数据寄存器, 偏移 0x04 */
    vu32 BRR;           /* 波特率寄存器, 偏移 0x08 */
    vu32 CR1;           /* 控制寄存器1, 偏移 0x0C */
    vu32 CR2;           /* 控制寄存器2, 偏移 0x10 */
    vu32 CR3;           /* 控制寄存器3, 偏移 0x14 */
    vu32 GTPR;          /* 保护时间和预分频寄存器, 偏移 0x18 */
} USART_TypeDef;

#define USART1                ((USART_TypeDef *)USART1_BASE)

/* USART_SR 位定义 */
#define USART_SR_TXE          ((uint32_t)0x00000080)
#define USART_SR_TC           ((uint32_t)0x00000040)
#define USART_SR_RXNE         ((uint32_t)0x00000020)

/* USART_CR1 位定义 */
#define USART_CR1_UE          ((uint32_t)0x00002000)  /* USART 使能 */
#define USART_CR1_TE          ((uint32_t)0x00000008)  /* 发送使能 */
#define USART_CR1_RE          ((uint32_t)0x00000004)  /* 接收使能 */

/* ============================================================
 *  I2C 寄存器结构
 * ============================================================ */
typedef struct {
    vu32 CR1;           /* 控制寄存器1, 偏移 0x00 */
    vu32 CR2;           /* 控制寄存器2, 偏移 0x04 */
    vu32 OAR1;          /* 自身地址寄存器1, 偏移 0x08 */
    vu32 OAR2;          /* 自身地址寄存器2, 偏移 0x0C */
    vu32 DR;            /* 数据寄存器, 偏移 0x10 */
    vu32 SR1;           /* 状态寄存器1, 偏移 0x14 */
    vu32 SR2;           /* 状态寄存器2, 偏移 0x18 */
    vu32 CCR;           /* 时钟控制寄存器, 偏移 0x1C */
    vu32 TRISE;         /* 上升时间寄存器, 偏移 0x20 */
} I2C_TypeDef;

#define I2C1                  ((I2C_TypeDef *)I2C1_BASE)

/* I2C_CR1 位定义 */
#define I2C_CR1_PE            ((uint32_t)0x00000001)  /* 外设使能 */
#define I2C_CR1_START         ((uint32_t)0x00000100)  /* 产生起始条件 */
#define I2C_CR1_STOP          ((uint32_t)0x00000200)  /* 产生停止条件 */
#define I2C_CR1_ACK           ((uint32_t)0x00000400)  /* 应答使能 */

/* I2C_SR1 位定义 */
#define I2C_SR1_SB            ((uint32_t)0x00000001)  /* 起始位 */
#define I2C_SR1_ADDR          ((uint32_t)0x00000002)  /* 地址已发送 */
#define I2C_SR1_BTF           ((uint32_t)0x00000004)  /* 字节传输完成 */
#define I2C_SR1_TXE           ((uint32_t)0x00000080)  /* 数据寄存器空 */
#define I2C_SR1_RXNE          ((uint32_t)0x00000040)  /* 数据寄存器非空 */

/* I2C_SR2 位定义 */
#define I2C_SR2_BUSY          ((uint32_t)0x00000002)  /* 总线忙 */
#define I2C_SR2_MSL           ((uint32_t)0x00000001)  /* 主从模式 */

/* ============================================================
 *  TIM2 寄存器结构 (基本定时器)
 * ============================================================ */
typedef struct {
    vu32 CR1;           /* 控制寄存器1, 偏移 0x00 */
    vu32 CR2;           /* 控制寄存器2, 偏移 0x04 */
    vu32 SMCR;          /* 从模式控制寄存器, 偏移 0x08 */
    vu32 DIER;          /* DMA/中断使能寄存器, 偏移 0x0C */
    vu32 SR;            /* 状态寄存器, 偏移 0x10 */
    vu32 EGR;           /* 事件产生寄存器, 偏移 0x14 */
    vu32 CCMR1;         /* 捕获/比较模式寄存器1, 偏移 0x18 */
    vu32 CCMR2;         /* 捕获/比较模式寄存器2, 偏移 0x1C */
    vu32 CCER;          /* 捕获/比较使能寄存器, 偏移 0x20 */
    vu32 CNT;           /* 计数器, 偏移 0x24 */
    vu32 PSC;           /* 预分频器, 偏移 0x28 */
    vu32 ARR;           /* 自动重装载寄存器, 偏移 0x2C */
    vu32 CCR1;          /* 捕获/比较寄存器1, 偏移 0x34 */
    vu32 CCR2;          /* 捕获/比较寄存器2, 偏移 0x38 */
    vu32 CCR3;          /* 捕获/比较寄存器3, 偏移 0x3C */
    vu32 CCR4;          /* 捕获/比较寄存器4, 偏移 0x40 */
} TIM_TypeDef;

#define TIM2                  ((TIM_TypeDef *)TIM2_BASE)

/* TIM_CR1 位定义 */
#define TIM_CR1_CEN           ((uint32_t)0x00000001)  /* 计数器使能 */

/* TIM_DIER 位定义 */
#define TIM_DIER_UIE          ((uint32_t)0x00000001)  /* 更新中断使能 */

/* TIM_SR 位定义 */
#define TIM_SR_UIF            ((uint32_t)0x00000001)  /* 更新中断标志 */

/* ============================================================
 *  SysTick 寄存器结构
 * ============================================================ */
typedef struct {
    vu32 CTRL;          /* 控制和状态寄存器 */
    vu32 LOAD;          /* 重装载值寄存器 */
    vu32 VAL;           /* 当前值寄存器 */
    vu32 CALIB;         /* 校准值寄存器 */
} SysTick_TypeDef;

#define SysTick               ((SysTick_TypeDef *)SysTick_BASE)

#define SYSTICK_CTRL_ENABLE   ((uint32_t)0x00000001)
#define SYSTICK_CTRL_TICKINT  ((uint32_t)0x00000002)
#define SYSTICK_CTRL_CLKSRC   ((uint32_t)0x00000004)

/* ============================================================
 *  FLASH 寄存器结构
 * ============================================================ */
typedef struct {
    vu32 ACR;           /* 访问控制寄存器, 偏移 0x00 */
    vu32 KEYR;          /* 密钥寄存器, 偏移 0x04 */
    vu32 OPTKEYR;       /* 选择字节密钥寄存器, 偏移 0x08 */
    vu32 SR;            /* 状态寄存器, 偏移 0x0C */
    vu32 CR;            /* 控制寄存器, 偏移 0x10 */
    vu32 AR;            /* 地址寄存器, 偏移 0x14 */
} FLASH_TypeDef;

#define FLASH_R               ((FLASH_TypeDef *)FLASH_BASE)

/* FLASH_ACR 位定义 */
#define FLASH_ACR_LATENCY_2   ((uint32_t)0x00000002)  /* 2个等待周期(48-72MHz) */
#define FLASH_ACR_PRFTBE      ((uint32_t)0x00000010)  /* 预取缓冲使能 */

/* ============================================================
 *  NVIC 相关定义 (嵌套向量中断控制器)
 * ============================================================ */
#define NVIC_ISER0            (*(vu32 *)0xE000E100)   /* 中断使能寄存器 0 */
#define NVIC_ICER0            (*(vu32 *)0xE000E180)   /* 中断清除寄存器 0 */
#define NVIC_ISPR0            (*(vu32 *)0xE000E200)   /* 中断挂起寄存器 0 */

/* 中断号定义 */
#define TIM2_IRQn             28
#define USART1_IRQn           37

/* ============================================================
 *  常用辅助宏 (Utility Macros)
 * ============================================================ */

/* 延时函数 (粗略, 基于循环) */
static inline void delay_us(uint32_t us) {
    volatile uint32_t count = us * (SYS_CLOCK_FREQ / 1000000U / 4U);
    while (count--) { __asm volatile("nop"); }
}

static inline void delay_ms(uint32_t ms) {
    delay_us(ms * 1000U);
}

/* 系统时钟频率宏定义 - 需要在 config.h 中定义 */
#ifndef SYS_CLOCK_FREQ
#define SYS_CLOCK_FREQ        72000000U
#endif

#endif /* __STM32F10X_CONF_H */
