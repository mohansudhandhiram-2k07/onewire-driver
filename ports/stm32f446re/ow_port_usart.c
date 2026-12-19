#include "ow_port_usart.h"

#define REG32(addr)         (*(volatile uint32_t *)(addr))

/* RCC */
#define RCC_AHB1ENR         REG32(0x40023830UL)
#define RCC_APB2ENR         REG32(0x40023844UL)

/* GPIOA */
#define GPIOA_MODER         REG32(0x40020000UL)
#define GPIOA_OTYPER        REG32(0x40020004UL)
#define GPIOA_OSPEEDR       REG32(0x40020008UL)
#define GPIOA_PUPDR         REG32(0x4002000CUL)
#define GPIOA_AFRH          REG32(0x40020024UL)

/* USART1 (APB2 = 90 MHz) */
#define USART1_SR           REG32(0x40011000UL)
#define USART1_DR           REG32(0x40011004UL)
#define USART1_BRR          REG32(0x40011008UL)
#define USART1_CR1          REG32(0x4001100CUL)
#define USART1_CR2          REG32(0x40011010UL)
#define USART1_CR3          REG32(0x40011014UL)

#define SR_RXNE             (1UL << 5U)
#define SR_TC               (1UL << 6U)
#define SR_TXE              (1UL << 7U)

#define CR1_RE              (1UL << 2U)
#define CR1_TE              (1UL << 3U)
#define CR1_UE              (1UL << 13U)
#define CR3_HDSEL           (1UL << 3U)

/* APB2 = 90 MHz -> BRR = 90,000,000 / baud */
#define BRR_9600            9375UL
#define BRR_115200          781UL

static void usart1_set_brr(uint32_t brr) {
    USART1_CR1 &= ~CR1_UE;
    USART1_BRR  = brr;
    USART1_CR1 |= CR1_UE;
}

static uint8_t usart1_xfer(uint8_t tx) {
    /* Flush any stale byte sitting in DR */
    if ((USART1_SR & SR_RXNE) != 0U) {
        (void)USART1_DR;
    }

    while ((USART1_SR & SR_TXE) == 0U) {}
    USART1_DR = tx;

    while ((USART1_SR & SR_RXNE) == 0U) {}
    uint8_t rx = (uint8_t)(USART1_DR & 0xFFU);

    while ((USART1_SR & SR_TC) == 0U) {}
    return rx;
}

void OW_USART_Init(void) {
    RCC_AHB1ENR |= (1UL << 0U);                     /* GPIOAEN */
    RCC_APB2ENR |= (1UL << 4U);                     /* USART1EN */
    (void)RCC_AHB1ENR;

    /* PA9: Alternate Function (10), Open-Drain (1), High-Speed (10), No-Pull (00), AF7 */
    GPIOA_MODER   = (GPIOA_MODER & ~(3UL << 18U)) | (2UL << 18U);
    GPIOA_OTYPER |= (1UL << 9U);
    GPIOA_OSPEEDR = (GPIOA_OSPEEDR & ~(3UL << 18U)) | (2UL << 18U);
    GPIOA_PUPDR  &= ~(3UL << 18U);
    GPIOA_AFRH    = (GPIOA_AFRH & ~(0xFUL << 4U)) | (7UL << 4U);

    USART1_CR1 = 0U;
    USART1_CR2 = 0U;
    USART1_CR3 = CR3_HDSEL;                         /* Single-wire half-duplex */
    USART1_BRR = BRR_115200;
    USART1_CR1 = CR1_UE | CR1_TE | CR1_RE;
}

bool OW_USART_Reset(void) {
    usart1_set_brr(BRR_9600);
    uint8_t rx = usart1_xfer(0xF0U);
    usart1_set_brr(BRR_115200);
    return (rx != 0xF0U);
}

void OW_USART_WriteBit(uint8_t bit) {
    (void)usart1_xfer(bit ? 0xFFU : 0x00U);
}

uint8_t OW_USART_ReadBit(void) {
    return (usart1_xfer(0xFFU) == 0xFFU) ? 1U : 0U;
}

void OW_USART_WriteByte(uint8_t byte) {
    for (uint8_t i = 0U; i < 8U; i++) {
        OW_USART_WriteBit(byte & 0x01U);
        byte >>= 1U;
    }
}

uint8_t OW_USART_ReadByte(void) {
    uint8_t value = 0U;
    for (uint8_t i = 0U; i < 8U; i++) {
        if (OW_USART_ReadBit() != 0U) {
            value |= (uint8_t)(1U << i);
        }
    }
    return value;
}
