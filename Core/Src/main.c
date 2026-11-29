/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Main program body
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2026 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */
/* USER CODE END Header */
/* Includes ------------------------------------------------------------------*/
#include "main.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */

/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
DAC_HandleTypeDef hdac;
DMA_HandleTypeDef hdma_dac1;

TIM_HandleTypeDef htim2;
TIM_HandleTypeDef htim5;
DMA_HandleTypeDef hdma_tim5_ch1;

UART_HandleTypeDef huart2;

/* USER CODE BEGIN PV */

// Received message over UART
#define RX_BUFFER_SIZE 64
uint8_t rx_char;
char rx_buffer[RX_BUFFER_SIZE];
uint8_t rx_index = 0;


// buffer for DAC
#define DAC_BUFFER_SIZE 64
uint16_t dac_triangle[DAC_BUFFER_SIZE];

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_DMA_Init(void);
static void MX_DAC_Init(void);
static void MX_TIM2_Init(void);
static void MX_TIM5_Init(void);
static void MX_USART2_UART_Init(void);
/* USER CODE BEGIN PFP */
void Process_UART_Command(char *command);
void Print_PCLK1_Frequency(void);
void Generate_Triangle_Wave(void);
/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */

/* USER CODE END 0 */

/**
  * @brief  The application entry point.
  * @retval int
  */
int main(void)
{

  /* USER CODE BEGIN 1 */

  /* USER CODE END 1 */

  /* MCU Configuration--------------------------------------------------------*/

  /* Reset of all peripherals, Initializes the Flash interface and the Systick. */
  HAL_Init();

  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  /* Configure the system clock */
  SystemClock_Config();

  /* USER CODE BEGIN SysInit */

  /* USER CODE END SysInit */

  /* Initialize all configured peripherals */
  MX_GPIO_Init();
  MX_DMA_Init();
  MX_DAC_Init();
  MX_TIM2_Init();
  MX_TIM5_Init();
  MX_USART2_UART_Init();
  /* USER CODE BEGIN 2 */

  // start DAC and timers

  // I used these for inbuilt HW triangle wave generator.. commented out for ring buffer DMA approach.
  //HAL_TIM_Base_Start(&htim2);
  //HAL_TIM_PWM_Start(&htim2, TIM_CHANNEL_1);  // Apparently these aren't done in Init functions
  //HAL_DAC_Start(&hdac, DAC_CHANNEL_1); // Apparently these aren't done in Init functions

  // Start DAC DMA in circular mode
  Generate_Triangle_Wave();
  if (HAL_DAC_Start_DMA(&hdac,
                        DAC_CHANNEL_1,
                        (uint32_t*)dac_triangle,
                        DAC_BUFFER_SIZE,
                        DAC_ALIGN_12B_R) != HAL_OK)
  {
      Error_Handler();
  }

  // Start TIM2 to generate DAC triggers
  if (HAL_TIM_PWM_Start(&htim2,
		  	  	  	  	TIM_CHANNEL_1) != HAL_OK)
  {
      Error_Handler();
  }

  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  const uint8_t msg_start[] = "Starting comms on UART\r\n";
  HAL_UART_Transmit(&huart2, (uint8_t*)msg_start, sizeof(msg_start) - 1, 1000);
  Print_PCLK1_Frequency();
  HAL_Delay(1000);

  while (1)
  {
	  if (HAL_UART_Receive(&huart2, &rx_char, 1, HAL_MAX_DELAY) == HAL_OK)
	  {
//	      if (rx_char == '\r' || rx_char == '\n')
//	      {
//	          rx_buffer[rx_index] = '\0';
//
//	          char reply[RX_BUFFER_SIZE + 32];
//	          snprintf(reply, sizeof(reply), "Message received: %s\r\n", rx_buffer);
//	          HAL_UART_Transmit(&huart2, (uint8_t*)reply, strlen(reply), HAL_MAX_DELAY);
//	          rx_index = 0;
//
//
//	          Update_TIM2();
//	      }
//	      else if (rx_index < RX_BUFFER_SIZE - 1)
//	      {
//	          rx_buffer[rx_index++] = rx_char;
//	      }
		  if (rx_char == '\r' || rx_char == '\n')
		  {
		      if (rx_index > 0)
		      {
		          rx_buffer[rx_index] = '\0';
		          Process_UART_Command(rx_buffer);
		          rx_index = 0;
		      }
		  }
		  else if (rx_index < RX_BUFFER_SIZE - 1)
		  {
		      rx_buffer[rx_index++] = rx_char;
		  }
	  }

  }
  /* USER CODE END 3 */
}

/**
  * @brief System Clock Configuration
  * @retval None
  */
void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

  /** Configure the main internal regulator output voltage
  */
  __HAL_RCC_PWR_CLK_ENABLE();
  __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE3);

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSI;
  RCC_OscInitStruct.HSIState = RCC_HSI_ON;
  RCC_OscInitStruct.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_NONE;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_HSI;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV1;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_0) != HAL_OK)
  {
    Error_Handler();
  }
}

/**
  * @brief DAC Initialization Function
  * @param None
  * @retval None
  */
static void MX_DAC_Init(void)
{

  /* USER CODE BEGIN DAC_Init 0 */

  /* USER CODE END DAC_Init 0 */

  DAC_ChannelConfTypeDef sConfig = {0};

  /* USER CODE BEGIN DAC_Init 1 */

  /* USER CODE END DAC_Init 1 */

  /** DAC Initialization
  */
  hdac.Instance = DAC;
  if (HAL_DAC_Init(&hdac) != HAL_OK)
  {
    Error_Handler();
  }

  /** DAC channel OUT1 config
  */
  sConfig.DAC_Trigger = DAC_TRIGGER_T2_TRGO;
  sConfig.DAC_OutputBuffer = DAC_OUTPUTBUFFER_ENABLE;
  if (HAL_DAC_ConfigChannel(&hdac, &sConfig, DAC_CHANNEL_1) != HAL_OK)
  {
    Error_Handler();
  }

  /** Configure Triangle wave generation on DAC OUT1
  */
  // commented out for custom triangle gen
  //if (HAL_DACEx_TriangleWaveGenerate(&hdac, DAC_CHANNEL_1, DAC_TRIANGLEAMPLITUDE_4095) != HAL_OK)  {    Error_Handler();  }  /* USER CODE BEGIN DAC_Init 2 */

  /* USER CODE END DAC_Init 2 */

}

/**
  * @brief TIM2 Initialization Function
  * @param None
  * @retval None
  */
static void MX_TIM2_Init(void)
{

  /* USER CODE BEGIN TIM2_Init 0 */

  /* USER CODE END TIM2_Init 0 */

  TIM_MasterConfigTypeDef sMasterConfig = {0};
  TIM_OC_InitTypeDef sConfigOC = {0};

  /* USER CODE BEGIN TIM2_Init 1 */

  /* USER CODE END TIM2_Init 1 */
  htim2.Instance = TIM2;
  htim2.Init.Prescaler = 89;
  htim2.Init.CounterMode = TIM_COUNTERMODE_UP;
  htim2.Init.Period = 9; // corresponds to 17.8 kHz PWM freq ...  triangle signal will be DAC_BUFFER_SIZE times slower than this... 278Hz for buffer length 64
  htim2.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
  htim2.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
  if (HAL_TIM_PWM_Init(&htim2) != HAL_OK)
  {
    Error_Handler();
  }
  //sMasterConfig.MasterOutputTrigger = TIM_TRGO_RESET;
  sMasterConfig.MasterOutputTrigger = TIM_TRGO_UPDATE;
  sMasterConfig.MasterSlaveMode = TIM_MASTERSLAVEMODE_DISABLE;
  if (HAL_TIMEx_MasterConfigSynchronization(&htim2, &sMasterConfig) != HAL_OK)
  {
    Error_Handler();
  }
  sConfigOC.OCMode = TIM_OCMODE_PWM1;
  sConfigOC.Pulse = 500;
  sConfigOC.OCPolarity = TIM_OCPOLARITY_HIGH;
  sConfigOC.OCFastMode = TIM_OCFAST_DISABLE;
  if (HAL_TIM_PWM_ConfigChannel(&htim2, &sConfigOC, TIM_CHANNEL_1) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN TIM2_Init 2 */

  /* USER CODE END TIM2_Init 2 */
  HAL_TIM_MspPostInit(&htim2);

}

/**
  * @brief TIM5 Initialization Function
  * @param None
  * @retval None
  */
static void MX_TIM5_Init(void)
{

  /* USER CODE BEGIN TIM5_Init 0 */

  /* USER CODE END TIM5_Init 0 */

  TIM_ClockConfigTypeDef sClockSourceConfig = {0};
  TIM_MasterConfigTypeDef sMasterConfig = {0};
  TIM_IC_InitTypeDef sConfigIC = {0};

  /* USER CODE BEGIN TIM5_Init 1 */

  /* USER CODE END TIM5_Init 1 */
  htim5.Instance = TIM5;
  htim5.Init.Prescaler = 0;
  htim5.Init.CounterMode = TIM_COUNTERMODE_UP;
  htim5.Init.Period = 4294967295;
  htim5.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
  htim5.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
  if (HAL_TIM_Base_Init(&htim5) != HAL_OK)
  {
    Error_Handler();
  }
  sClockSourceConfig.ClockSource = TIM_CLOCKSOURCE_INTERNAL;
  if (HAL_TIM_ConfigClockSource(&htim5, &sClockSourceConfig) != HAL_OK)
  {
    Error_Handler();
  }
  if (HAL_TIM_IC_Init(&htim5) != HAL_OK)
  {
    Error_Handler();
  }
  sMasterConfig.MasterOutputTrigger = TIM_TRGO_RESET;
  sMasterConfig.MasterSlaveMode = TIM_MASTERSLAVEMODE_DISABLE;
  if (HAL_TIMEx_MasterConfigSynchronization(&htim5, &sMasterConfig) != HAL_OK)
  {
    Error_Handler();
  }
  sConfigIC.ICPolarity = TIM_INPUTCHANNELPOLARITY_RISING;
  sConfigIC.ICSelection = TIM_ICSELECTION_DIRECTTI;
  sConfigIC.ICPrescaler = TIM_ICPSC_DIV1;
  sConfigIC.ICFilter = 0;
  if (HAL_TIM_IC_ConfigChannel(&htim5, &sConfigIC, TIM_CHANNEL_1) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN TIM5_Init 2 */

  /* USER CODE END TIM5_Init 2 */

}

/**
  * @brief USART2 Initialization Function
  * @param None
  * @retval None
  */
static void MX_USART2_UART_Init(void)
{

  /* USER CODE BEGIN USART2_Init 0 */

  /* USER CODE END USART2_Init 0 */

  /* USER CODE BEGIN USART2_Init 1 */

  /* USER CODE END USART2_Init 1 */
  huart2.Instance = USART2;
  huart2.Init.BaudRate = 115200;
  huart2.Init.WordLength = UART_WORDLENGTH_8B;
  huart2.Init.StopBits = UART_STOPBITS_1;
  huart2.Init.Parity = UART_PARITY_NONE;
  huart2.Init.Mode = UART_MODE_TX_RX;
  huart2.Init.HwFlowCtl = UART_HWCONTROL_NONE;
  huart2.Init.OverSampling = UART_OVERSAMPLING_16;
  if (HAL_UART_Init(&huart2) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN USART2_Init 2 */

  /* USER CODE END USART2_Init 2 */

}

/**
  * Enable DMA controller clock
  */
static void MX_DMA_Init(void)
{

  /* DMA controller clock enable */
  __HAL_RCC_DMA1_CLK_ENABLE();

  /* DMA interrupt init */
  /* DMA1_Stream2_IRQn interrupt configuration */
  HAL_NVIC_SetPriority(DMA1_Stream2_IRQn, 0, 0);
  HAL_NVIC_EnableIRQ(DMA1_Stream2_IRQn);
  /* DMA1_Stream5_IRQn interrupt configuration */
  HAL_NVIC_SetPriority(DMA1_Stream5_IRQn, 0, 0);
  HAL_NVIC_EnableIRQ(DMA1_Stream5_IRQn);

}

/**
  * @brief GPIO Initialization Function
  * @param None
  * @retval None
  */
static void MX_GPIO_Init(void)
{
  /* USER CODE BEGIN MX_GPIO_Init_1 */

  /* USER CODE END MX_GPIO_Init_1 */

  /* GPIO Ports Clock Enable */
  __HAL_RCC_GPIOA_CLK_ENABLE();

  /* USER CODE BEGIN MX_GPIO_Init_2 */

  /* USER CODE END MX_GPIO_Init_2 */
}

/* USER CODE BEGIN 4 */
// Interrupt approach not used for now.
//void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart)
//{
//    const uint8_t reply2[] = "firing callback\r\n";
//    HAL_UART_Transmit(&huart2, (uint8_t*)reply2,
//                      sizeof(reply2) - 1, HAL_MAX_DELAY);
//
//    if (huart->Instance == USART2)
//    {
//        if (rx_char == '\r' || rx_char == '\n')
//        {
//            rx_buffer[rx_index] = '\0';
//
//            const uint8_t reply[] = "Message received\r\n";
//            HAL_UART_Transmit(&huart2, (uint8_t*)reply,
//                              sizeof(reply) - 1, HAL_MAX_DELAY);
//
//            rx_index = 0;
//        }
//        else if (rx_index < RX_BUFFER_SIZE - 1)
//        {
//            rx_buffer[rx_index++] = rx_char;
//        }
//
//        HAL_UART_Receive_IT(&huart2, &rx_char, 1);
//    }
//}

void Generate_Triangle_Wave(void)
{
    uint16_t half_buffer = DAC_BUFFER_SIZE / 2;

    for (uint32_t i = 0; i < DAC_BUFFER_SIZE; i++)
    {
        if (i < half_buffer)
            dac_triangle[i] = (i * 4095U) / (half_buffer - 1);
        else
            dac_triangle[i] = ((DAC_BUFFER_SIZE - 1 - i) * 4095U)
                              / (half_buffer - 1);
    }
}

void Process_UART_Command(char *command)
{

	// ftrigger = base clock / (prescaler + 1) (period + 1)
// PWM freq is 270
    if (strncmp(command, "PRESCALER=", 10) == 0)
    {
        uint32_t value = atoi(command + 10);

        __HAL_TIM_SET_PRESCALER(&htim2, value);
        __HAL_TIM_SET_COUNTER(&htim2, 0);

        const char reply[] = "Prescaler updated\r\n";
        HAL_UART_Transmit(&huart2, (uint8_t*)reply, strlen(reply), HAL_MAX_DELAY);
    }

    else if (strncmp(command, "PERIOD=", 7) == 0)
    {
        uint32_t value = atoi(command + 7);

        if (value < 2 || value > 65535)
            return;

        __HAL_TIM_SET_AUTORELOAD(&htim2, value - 1);
        __HAL_TIM_SET_COMPARE(&htim2, TIM_CHANNEL_1, value / 2);
        __HAL_TIM_SET_COUNTER(&htim2, 0);

        HAL_TIM_GenerateEvent(&htim2, TIM_EVENTSOURCE_UPDATE);

        const char reply[] = "Period and duty cycle updated\r\n";
        HAL_UART_Transmit(&huart2, (uint8_t*)reply, strlen(reply), HAL_MAX_DELAY);
    }

    else
    {
        const char reply[] = "Unknown command\r\n";
        HAL_UART_Transmit(&huart2, (uint8_t*)reply, strlen(reply), HAL_MAX_DELAY);
    }
}

void Update_TIM2(uint32_t prescaler, uint32_t period)
{
    __HAL_TIM_SET_PRESCALER(&htim2, prescaler);
    __HAL_TIM_SET_AUTORELOAD(&htim2, period);

    __HAL_TIM_SET_COUNTER(&htim2, 0);
}

void Print_PCLK1_Frequency(void)
{
    char msg[64];

    snprintf(msg, sizeof(msg),
             "PCLK1 Frequency: %lu Hz\r\n",
             HAL_RCC_GetPCLK1Freq());


    HAL_UART_Transmit(&huart2, (uint8_t*)msg,
                      strlen(msg), HAL_MAX_DELAY);


    char msg2[80];

    snprintf(msg2, sizeof(msg2),
             "PSC=%lu ARR=%lu\r\n",
             (unsigned long)TIM2->PSC,
             (unsigned long)TIM2->ARR);

    HAL_UART_Transmit(&huart2, (uint8_t*)msg2,
                      strlen(msg2), HAL_MAX_DELAY);

}
/* USER CODE END 4 */

/**
  * @brief  This function is executed in case of error occurrence.
  * @retval None
  */
void Error_Handler(void)
{
  /* USER CODE BEGIN Error_Handler_Debug */
  /* User can add his own implementation to report the HAL error return state */
  __disable_irq();
  while (1)
  {
  }
  /* USER CODE END Error_Handler_Debug */
}
#ifdef USE_FULL_ASSERT
/**
  * @brief  Reports the name of the source file and the source line number
  *         where the assert_param error has occurred.
  * @param  file: pointer to the source file name
  * @param  line: assert_param error line source number
  * @retval None
  */
void assert_failed(uint8_t *file, uint32_t line)
{
  /* USER CODE BEGIN 6 */
  /* User can add his own implementation to report the file name and line number,
     ex: printf("Wrong parameters value: file %s on line %d\r\n", file, line) */
  /* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */
