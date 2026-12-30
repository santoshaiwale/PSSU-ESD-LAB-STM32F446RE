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
/*
 * Copyright (c) 2026
 * Author: Santosh Aiwale
 * Company: Smartedgeio systemes
 * Contact: +91 8698697757
 * Website: www.smartedgeio.com
 * Email: info@smartedgeio.com
 */
/* USER CODE END Header */
/* Includes ------------------------------------------------------------------*/
#include "main.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "../../MachineLearning/gesture_ai.h"
#include <stdio.h>

/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
#define MPU6500_ADDRESS (0x68U << 1)
#define MPU6500_WHO_AM_I_REGISTER 0x75U
#define MPU6500_WHO_AM_I_VALUE 0x70U
#define MPU6500_PWR_MGMT_1_REGISTER 0x6BU
#define MPU6500_PWR_MGMT_2_REGISTER 0x6CU
#define MPU6500_ACCEL_CONFIG_REGISTER 0x1CU
#define MPU6500_ACCEL_XOUT_H_REGISTER 0x3BU
#define MPU6500_COUNTS_PER_G 16384L
#define GESTURE_SAMPLE_INTERVAL_MS 16U
#define GESTURE_CONFIDENCE_THRESHOLD 0.70f

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
I2C_HandleTypeDef hi2c1;

UART_HandleTypeDef huart2;

/* USER CODE BEGIN PV */
static uint8_t mpu6500_test_pass;
static HAL_StatusTypeDef mpu6500_init_status = HAL_BUSY;
static float gesture_samples[GESTURE_AI_INPUT_SIZE];
static GestureAI_Result gesture_result;

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_USART2_UART_Init(void);
static void MX_I2C1_Init(void);
/* USER CODE BEGIN PFP */
static void MPU6500_CommunicationTest(void);
static HAL_StatusTypeDef MPU6500_AccelerometerInit(void);
static HAL_StatusTypeDef MPU6500_ReadAcceleration(float *acceleration);
static HAL_StatusTypeDef MPU6500_CollectGestureWindow(void);
static void GestureAI_Report(void);

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */
static void UART_Write(const char *message, uint16_t length)
{
  if (message != NULL && length > 0U)
  {
    (void)HAL_UART_Transmit(&huart2, (uint8_t *)message, length, 1000U);
  }
}

static void MPU6500_CommunicationTest(void)
{
  uint8_t who_am_i = 0U;
  char message[96];
  int length;
  HAL_StatusTypeDef status = HAL_I2C_Mem_Read(&hi2c1, MPU6500_ADDRESS,
      MPU6500_WHO_AM_I_REGISTER, I2C_MEMADD_SIZE_8BIT, &who_am_i, 1U, 100U);

  mpu6500_test_pass = (status == HAL_OK && who_am_i == MPU6500_WHO_AM_I_VALUE);
  if (status == HAL_OK)
  {
    length = snprintf(message, sizeof(message),
        "MPU6500 0x68: WHO_AM_I=0x%02X %s\r\n",
        (unsigned int)who_am_i,
        mpu6500_test_pass ? "PASS" : "UNEXPECTED ID");
  }
  else
  {
    length = snprintf(message, sizeof(message),
        "MPU6500 0x68: I2C read failed, HAL status=%u\r\n",
        (unsigned int)status);
  }

  if (length > 0 && (size_t)length < sizeof(message))
  {
    UART_Write(message, (uint16_t)length);
  }
}

static HAL_StatusTypeDef MPU6500_AccelerometerInit(void)
{
  uint8_t value = 0x01U;
  HAL_StatusTypeDef status = HAL_I2C_Mem_Write(&hi2c1, MPU6500_ADDRESS,
      MPU6500_PWR_MGMT_1_REGISTER, I2C_MEMADD_SIZE_8BIT, &value, 1U, 100U);
  if (status != HAL_OK)
  {
    return status;
  }

  HAL_Delay(100U);
  value = 0x07U;
  status = HAL_I2C_Mem_Write(&hi2c1, MPU6500_ADDRESS,
      MPU6500_PWR_MGMT_2_REGISTER, I2C_MEMADD_SIZE_8BIT, &value, 1U, 100U);
  if (status != HAL_OK)
  {
    return status;
  }

  value = 0x00U;
  status = HAL_I2C_Mem_Write(&hi2c1, MPU6500_ADDRESS,
      MPU6500_ACCEL_CONFIG_REGISTER, I2C_MEMADD_SIZE_8BIT, &value, 1U, 100U);
  HAL_Delay(20U);
  return status;
}

static HAL_StatusTypeDef MPU6500_ReadAcceleration(float *acceleration)
{
  uint8_t data[6];
  HAL_StatusTypeDef status = HAL_I2C_Mem_Read(&hi2c1, MPU6500_ADDRESS,
      MPU6500_ACCEL_XOUT_H_REGISTER, I2C_MEMADD_SIZE_8BIT,
      data, sizeof(data), 10U);
  if (status != HAL_OK)
  {
    return status;
  }

  for (uint32_t axis = 0U; axis < GESTURE_AI_AXIS_COUNT; axis++)
  {
    uint16_t bits = ((uint16_t)data[axis * 2U] << 8U) |
                    (uint16_t)data[axis * 2U + 1U];
    int32_t raw = (bits >= 32768U) ? ((int32_t)bits - 65536L) : (int32_t)bits;
    acceleration[axis] = (float)raw * 9.80665f / (float)MPU6500_COUNTS_PER_G;
  }

  return HAL_OK;
}

static HAL_StatusTypeDef MPU6500_CollectGestureWindow(void)
{
  uint32_t start = HAL_GetTick();

  for (uint32_t sample = 0U; sample < GESTURE_AI_SAMPLE_COUNT; sample++)
  {
    uint32_t target = sample * GESTURE_SAMPLE_INTERVAL_MS;
    while ((uint32_t)(HAL_GetTick() - start) < target)
    {
      HAL_Delay(1U);
    }

    if ((uint32_t)(HAL_GetTick() - start) >= target + GESTURE_SAMPLE_INTERVAL_MS)
    {
      return HAL_TIMEOUT;
    }

    HAL_StatusTypeDef status = MPU6500_ReadAcceleration(
        &gesture_samples[sample * GESTURE_AI_AXIS_COUNT]);
    if (status != HAL_OK)
    {
      return status;
    }

    if ((uint32_t)(HAL_GetTick() - start) >= target + GESTURE_SAMPLE_INTERVAL_MS)
    {
      return HAL_TIMEOUT;
    }
  }

  return HAL_OK;
}

static void GestureAI_Report(void)
{
  char message[256];
  int length;
  int status = GestureAI_Run(gesture_samples, GESTURE_AI_INPUT_SIZE, &gesture_result);

  if (status != 0)
  {
    length = snprintf(message, sizeof(message),
        "Gesture inference failed, status=%d\r\n", status);
  }
  else if (gesture_result.label == NULL ||
           !(gesture_result.confidence >= 0.0f && gesture_result.confidence <= 1.0f))
  {
    length = snprintf(message, sizeof(message), "Invalid gesture result\r\n");
  }
  else
  {
    unsigned int scores[GESTURE_AI_CLASS_COUNT];
    uint8_t valid_scores = 1U;

    for (uint32_t index = 0U; index < GESTURE_AI_CLASS_COUNT; index++)
    {
      float score = gesture_result.class_scores[index];
      if (gesture_result.class_labels[index] == NULL || !(score >= 0.0f && score <= 1.0f))
      {
        valid_scores = 0U;
        break;
      }
      scores[index] = (unsigned int)(score * 1000.0f + 0.5f);
    }

    if (!valid_scores)
    {
      length = snprintf(message, sizeof(message), "Invalid gesture scores\r\n");
    }
    else
    {
      unsigned int confidence = (unsigned int)(gesture_result.confidence * 1000.0f + 0.5f);
      length = snprintf(message, sizeof(message),
          "Gesture: %s%s (%u.%u%%) | %s=%u.%u%% %s=%u.%u%% %s=%u.%u%% %s=%u.%u%%\r\n",
          gesture_result.confidence < GESTURE_CONFIDENCE_THRESHOLD ? "uncertain, best: " : "",
          gesture_result.label, confidence / 10U, confidence % 10U,
          gesture_result.class_labels[0], scores[0] / 10U, scores[0] % 10U,
          gesture_result.class_labels[1], scores[1] / 10U, scores[1] % 10U,
          gesture_result.class_labels[2], scores[2] / 10U, scores[2] % 10U,
          gesture_result.class_labels[3], scores[3] / 10U, scores[3] % 10U);
    }
  }

  if (length > 0 && (size_t)length < sizeof(message))
  {
    UART_Write(message, (uint16_t)length);
  }
}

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
  MX_USART2_UART_Init();
  MX_I2C1_Init();
  /* USER CODE BEGIN 2 */
  HAL_Delay(100U);
  MPU6500_CommunicationTest();
  if (mpu6500_test_pass != 0U)
  {
    mpu6500_init_status = MPU6500_AccelerometerInit();
  }
  else
  {
    mpu6500_init_status = HAL_ERROR;
  }

  if (mpu6500_init_status == HAL_OK)
  {
    static const char ready_message[] =
        "TinyML F446RE ready; sampling at 62.5 Hz\r\n";
    GestureAI_Init();
    UART_Write(ready_message, (uint16_t)(sizeof(ready_message) - 1U));
  }
  else
  {
    char message[80];
    int length = snprintf(message, sizeof(message),
        "MPU6500 initialization failed, HAL status=%u\r\n",
        (unsigned int)mpu6500_init_status);
    if (length > 0 && (size_t)length < sizeof(message))
    {
      UART_Write(message, (uint16_t)length);
    }
  }

  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
    if (mpu6500_init_status == HAL_OK)
    {
      HAL_StatusTypeDef status = MPU6500_CollectGestureWindow();
      if (status == HAL_OK)
      {
        GestureAI_Report();
      }
      else
      {
        char message[80];
        int length = snprintf(message, sizeof(message),
            "Gesture window discarded, HAL status=%u\r\n", (unsigned int)status);
        if (length > 0 && (size_t)length < sizeof(message))
        {
          UART_Write(message, (uint16_t)length);
        }
      }
    }
    else
    {
      HAL_Delay(1000U);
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
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSI;
  RCC_OscInitStruct.PLL.PLLM = 16;
  RCC_OscInitStruct.PLL.PLLN = 336;
  RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV4;
  RCC_OscInitStruct.PLL.PLLQ = 2;
  RCC_OscInitStruct.PLL.PLLR = 2;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV2;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_2) != HAL_OK)
  {
    Error_Handler();
  }
}

/**
  * @brief I2C1 Initialization Function
  * @param None
  * @retval None
  */
static void MX_I2C1_Init(void)
{

  /* USER CODE BEGIN I2C1_Init 0 */

  /* USER CODE END I2C1_Init 0 */

  /* USER CODE BEGIN I2C1_Init 1 */

  /* USER CODE END I2C1_Init 1 */
  hi2c1.Instance = I2C1;
  hi2c1.Init.ClockSpeed = 100000;
  hi2c1.Init.DutyCycle = I2C_DUTYCYCLE_2;
  hi2c1.Init.OwnAddress1 = 0;
  hi2c1.Init.AddressingMode = I2C_ADDRESSINGMODE_7BIT;
  hi2c1.Init.DualAddressMode = I2C_DUALADDRESS_DISABLE;
  hi2c1.Init.OwnAddress2 = 0;
  hi2c1.Init.GeneralCallMode = I2C_GENERALCALL_DISABLE;
  hi2c1.Init.NoStretchMode = I2C_NOSTRETCH_DISABLE;
  if (HAL_I2C_Init(&hi2c1) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN I2C1_Init 2 */

  /* USER CODE END I2C1_Init 2 */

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
  * @brief GPIO Initialization Function
  * @param None
  * @retval None
  */
static void MX_GPIO_Init(void)
{
  GPIO_InitTypeDef GPIO_InitStruct = {0};
/* USER CODE BEGIN MX_GPIO_Init_1 */
/* USER CODE END MX_GPIO_Init_1 */

  /* GPIO Ports Clock Enable */
  __HAL_RCC_GPIOC_CLK_ENABLE();
  __HAL_RCC_GPIOH_CLK_ENABLE();
  __HAL_RCC_GPIOA_CLK_ENABLE();
  __HAL_RCC_GPIOB_CLK_ENABLE();

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(LD2_GPIO_Port, LD2_Pin, GPIO_PIN_RESET);

  /*Configure GPIO pin : B1_Pin */
  GPIO_InitStruct.Pin = B1_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_IT_FALLING;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(B1_GPIO_Port, &GPIO_InitStruct);

  /*Configure GPIO pin : LD2_Pin */
  GPIO_InitStruct.Pin = LD2_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(LD2_GPIO_Port, &GPIO_InitStruct);

/* USER CODE BEGIN MX_GPIO_Init_2 */
/* USER CODE END MX_GPIO_Init_2 */
}

/* USER CODE BEGIN 4 */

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

#ifdef  USE_FULL_ASSERT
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
