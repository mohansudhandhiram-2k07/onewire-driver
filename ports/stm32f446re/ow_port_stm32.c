#include "ow_port_stm32.h"

/* STM32F446RE Memory-Mapped Register Definitions (RM0390) */
#define REG32(addr)         (*(volatile uint32_t *)(addr))

/* RCC (0x40023800) */
#define RCC_CR              REG32(0x40023800UL)
#define RCC_PLLCFGR         REG32(0x40023804UL)
#define RCC_CFGR            REG32(0x40023808UL)
#define RCC_AHB1ENR         REG32(0x40023830UL)
#define RCC_APB1ENR         REG32(0x40023840UL)

/* PWR (0x40007000) & FLASH (0x40023C00) */
#define PWR_CR              REG32(0x40007000UL)
#define PWR_CSR             REG32(0x40007004UL)
#define FLASH_ACR           REG32(0x40023C00UL)

/* GPIOA (0x40020000) */
#define GPIOA_MODER         REG32(0x40020000UL)
#define GPIOA_OTYPER        REG32(0x40020004UL)
#define GPIOA_OSPEEDR       REG32(0x40020008UL)
#define GPIOA_PUPDR         REG32(0x4002000CUL)
#define GPIOA_IDR           REG32(0x40020010UL)
#define GPIOA_BSRR          REG32(0x40020018UL)
#define GPIOA_AFRL          REG32(0x40020020UL)

/* TIM6 (0x40001000) */
#define TIM6_CR1            REG32(0x40001000UL)
#define TIM6_SR             REG32(0x40001010UL)
#define TIM6_EGR            REG32(0x40001014UL)
#define TIM6_CNT            REG32(0x40001024UL)
#define TIM6_PSC            REG32(0x40001028UL)
#define TIM6_ARR            REG32(0x4000102CUL)

/* USART2 (0x40004400) */
#define USART2_SR           REG32(0x40004400UL)
#define USART2_DR           REG32(0x40004404UL)
#define USART2_BRR          REG32(0x40004408UL)
#define USART2_CR1          REG32(0x4000440CUL)

/* SysTick (0xE000E010) */
#define SYST_CSR            REG32(0xE000E010UL)
#define SYST_RVR            REG32(0xE000E014UL)
#define SYST_CVR            REG32(0xE000E018UL)

#define OW_DQ_PIN           8U  /* PA8 (Nucleo D7) - 1-Wire DQ (Open-Drain) */
#define OW_TRIG_PIN         9U  /* PA9 (Nucleo D8) - DSO CH2 Sample Strobe */

static uint32_t saved_primask = 0U;

void system_clock_180mhz_init(void) {
    RCC_CR |= (1UL << 0U);                          /* HSION */
    while ((RCC_CR & (1UL << 1U)) == 0U) {}         /* HSIRDY */

    RCC_APB1ENR |= (1UL << 28U);                    /* PWREN */
    PWR_CR |= (3UL << 14U) | (1UL << 16U);          /* VOS Scale 1 + ODEN */
    while ((PWR_CSR & (1UL << 16U)) == 0U) {}       /* ODRDY */
    PWR_CR |= (1UL << 17U);                         /* ODSWEN */
    while ((PWR_CSR & (1UL << 17U)) == 0U) {}       /* ODSWRDY */

    FLASH_ACR = 5UL | (1UL << 8U) | (1UL << 9U) | (1UL << 10U); /* 5WS + caches */

    /* PLL: 16 MHz HSI / 8 = 2 MHz * 180 = 360 MHz / 2 = 180 MHz */
    RCC_PLLCFGR = (8UL << 0U) | (180UL << 6U) | (0UL << 16U) | (8UL << 24U);
    RCC_CR |= (1UL << 24U);                         /* PLLON */
    while ((RCC_CR & (1UL << 25U)) == 0U) {}        /* PLLRDY */

    /* AHB=/1 (180 MHz), APB1=/4 (45 MHz), APB2=/2 (90 MHz), SW=PLL */
    RCC_CFGR = (5UL << 10U) | (4UL << 13U) | 2UL;
    while (((RCC_CFGR >> 2U) & 3UL) != 2UL) {}

    SYST_RVR = 180000UL - 1UL;
    SYST_CVR = 0UL;
    SYST_CSR = (1UL << 2U) | (1UL << 0U);
}

void delay_ms(uint32_t ms) {
    for (uint32_t i = 0U; i < ms; i++) {
        while ((SYST_CSR & (1UL << 16U)) == 0U) {}
    }
}

void usart2_init_115200(void) {
    RCC_AHB1ENR |= (1UL << 0U);                     /* GPIOAEN */
    RCC_APB1ENR |= (1UL << 17U);                    /* USART2EN */

    GPIOA_MODER = (GPIOA_MODER & ~((3UL << 4U) | (3UL << 6U))) | (2UL << 4U) | (2UL << 6U);
    GPIOA_AFRL  = (GPIOA_AFRL  & ~((0xFUL << 8U) | (0xFUL << 12U))) | (7UL << 8U) | (7UL << 12U);

    USART2_BRR = 391UL;                             /* 45 MHz / 115200 */
    USART2_CR1 = (1UL << 13U) | (1UL << 3U) | (1UL << 2U); /* UE | TE | RE */
}

void usart2_print(const char *s) {
    while (*s) {
        while ((USART2_SR & (1UL << 7U)) == 0U) {}  /* TXE */
        USART2_DR = (uint8_t)(*s++);
    }
}

static void stm32_drive_low(void *ctx) {
    (void)ctx;
    GPIOA_BSRR = (1UL << (OW_DQ_PIN + 16U));
}

static void stm32_release(void *ctx) {
    (void)ctx;
    GPIOA_BSRR = (1UL << OW_DQ_PIN);
}

static uint8_t stm32_read_line(void *ctx) {
    (void)ctx;
    GPIOA_BSRR = (1UL << OW_TRIG_PIN);              /* DSO CH2 Rising Edge */
    uint8_t bit = (uint8_t)((GPIOA_IDR >> OW_DQ_PIN) & 0x01U);
    GPIOA_BSRR = (1UL << (OW_TRIG_PIN + 16U));      /* DSO CH2 Falling Edge */
    return bit;
}

static void stm32_delay_us(uint32_t us, void *ctx) {
    (void)ctx;
    uint16_t start = (uint16_t)TIM6_CNT;
    while ((uint16_t)((uint16_t)TIM6_CNT - start) < (uint16_t)us) {
        __asm volatile ("nop");
    }
}

static void stm32_irq_lock(void *ctx) {
    (void)ctx;
    __asm volatile ("mrs %0, primask" : "=r" (saved_primask));
    __asm volatile ("cpsid i" ::: "memory");
}

static void stm32_irq_unlock(void *ctx) {
    (void)ctx;
    if ((saved_primask & 0x01U) == 0U) {
        __asm volatile ("cpsie i" ::: "memory");
    }
}

static const ow_bus_t stm32_ow_bus = {
    .drive_low  = stm32_drive_low,
    .release    = stm32_release,
    .read_line  = stm32_read_line,
    .delay_us   = stm32_delay_us,
    .irq_lock   = stm32_irq_lock,
    .irq_unlock = stm32_irq_unlock,
    .ctx        = NULL
};

const ow_bus_t *OW_Port_STM32_Init(void) {
    RCC_AHB1ENR |= (1UL << 0U);                     /* GPIOAEN */
    RCC_APB1ENR |= (1UL << 4U);                     /* TIM6EN */
    (void)RCC_AHB1ENR;

    /* PA8: Output (01), Open-Drain (1), High-Speed (10), No-Pull (00) */
    GPIOA_MODER   = (GPIOA_MODER & ~(3UL << 16U)) | (1UL << 16U);
    GPIOA_OTYPER |= (1UL << OW_DQ_PIN);
    GPIOA_OSPEEDR = (GPIOA_OSPEEDR & ~(3UL << 16U)) | (2UL << 16U);
    GPIOA_PUPDR  &= ~(3UL << 16U);
    stm32_release(NULL);

    /* PA9: Output (01), Push-Pull (0), Very-High-Speed (11) */
    GPIOA_MODER   = (GPIOA_MODER & ~(3UL << 18U)) | (1UL << 18U);
    GPIOA_OTYPER &= ~(1UL << OW_TRIG_PIN);
    GPIOA_OSPEEDR = (GPIOA_OSPEEDR & ~(3UL << 18U)) | (3UL << 18U);
    GPIOA_BSRR    = (1UL << (OW_TRIG_PIN + 16U));

    /* TIM6: APB1 Timer Clock = 90 MHz -> PSC = 89 gives exact 1 us tick */
    TIM6_CR1 = 0U;
    TIM6_PSC = 89U;
    TIM6_ARR = 0xFFFFU;
    TIM6_EGR = 1U;
    TIM6_SR  = 0U;
    TIM6_CR1 = 1U;

    return &stm32_ow_bus;
}
