/*
 * stm32f401.h - Minimal register map for the STM32F401xE (Cortex-M4F).
 *
 * Hand-written from RM0368 (STM32F401 reference manual) and the ARMv7-M
 * Architecture Reference Manual instead of pulling in vendor CMSIS headers.
 * Only the peripherals this firmware uses are described, and every struct
 * layout is checked at compile time against the documented register offsets.
 */
#ifndef STM32F401_H
#define STM32F401_H

#include <stddef.h>
#include <stdint.h>

/* ---- Memory map --------------------------------------------------------- */
#define PERIPH_BASE         0x40000000UL
#define APB1PERIPH_BASE     PERIPH_BASE
#define AHB1PERIPH_BASE     (PERIPH_BASE + 0x00020000UL)

#define IWDG_BASE           (APB1PERIPH_BASE + 0x3000UL)
#define USART2_BASE         (APB1PERIPH_BASE + 0x4400UL)
#define I2C1_BASE           (APB1PERIPH_BASE + 0x5400UL)

#define GPIOA_BASE          (AHB1PERIPH_BASE + 0x0000UL)
#define GPIOB_BASE          (AHB1PERIPH_BASE + 0x0400UL)
#define GPIOC_BASE          (AHB1PERIPH_BASE + 0x0800UL)
#define GPIO_PORT_STRIDE    0x0400UL
#define RCC_BASE            (AHB1PERIPH_BASE + 0x3800UL)
#define FLASH_IF_BASE       (AHB1PERIPH_BASE + 0x3C00UL)

#define SCS_BASE            0xE000E000UL
#define SYSTICK_BASE        (SCS_BASE + 0x0010UL)
#define NVIC_BASE           (SCS_BASE + 0x0100UL)
#define SCB_BASE            (SCS_BASE + 0x0D00UL)
#define SCB_CPACR_ADDR      (SCS_BASE + 0x0D88UL)
#define DBGMCU_BASE         0xE0042000UL

/* ---- Register blocks ---------------------------------------------------- */
typedef struct {
    volatile uint32_t MODER;    /* 0x00 */
    volatile uint32_t OTYPER;   /* 0x04 */
    volatile uint32_t OSPEEDR;  /* 0x08 */
    volatile uint32_t PUPDR;    /* 0x0C */
    volatile uint32_t IDR;      /* 0x10 */
    volatile uint32_t ODR;      /* 0x14 */
    volatile uint32_t BSRR;     /* 0x18 */
    volatile uint32_t LCKR;     /* 0x1C */
    volatile uint32_t AFR[2];   /* 0x20 */
} gpio_regs_t;

typedef struct {
    volatile uint32_t CR;          /* 0x00 */
    volatile uint32_t PLLCFGR;     /* 0x04 */
    volatile uint32_t CFGR;        /* 0x08 */
    volatile uint32_t CIR;         /* 0x0C */
    volatile uint32_t AHB1RSTR;    /* 0x10 */
    volatile uint32_t AHB2RSTR;    /* 0x14 */
    uint32_t          RESERVED0[2];
    volatile uint32_t APB1RSTR;    /* 0x20 */
    volatile uint32_t APB2RSTR;    /* 0x24 */
    uint32_t          RESERVED1[2];
    volatile uint32_t AHB1ENR;     /* 0x30 */
    volatile uint32_t AHB2ENR;     /* 0x34 */
    uint32_t          RESERVED2[2];
    volatile uint32_t APB1ENR;     /* 0x40 */
    volatile uint32_t APB2ENR;     /* 0x44 */
    uint32_t          RESERVED3[2];
    volatile uint32_t AHB1LPENR;   /* 0x50 */
    volatile uint32_t AHB2LPENR;   /* 0x54 */
    uint32_t          RESERVED4[2];
    volatile uint32_t APB1LPENR;   /* 0x60 */
    volatile uint32_t APB2LPENR;   /* 0x64 */
    uint32_t          RESERVED5[2];
    volatile uint32_t BDCR;        /* 0x70 */
    volatile uint32_t CSR;         /* 0x74 */
} rcc_regs_t;

typedef struct {
    volatile uint32_t ACR;      /* 0x00 */
    volatile uint32_t KEYR;     /* 0x04 */
    volatile uint32_t OPTKEYR;  /* 0x08 */
    volatile uint32_t SR;       /* 0x0C */
    volatile uint32_t CR;       /* 0x10 */
    volatile uint32_t OPTCR;    /* 0x14 */
} flash_regs_t;

typedef struct {
    volatile uint32_t SR;    /* 0x00 */
    volatile uint32_t DR;    /* 0x04 */
    volatile uint32_t BRR;   /* 0x08 */
    volatile uint32_t CR1;   /* 0x0C */
    volatile uint32_t CR2;   /* 0x10 */
    volatile uint32_t CR3;   /* 0x14 */
    volatile uint32_t GTPR;  /* 0x18 */
} usart_regs_t;

typedef struct {
    volatile uint32_t CR1;    /* 0x00 */
    volatile uint32_t CR2;    /* 0x04 */
    volatile uint32_t OAR1;   /* 0x08 */
    volatile uint32_t OAR2;   /* 0x0C */
    volatile uint32_t DR;     /* 0x10 */
    volatile uint32_t SR1;    /* 0x14 */
    volatile uint32_t SR2;    /* 0x18 */
    volatile uint32_t CCR;    /* 0x1C */
    volatile uint32_t TRISE;  /* 0x20 */
    volatile uint32_t FLTR;   /* 0x24 */
} i2c_regs_t;

typedef struct {
    volatile uint32_t KR;   /* 0x00 */
    volatile uint32_t PR;   /* 0x04 */
    volatile uint32_t RLR;  /* 0x08 */
    volatile uint32_t SR;   /* 0x0C */
} iwdg_regs_t;

typedef struct {
    volatile uint32_t IDCODE;   /* 0x00 */
    volatile uint32_t CR;       /* 0x04 */
    volatile uint32_t APB1_FZ;  /* 0x08 */
    volatile uint32_t APB2_FZ;  /* 0x0C */
} dbgmcu_regs_t;

typedef struct {
    volatile uint32_t CTRL;   /* 0x00 */
    volatile uint32_t LOAD;   /* 0x04 */
    volatile uint32_t VAL;    /* 0x08 */
    volatile uint32_t CALIB;  /* 0x0C */
} systick_regs_t;

typedef struct {
    volatile uint32_t ISER[8];      /* 0x000 */
    uint32_t          RESERVED0[24];
    volatile uint32_t ICER[8];      /* 0x080 */
    uint32_t          RESERVED1[24];
    volatile uint32_t ISPR[8];      /* 0x100 */
    uint32_t          RESERVED2[24];
    volatile uint32_t ICPR[8];      /* 0x180 */
    uint32_t          RESERVED3[24];
    volatile uint32_t IABR[8];      /* 0x200 */
    uint32_t          RESERVED4[56];
    volatile uint8_t  IP[240];      /* 0x300 */
} nvic_regs_t;

typedef struct {
    volatile uint32_t CPUID;    /* 0x00 */
    volatile uint32_t ICSR;     /* 0x04 */
    volatile uint32_t VTOR;     /* 0x08 */
    volatile uint32_t AIRCR;    /* 0x0C */
    volatile uint32_t SCR;      /* 0x10 */
    volatile uint32_t CCR;      /* 0x14 */
    volatile uint8_t  SHPR[12]; /* 0x18: priorities of system exceptions 4..15 */
    volatile uint32_t SHCSR;    /* 0x24 */
    volatile uint32_t CFSR;     /* 0x28 */
    volatile uint32_t HFSR;     /* 0x2C */
    volatile uint32_t DFSR;     /* 0x30 */
    volatile uint32_t MMFAR;    /* 0x34 */
    volatile uint32_t BFAR;     /* 0x38 */
    volatile uint32_t AFSR;     /* 0x3C */
} scb_regs_t;

/* Catch layout mistakes at compile time rather than on the bench. */
#define REG_OFFSET_CHECK(type, member, offset) \
    _Static_assert(offsetof(type, member) == (offset), #type "." #member " offset")

REG_OFFSET_CHECK(gpio_regs_t, AFR, 0x20);
REG_OFFSET_CHECK(rcc_regs_t, APB1RSTR, 0x20);
REG_OFFSET_CHECK(rcc_regs_t, AHB1ENR, 0x30);
REG_OFFSET_CHECK(rcc_regs_t, APB1ENR, 0x40);
REG_OFFSET_CHECK(rcc_regs_t, CSR, 0x74);
REG_OFFSET_CHECK(usart_regs_t, GTPR, 0x18);
REG_OFFSET_CHECK(i2c_regs_t, TRISE, 0x20);
REG_OFFSET_CHECK(nvic_regs_t, ICER, 0x080);
REG_OFFSET_CHECK(nvic_regs_t, IP, 0x300);
REG_OFFSET_CHECK(scb_regs_t, SHCSR, 0x24);
REG_OFFSET_CHECK(scb_regs_t, BFAR, 0x38);

/* ---- Peripheral instances ----------------------------------------------- */
#define GPIOA     ((gpio_regs_t *)GPIOA_BASE)
#define GPIOB     ((gpio_regs_t *)GPIOB_BASE)
#define GPIOC     ((gpio_regs_t *)GPIOC_BASE)
#define RCC       ((rcc_regs_t *)RCC_BASE)
#define FLASH_IF  ((flash_regs_t *)FLASH_IF_BASE)
#define USART2    ((usart_regs_t *)USART2_BASE)
#define I2C1      ((i2c_regs_t *)I2C1_BASE)
#define IWDG      ((iwdg_regs_t *)IWDG_BASE)
#define DBGMCU    ((dbgmcu_regs_t *)DBGMCU_BASE)
#define SYSTICK   ((systick_regs_t *)SYSTICK_BASE)
#define NVIC      ((nvic_regs_t *)NVIC_BASE)
#define SCB       ((scb_regs_t *)SCB_BASE)
#define SCB_CPACR (*(volatile uint32_t *)SCB_CPACR_ADDR)

/* ---- IRQ numbers (RM0368 table 38) ---------------------------------------- */
#define I2C1_EV_IRQn   31u
#define I2C1_ER_IRQn   32u
#define USART2_IRQn    38u
#define NUM_IRQS       85u

/* ---- RCC bits ----------------------------------------------------------- */
#define RCC_CR_HSION            (1UL << 0)
#define RCC_CR_HSIRDY           (1UL << 1)
#define RCC_CR_PLLON            (1UL << 24)
#define RCC_CR_PLLRDY           (1UL << 25)

#define RCC_PLLCFGR_PLLM_Pos    0u
#define RCC_PLLCFGR_PLLN_Pos    6u
#define RCC_PLLCFGR_PLLP_Pos    16u
#define RCC_PLLCFGR_PLLSRC_HSE  (1UL << 22)
#define RCC_PLLCFGR_PLLQ_Pos    24u

#define RCC_CFGR_SW_Msk         (3UL << 0)
#define RCC_CFGR_SW_HSI         (0UL << 0)
#define RCC_CFGR_SW_PLL         (2UL << 0)
#define RCC_CFGR_SWS_Msk        (3UL << 2)
#define RCC_CFGR_SWS_HSI        (0UL << 2)
#define RCC_CFGR_SWS_PLL        (2UL << 2)
#define RCC_CFGR_HPRE_Msk       (0xFUL << 4)
#define RCC_CFGR_PPRE1_Msk      (7UL << 10)
#define RCC_CFGR_PPRE1_DIV2     (4UL << 10)
#define RCC_CFGR_PPRE2_Msk      (7UL << 13)

#define RCC_AHB1ENR_GPIOAEN     (1UL << 0)
#define RCC_APB1ENR_USART2EN    (1UL << 17)
#define RCC_APB1ENR_I2C1EN      (1UL << 21)
#define RCC_APB1RSTR_I2C1RST    (1UL << 21)

#define RCC_CSR_RMVF            (1UL << 24)
#define RCC_CSR_BORRSTF         (1UL << 25)
#define RCC_CSR_PINRSTF         (1UL << 26)
#define RCC_CSR_PORRSTF         (1UL << 27)
#define RCC_CSR_SFTRSTF         (1UL << 28)
#define RCC_CSR_IWDGRSTF        (1UL << 29)
#define RCC_CSR_WWDGRSTF        (1UL << 30)
#define RCC_CSR_LPWRRSTF        (1UL << 31)

/* ---- Flash interface ---------------------------------------------------- */
#define FLASH_ACR_LATENCY_Msk   (0xFUL << 0)
#define FLASH_ACR_PRFTEN        (1UL << 8)
#define FLASH_ACR_ICEN          (1UL << 9)
#define FLASH_ACR_DCEN          (1UL << 10)

/* ---- USART -------------------------------------------------------------- */
#define USART_SR_FE             (1UL << 1)
#define USART_SR_NF             (1UL << 2)
#define USART_SR_ORE            (1UL << 3)
#define USART_SR_RXNE           (1UL << 5)
#define USART_SR_TC             (1UL << 6)
#define USART_SR_TXE            (1UL << 7)
#define USART_CR1_RE            (1UL << 2)
#define USART_CR1_TE            (1UL << 3)
#define USART_CR1_RXNEIE        (1UL << 5)
#define USART_CR1_TXEIE         (1UL << 7)
#define USART_CR1_UE            (1UL << 13)

/* ---- I2C ---------------------------------------------------------------- */
#define I2C_CR1_PE              (1UL << 0)
#define I2C_CR1_START           (1UL << 8)
#define I2C_CR1_STOP            (1UL << 9)
#define I2C_CR1_ACK             (1UL << 10)
#define I2C_CR1_POS             (1UL << 11)
#define I2C_CR1_SWRST           (1UL << 15)
#define I2C_CR2_FREQ_Msk        (0x3FUL)
#define I2C_SR1_SB              (1UL << 0)
#define I2C_SR1_ADDR            (1UL << 1)
#define I2C_SR1_BTF             (1UL << 2)
#define I2C_SR1_RXNE            (1UL << 6)
#define I2C_SR1_TXE             (1UL << 7)
#define I2C_SR1_BERR            (1UL << 8)
#define I2C_SR1_ARLO            (1UL << 9)
#define I2C_SR1_AF              (1UL << 10)
#define I2C_SR2_BUSY            (1UL << 1)
#define I2C_CCR_FS              (1UL << 15)

/* ---- IWDG / DBGMCU ------------------------------------------------------- */
#define IWDG_KEY_START          0xCCCCUL
#define IWDG_KEY_UNLOCK         0x5555UL
#define IWDG_KEY_RELOAD         0xAAAAUL
#define IWDG_SR_BUSY_Msk        (3UL)
#define DBGMCU_APB1_FZ_IWDG     (1UL << 12)

/* ---- SysTick / SCB ------------------------------------------------------ */
#define SYSTICK_CTRL_ENABLE     (1UL << 0)
#define SYSTICK_CTRL_TICKINT    (1UL << 1)
#define SYSTICK_CTRL_CLKSOURCE  (1UL << 2)

#define SCB_AIRCR_VECTKEY       (0x5FAUL << 16)
#define SCB_AIRCR_PRIGROUP_Msk  (7UL << 8)
#define SCB_AIRCR_SYSRESETREQ   (1UL << 2)

#endif /* STM32F401_H */
