/* ============================================================
   STM32F446RE IRIG-B DCLS GENERATOR
   Batch 1 of 4
   ============================================================ */

#include "main.h"
#include <stdint.h>
#include <string.h>
#include <stdio.h>

/* ============================================================
   CONFIGURATION
   ============================================================ */

#define IRIG_OUTPUT_PORT       GPIOA
#define IRIG_OUTPUT_PIN        GPIO_PIN_8

#define IRIG_BITS_PER_FRAME    100U

#define IRIG_TIMER_HZ          1000000U
#define IRIG_BIT_RATE          100U
#define IRIG_TIMER_PERIOD      10000U

#define IRIG_ZERO_WIDTH        200U
#define IRIG_ONE_WIDTH         500U
#define IRIG_MARKER_WIDTH      800U

#define IRIG_DMA_BUFFER_SIZE   100U

/* DMA2 Stream 5 status flags */

#define DMA2_STREAM5_FEIF      (1U << 6)
#define DMA2_STREAM5_DMEIF     (1U << 8)
#define DMA2_STREAM5_TEIF      (1U << 9)
#define DMA2_STREAM5_HTIF      (1U << 10)
#define DMA2_STREAM5_TCIF      (1U << 11)

/* ============================================================
   PERIPHERAL HANDLES
   ============================================================ */

/*
 * TIM1 and DMA2 are configured directly through registers.
 * Only UART2 uses the HAL peripheral handle.
 */

UART_HandleTypeDef huart2;

/* ============================================================
   IRIG-B DATA
   ============================================================ */

/*
 * 0 = Binary zero
 * 1 = Binary one
 * 2 = Position marker
 */

static uint8_t irig_bits[IRIG_BITS_PER_FRAME];

/*
 * DMA transfers these values into TIM1 CCR1.
 *
 * Each value determines the PWM pulse width
 * for the next 10 ms IRIG-B bit.
 */

static volatile uint16_t irig_dma_buffer[IRIG_DMA_BUFFER_SIZE];

/* ============================================================
   LOCAL TIME STRUCTURE
   ============================================================ */

typedef struct
{
    uint8_t seconds;
    uint8_t minutes;
    uint8_t hours;

    uint16_t day_of_year;

    uint8_t year;

} IRIG_Time_t;

/*
 * Initial local time:
 *
 * 29 November 2026
 * 12:00:00
 */

static IRIG_Time_t irig_time =
{
    .seconds = 0,
    .minutes = 0,
    .hours = 12,
    .day_of_year = 333,
    .year = 26
};

uint32_t pps_start_tick = 0;
uint8_t pps_active = 0;

/* ============================================================
   FUNCTION PROTOTYPES
   ============================================================ */

void SystemClock_Config(void);

static void MX_GPIO_Init(void);
static void MX_USART2_UART_Init(void);

static void IRIG_Init(void);
static void IRIG_Timer_Init(void);
static void IRIG_DMA_Init(void);

static void IRIG_BuildFrame(void);
static void IRIG_PrepareDMABuffer(void);

static void IRIG_IncrementTime(void);

static void IRIG_SetField(
    const uint8_t *positions,
    const uint16_t *weights,
    uint32_t count,
    uint16_t value
);

static uint8_t IRIG_IsLeapYear(uint16_t year);

void Error_Handler(void);

/* ============================================================
   MAIN
   ============================================================ */

int main(void)
{
    HAL_Init();

    SystemClock_Config();

    MX_GPIO_Init();

    MX_USART2_UART_Init();

    const char startup[] =
        "\r\nSTM32 IRIG-B DCLS transmitter\r\n"
        "Initialising TIM1 and DMA2...\r\n";

    HAL_UART_Transmit(
        &huart2,
        (uint8_t *)startup,
        sizeof(startup) - 1,
        1000
    );

    /*
     * Initialise and start the IRIG-B generator.
     */

    IRIG_Init();

    const char running[] =
        "IRIG-B output started on PA8\r\n";

    HAL_UART_Transmit(
        &huart2,
        (uint8_t *)running,
        sizeof(running) - 1,
        1000
    );

    /*
     * MAIN LOOP
     *
     * TIM1 generates the waveform.
     * DMA2 updates the PWM pulse width.
     *
     * Software only needs to prepare the next
     * frame once per second.
     */

    while (1)
    {
        uint32_t dma_status = DMA2->HISR;

        // Check for DMA errors
        if (dma_status &
            (DMA2_STREAM5_FEIF |
             DMA2_STREAM5_DMEIF |
             DMA2_STREAM5_TEIF))
        {
            Error_Handler();
        }

        // DMA has completed a 100-bit frame
        if (dma_status & DMA2_STREAM5_TCIF)
        {
            // Clear transfer complete flag
            DMA2->HIFCR = DMA2_STREAM5_TCIF;

            // Advance local time
            IRIG_IncrementTime();

            // Build next frame
            IRIG_BuildFrame();

            // Prepare next DMA values
            IRIG_PrepareDMABuffer();

            __DMB();

            // Generate PPS pulse
            HAL_GPIO_WritePin(GPIOA, GPIO_PIN_5, GPIO_PIN_SET);

            pps_start_tick = HAL_GetTick();
            pps_active = 1;
        }

        // Turn PPS off after 500 ms
        if (pps_active &&
            (HAL_GetTick() - pps_start_tick >= 500))
        {
            HAL_GPIO_WritePin(GPIOA, GPIO_PIN_5, GPIO_PIN_RESET);

            pps_active = 0;
        }
    }
}

/* ============================================================
   IRIG-B FRAME GENERATION
   ============================================================ */

static void IRIG_BuildFrame(void)
{
    memset(irig_bits, 0, sizeof(irig_bits));

    /*
     * Position identifiers:
     * P0 through P9, plus the frame reference marker.
     */

    const uint8_t markers[] =
    {
        0, 9, 19, 29, 39, 49,
        59, 69, 79, 89, 99
    };

    for (uint32_t i = 0; i < 11; i++)
    {
        irig_bits[markers[i]] = 2;
    }

    /*
     * SECONDS
     */

    const uint8_t sec_pos[] =
    {
        1, 2, 3, 4, 6, 7, 8
    };

    const uint16_t sec_weights[] =
    {
        1, 2, 4, 8, 10, 20, 40
    };

    IRIG_SetField(
        sec_pos, sec_weights, 7,
        irig_time.seconds
    );

    /*
     * MINUTES
     */

    const uint8_t min_pos[] =
    {
        10, 11, 12, 13, 15, 16, 17
    };

    const uint16_t min_weights[] =
    {
        1, 2, 4, 8, 10, 20, 40
    };

    IRIG_SetField(
        min_pos, min_weights, 7,
        irig_time.minutes
    );

    /*
     * HOURS
     */

    const uint8_t hour_pos[] =
    {
        20, 21, 22, 23, 25, 26
    };

    const uint16_t hour_weights[] =
    {
        1, 2, 4, 8, 10, 20
    };

    IRIG_SetField(
        hour_pos, hour_weights, 6,
        irig_time.hours
    );

    /*
     * DAY OF YEAR
     */

    const uint8_t day_pos[] =
    {
        30, 31, 32, 33,
        35, 36, 37, 38,
        40, 41
    };

    const uint16_t day_weights[] =
    {
        1, 2, 4, 8,
        10, 20, 40, 80,
        100, 200
    };

    IRIG_SetField(
        day_pos, day_weights, 10,
        irig_time.day_of_year
    );

    /*
     * YEAR
     */

    const uint8_t year_pos[] =
    {
        50, 51, 52, 53,
        55, 56, 57, 58
    };

    const uint16_t year_weights[] =
    {
        1, 2, 4, 8,
        10, 20, 40, 80
    };

    IRIG_SetField(
        year_pos, year_weights, 8,
        irig_time.year
    );

    /*
     * STRAIGHT BINARY SECONDS OF DAY
     *
     * Bits 80-88 and 90-97.
     */

    uint32_t seconds_of_day =
        ((uint32_t)irig_time.hours * 3600U) +
        ((uint32_t)irig_time.minutes * 60U) +
        irig_time.seconds;

    for (uint32_t bit = 0; bit < 17; bit++)
    {
        uint32_t position =
            (bit < 9) ? (80U + bit) : (90U + bit - 9U);

        if (seconds_of_day & (1UL << bit))
        {
            irig_bits[position] = 1;
        }
    }
}

/* ============================================================
   BCD FIELD ENCODER
   ============================================================ */

static void IRIG_SetField(
    const uint8_t *positions,
    const uint16_t *weights,
    uint32_t count,
    uint16_t value)
{
    for (uint32_t i = 0; i < count; i++)
    {
        uint16_t decade;

        if (weights[i] >= 100U)
            decade = 100U;
        else if (weights[i] >= 10U)
            decade = 10U;
        else
            decade = 1U;

        uint16_t digit = (value / decade) % 10U;

        uint16_t bit_weight = weights[i] / decade;

        if (digit & bit_weight)
        {
            irig_bits[positions[i]] = 1;
        }
    }
}

/* ============================================================
   LOCAL CLOCK
   ============================================================ */

static uint8_t IRIG_IsLeapYear(uint16_t year)
{
    return (
        ((year % 4U) == 0U && (year % 100U) != 0U) ||
        ((year % 400U) == 0U)
    );
}

static void IRIG_IncrementTime(void)
{
    irig_time.seconds++;

    if (irig_time.seconds >= 60U)
    {
        irig_time.seconds = 0;
        irig_time.minutes++;
    }

    if (irig_time.minutes >= 60U)
    {
        irig_time.minutes = 0;
        irig_time.hours++;
    }

    if (irig_time.hours >= 24U)
    {
        irig_time.hours = 0;
        irig_time.day_of_year++;
    }

    uint16_t full_year = 2000U + irig_time.year;

    uint16_t days_in_year =
        IRIG_IsLeapYear(full_year) ? 366U : 365U;

    if (irig_time.day_of_year > days_in_year)
    {
        irig_time.day_of_year = 1;

        irig_time.year++;

        if (irig_time.year >= 100U)
        {
            irig_time.year = 0;
        }
    }
}

/* ============================================================
   IRIG INITIALISATION
   ============================================================ */

static void IRIG_Init(void)
{
    /*
     * Build the initial frame.
     */

    IRIG_BuildFrame();

    /*
     * Prepare DMA values for the following symbols.
     */

    IRIG_PrepareDMABuffer();

    /*
     * Configure timer.
     */

    IRIG_Timer_Init();

    /*
     * Configure DMA.
     */

    IRIG_DMA_Init();

    /*
     * Enable TIM1 update DMA requests.
     */

    TIM1->DIER |= TIM_DIER_UDE;

    /*
     * Enable advanced timer output.
     */

    TIM1->BDTR |= TIM_BDTR_MOE;

    /*
     * Start TIM1.
     */

    TIM1->CR1 |= TIM_CR1_CEN;
}

/* ============================================================
   PREPARE DMA BUFFER
   ============================================================ */

static void IRIG_PrepareDMABuffer(void)
{
    /*
     * DMA buffer is deliberately offset by one bit.
     *
     * CCR1 initially contains bit 0.
     *
     * The first DMA request loads bit 1.
     * The next request loads bit 2.
     * ...
     * The final request loads bit 0 of the next frame.
     *
     * This keeps the PWM output aligned with the
     * 100-bit IRIG-B frame.
     */

    for (uint32_t i = 0; i < 99U; i++)
    {
        uint8_t symbol = irig_bits[i + 1U];

        if (symbol == 2U)
        {
            irig_dma_buffer[i] = IRIG_MARKER_WIDTH;
        }
        else if (symbol == 1U)
        {
            irig_dma_buffer[i] = IRIG_ONE_WIDTH;
        }
        else
        {
            irig_dma_buffer[i] = IRIG_ZERO_WIDTH;
        }
    }

    /*
     * Bit 0 of every IRIG-B frame is a position marker.
     */

    irig_dma_buffer[99] = IRIG_MARKER_WIDTH;
}

/* ============================================================
   TIM1 INITIALISATION
   ============================================================ */

static void IRIG_Timer_Init(void)
{
    /*
     * Enable TIM1 peripheral clock.
     */

    __HAL_RCC_TIM1_CLK_ENABLE();

    /*
     * Stop timer during configuration.
     */

    TIM1->CR1 = 0;

    TIM1->DIER = 0;

    TIM1->CCER = 0;

    /*
     * Timer clock:
     *
     * HSI = 16 MHz
     * APB2 prescaler = DIV1
     * TIM1 clock = 16 MHz
     *
     * Prescaler = 15
     *
     * Counter frequency = 1 MHz
     */

    TIM1->PSC = 15U;

    /*
     * 1 MHz / 100 Hz = 10000 counts
     *
     * Each IRIG-B bit = 10 ms.
     */

    TIM1->ARR = IRIG_TIMER_PERIOD - 1U;

    /*
     * No repetition counter.
     */

    TIM1->RCR = 0;

    /*
     * Configure Channel 1 as PWM Mode 1.
     *
     * OC1M = 110
     * OC1PE = 1 (preload enabled)
     */

    TIM1->CCMR1 =
        (6U << 4) |
        (1U << 3);

    /*
     * Initial symbol is bit 0:
     * position marker = 8 ms.
     */

    TIM1->CCR1 = IRIG_MARKER_WIDTH;

    /*
     * Enable Channel 1 output.
     *
     * Active-high PWM.
     */

    TIM1->CCER = TIM_CCER_CC1E;

    /*
     * Enable ARR preload.
     */

    TIM1->CR1 = TIM_CR1_ARPE;

    /*
     * Generate update event to load registers.
     */

    TIM1->EGR = TIM_EGR_UG;

    /*
     * Clear timer flags.
     */

    TIM1->SR = 0;
}

/* ============================================================
   DMA2 INITIALISATION
   ============================================================ */

static void IRIG_DMA_Init(void)
{
    /*
     * Enable DMA2 clock.
     */

    __HAL_RCC_DMA2_CLK_ENABLE();

    /*
     * Disable Stream 5 before configuration.
     */

    DMA2_Stream5->CR &= ~DMA_SxCR_EN;

    while (DMA2_Stream5->CR & DMA_SxCR_EN)
    {
    }

    /*
     * Clear Stream 5 status flags.
     */

    DMA2->HIFCR =
        DMA2_STREAM5_FEIF |
        DMA2_STREAM5_DMEIF |
        DMA2_STREAM5_TEIF |
        DMA2_STREAM5_HTIF |
        DMA2_STREAM5_TCIF;

    /*
     * DMA2 Stream 5, Channel 6
     *
     * Request: TIM1_UP
     *
     * Direction: Memory to peripheral
     * Circular mode: Enabled
     * Memory increment: Enabled
     * Peripheral increment: Disabled
     *
     * Memory width: 16 bits
     * Peripheral width: 16 bits
     */

    DMA2_Stream5->CR =
        (6U << 25) |     /* Channel 6 */

        (1U << 6)  |     /* Memory to peripheral */

        (1U << 8)  |     /* Circular mode */

        (1U << 10) |     /* Memory increment */

        (1U << 11) |     /* Peripheral width 16-bit */

        (1U << 13) |     /* Memory width 16-bit */

        (2U << 16);      /* High priority */

    /*
     * Direct mode.
     */

    DMA2_Stream5->FCR = 0;

    /*
     * Destination:
     * TIM1 CCR1 register.
     */

    DMA2_Stream5->PAR =
        (uint32_t)&TIM1->CCR1;

    /*
     * Source:
     * IRIG DMA buffer.
     */

    DMA2_Stream5->M0AR =
        (uint32_t)&irig_dma_buffer[0];

    /*
     * Transfer 100 pulse-width values.
     */

    DMA2_Stream5->NDTR =
        IRIG_DMA_BUFFER_SIZE;

    /*
     * Enable DMA stream.
     */

    DMA2_Stream5->CR |= DMA_SxCR_EN;
}

/* ============================================================
   GPIO INITIALISATION
   ============================================================ */

static void MX_GPIO_Init(void)
{
    __HAL_RCC_GPIOA_CLK_ENABLE();

    GPIO_InitTypeDef GPIO_InitStruct = {0};

    // PA8 = TIM1_CH1 (IRIG-B output)
    GPIO_InitStruct.Pin = GPIO_PIN_8;
    GPIO_InitStruct.Mode = GPIO_MODE_AF_PP;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_HIGH;
    GPIO_InitStruct.Alternate = GPIO_AF1_TIM1;

    HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

    // PA5 = PPS output
    GPIO_InitStruct.Pin = GPIO_PIN_5;
    GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;

    HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

    HAL_GPIO_WritePin(GPIOA, GPIO_PIN_5, GPIO_PIN_RESET);
}

/* ============================================================
   USART2 INITIALISATION
   ============================================================ */

static void MX_USART2_UART_Init(void)
{
    huart2.Instance = USART2;

    huart2.Init.BaudRate = 115200;

    huart2.Init.WordLength =
        UART_WORDLENGTH_8B;

    huart2.Init.StopBits =
        UART_STOPBITS_1;

    huart2.Init.Parity =
        UART_PARITY_NONE;

    huart2.Init.Mode =
        UART_MODE_TX_RX;

    huart2.Init.HwFlowCtl =
        UART_HWCONTROL_NONE;

    huart2.Init.OverSampling =
        UART_OVERSAMPLING_16;

    if (HAL_UART_Init(&huart2) != HAL_OK)
    {
        Error_Handler();
    }
}

/* ============================================================
   SYSTEM CLOCK CONFIGURATION
   ============================================================ */

void SystemClock_Config(void)
{
    RCC_OscInitTypeDef RCC_OscInitStruct = {0};

    RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

    __HAL_RCC_PWR_CLK_ENABLE();

    __HAL_PWR_VOLTAGESCALING_CONFIG(
        PWR_REGULATOR_VOLTAGE_SCALE3
    );

    /*
     * Use internal 16 MHz HSI.
     */

    RCC_OscInitStruct.OscillatorType =
        RCC_OSCILLATORTYPE_HSI;

    RCC_OscInitStruct.HSIState =
        RCC_HSI_ON;

    RCC_OscInitStruct.HSICalibrationValue =
        RCC_HSICALIBRATION_DEFAULT;

    RCC_OscInitStruct.PLL.PLLState =
        RCC_PLL_NONE;

    if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
    {
        Error_Handler();
    }

    /*
     * Configure system and peripheral clocks.
     */

    RCC_ClkInitStruct.ClockType =
        RCC_CLOCKTYPE_HCLK |
        RCC_CLOCKTYPE_SYSCLK |
        RCC_CLOCKTYPE_PCLK1 |
        RCC_CLOCKTYPE_PCLK2;

    RCC_ClkInitStruct.SYSCLKSource =
        RCC_SYSCLKSOURCE_HSI;

    RCC_ClkInitStruct.AHBCLKDivider =
        RCC_SYSCLK_DIV1;

    RCC_ClkInitStruct.APB1CLKDivider =
        RCC_HCLK_DIV1;

    RCC_ClkInitStruct.APB2CLKDivider =
        RCC_HCLK_DIV1;

    if (HAL_RCC_ClockConfig(
            &RCC_ClkInitStruct,
            FLASH_LATENCY_0) != HAL_OK)
    {
        Error_Handler();
    }
}

/* ============================================================
   ERROR HANDLER
   ============================================================ */

void Error_Handler(void)
{
    __disable_irq();

    /*
     * Stop TIM1.
     */

    TIM1->CR1 &= ~TIM_CR1_CEN;

    /*
     * Stop DMA2 Stream 5.
     */

    DMA2_Stream5->CR &= ~DMA_SxCR_EN;

    /*
     * Disable timer output.
     */

    TIM1->BDTR &= ~TIM_BDTR_MOE;

    while (1)
    {
    }
}
