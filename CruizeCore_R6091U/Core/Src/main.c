/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Main program body
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2025 STMicroelectronics.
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

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include <string.h> // Required for memcpy and strlen
#include <stdio.h>  // Required for sprintf to format strings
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
UART_HandleTypeDef huart1;

/* USER CODE BEGIN PV */
#define HEADER_BYTE_1    0xAA
#define HEADER_BYTE_2    0x55
#define PACKET_ID_VAL    0x20
#define PAYLOAD_LEN_VAL  0x12 // 18 bytes
#define FULL_PACKET_LEN  (2 + 1 + 1 + PAYLOAD_LEN_VAL + 1) // 23

typedef enum {
    STATE_WAIT_HEADER_1,
    STATE_WAIT_HEADER_2,
    STATE_RECEIVE_PACKET
} RxState;

volatile uint8_t rx_byte;
volatile RxState rx_state = STATE_WAIT_HEADER_1;
volatile uint8_t packet_buffer[FULL_PACKET_LEN];
volatile uint8_t packet_index = 0;
volatile uint8_t packet_ready_flag = 0;
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_USART1_UART_Init(void);
/* USER CODE BEGIN PFP */
void Process_IMU_Packet(void);
void UART_Transmit_String(const char* str);
void Error_Handler(void);

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */
void Process_IMU_Packet(void) {
    char temp_buffer[100];

    uint8_t received_id  = packet_buffer[2];
    uint8_t received_len = packet_buffer[3];

    if (received_id != PACKET_ID_VAL || received_len != PAYLOAD_LEN_VAL) {
        int n = snprintf(temp_buffer, sizeof(temp_buffer),
                         "[ERROR] Invalid Header. Got ID: 0x%02X, Len: 0x%02X\r\n",
                         received_id, received_len);
        HAL_UART_Transmit(&huart1, (uint8_t*)temp_buffer, n, HAL_MAX_DELAY);
        return;
    }

    uint8_t received_checksum = packet_buffer[FULL_PACKET_LEN - 1];
    uint16_t sum = 0;
    for (int i = 2; i < FULL_PACKET_LEN - 1; i++) {
        sum += packet_buffer[i];
    }
    uint8_t calculated_checksum = (uint8_t)(sum & 0xFF);

    if (calculated_checksum != received_checksum) {
        int n = snprintf(temp_buffer, sizeof(temp_buffer),
                         "[ERROR] Checksum Mismatch. Calc: 0x%02X, Recv: 0x%02X\r\n",
                         calculated_checksum, received_checksum);
        HAL_UART_Transmit(&huart1, (uint8_t*)temp_buffer, n, HAL_MAX_DELAY);
        return;
    }

    int16_t raw_values[9];
    memcpy((void*)raw_values, (const void*)&packet_buffer[4], PAYLOAD_LEN_VAL);

    float rate_x  = raw_values[0] / 100.0f;
    float rate_y  = raw_values[1] / 100.0f;
    float rate_z  = raw_values[2] / 100.0f;
    float angle_x = raw_values[3] / 100.0f;
    float angle_y = raw_values[4] / 100.0f;
    float angle_z = raw_values[5] / 100.0f;
    float accel_x = raw_values[6] / 1000.0f;
    float accel_y = raw_values[7] / 1000.0f;
    float accel_z = raw_values[8] / 1000.0f;

    char echo_buffer[200];
    int len = snprintf(echo_buffer, sizeof(echo_buffer),
        "[OK] Rate:%.2f,%.2f,%.2f | Ang:%.2f,%.2f,%.2f | Acc:%.3f,%.3f,%.3f\r\n",
        rate_x, rate_y, rate_z, angle_x, angle_y, angle_z, accel_x, accel_y, accel_z);

    HAL_UART_Transmit(&huart1, (uint8_t*)echo_buffer, len, HAL_MAX_DELAY);
}

void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart)
{
    if (huart->Instance != USART1) return;

    switch (rx_state) {
        case STATE_WAIT_HEADER_1:
            if (rx_byte == HEADER_BYTE_1) {
                packet_buffer[0] = rx_byte;
                packet_index = 1;
                rx_state = STATE_WAIT_HEADER_2;
            }
            break;

        case STATE_WAIT_HEADER_2:
            if (rx_byte == HEADER_BYTE_2) {
                packet_buffer[1] = rx_byte;
                packet_index = 2;
                rx_state = STATE_RECEIVE_PACKET;
            } else {
                // stay looking for first header byte
                rx_state = STATE_WAIT_HEADER_1;
                packet_index = 0;
            }
            break;

        case STATE_RECEIVE_PACKET:
            if (packet_index < FULL_PACKET_LEN) {
                packet_buffer[packet_index++] = rx_byte;
                if (packet_index >= FULL_PACKET_LEN) {
                    packet_ready_flag = 1;
                    rx_state = STATE_WAIT_HEADER_1;
                    packet_index = 0; // ready for next frame
                }
            } else {
                // Safety: reset if we ever overrun
                rx_state = STATE_WAIT_HEADER_1;
                packet_index = 0;
            }
            break;

        default:
            rx_state = STATE_WAIT_HEADER_1;
            packet_index = 0;
            break;
    }

    HAL_UART_Receive_IT(&huart1, (uint8_t*)&rx_byte, 1);
}

void UART_Transmit_String(const char* str) {
    HAL_UART_Transmit(&huart1, (uint8_t*)str, strlen(str), HAL_MAX_DELAY);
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
  MX_USART1_UART_Init();
  /* USER CODE BEGIN 2 */
  if(HAL_UART_Receive_IT(&huart1, (uint8_t*)&rx_byte, 1) != HAL_OK) {
        Error_Handler();
    }

    /* Send a startup message to the PC to confirm the board is running */
    UART_Transmit_String("[BOOT] STM32 IMU Echo Firmware Ready.\r\n");
  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
	  /* The main loop does nothing but check if the interrupt handler
	       * has signaled that a full, valid packet has been received. */
	      if (packet_ready_flag) {
	          Process_IMU_Packet();
	          packet_ready_flag = 0; // Reset the flag after processing the packet
	      }
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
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

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE;
  RCC_OscInitStruct.HSEState = RCC_HSE_ON;
  RCC_OscInitStruct.HSEPredivValue = RCC_HSE_PREDIV_DIV1;
  RCC_OscInitStruct.HSIState = RCC_HSI_ON;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;
  RCC_OscInitStruct.PLL.PLLMUL = RCC_PLL_MUL9;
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
  * @brief USART1 Initialization Function
  * @param None
  * @retval None
  */
static void MX_USART1_UART_Init(void)
{

  /* USER CODE BEGIN USART1_Init 0 */

  /* USER CODE END USART1_Init 0 */

  /* USER CODE BEGIN USART1_Init 1 */

  /* USER CODE END USART1_Init 1 */
  huart1.Instance = USART1;
  huart1.Init.BaudRate = 115200;
  huart1.Init.WordLength = UART_WORDLENGTH_8B;
  huart1.Init.StopBits = UART_STOPBITS_1;
  huart1.Init.Parity = UART_PARITY_NONE;
  huart1.Init.Mode = UART_MODE_TX_RX;
  huart1.Init.HwFlowCtl = UART_HWCONTROL_NONE;
  huart1.Init.OverSampling = UART_OVERSAMPLING_16;
  if (HAL_UART_Init(&huart1) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN USART1_Init 2 */

  /* USER CODE END USART1_Init 2 */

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
  __HAL_RCC_GPIOD_CLK_ENABLE();
  __HAL_RCC_GPIOA_CLK_ENABLE();

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(GPIOC, GPIO_PIN_13, GPIO_PIN_RESET);

  /*Configure GPIO pin : PC13 */
  GPIO_InitStruct.Pin = GPIO_PIN_13;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOC, &GPIO_InitStruct);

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
	    // Toggle the LED on PC13 rapidly to indicate a hard error
	    HAL_GPIO_TogglePin(GPIOC, GPIO_PIN_13);
	    HAL_Delay(100); // Blink every 100m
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
