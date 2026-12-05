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

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "schema_registry.h"
#include "framer.h"
#include "aggregator.h"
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
ADC_HandleTypeDef hadc1;

TIM_HandleTypeDef htim1;

UART_HandleTypeDef huart1;

/* USER CODE BEGIN PV */

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_ADC1_Init(void);
static void MX_TIM1_Init(void);
static void MX_USART1_UART_Init(void);
/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */
// 1. Microsecond delay using free-running TIM1 (does NOT reset timer counter)
void delay_us(uint16_t us) {
    uint16_t start = (uint16_t)__HAL_TIM_GET_COUNTER(&htim1);
    while ((uint16_t)(__HAL_TIM_GET_COUNTER(&htim1) - start) < us);
}

typedef struct {
    float temp;
    float hum;
    bool valid;
} dht_result_t;

// Helper to flip DHT22 pin direction for 1-wire comms
void set_dht22_pin_output(void) {
    GPIO_InitTypeDef GPIO_InitStruct = {0};
    GPIO_InitStruct.Pin = DHT22_DATA_Pin;
    GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_OD;
    GPIO_InitStruct.Pull = GPIO_PULLUP;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_HIGH;
    HAL_GPIO_Init(DHT22_DATA_GPIO_Port, &GPIO_InitStruct);
}
void set_dht22_pin_input(void) {
    GPIO_InitTypeDef GPIO_InitStruct = {0};
    GPIO_InitStruct.Pin = DHT22_DATA_Pin;
    GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
    GPIO_InitStruct.Pull = GPIO_PULLUP;
    HAL_GPIO_Init(DHT22_DATA_GPIO_Port, &GPIO_InitStruct);
}

// 2. Read DHT22
dht_result_t read_dht22(void) {
    dht_result_t res = {0.0f, 0.0f, false};
    uint8_t data[5] = {0, 0, 0, 0, 0};
    
    // MCU pulls low for 2ms start pulse
    set_dht22_pin_output();
    HAL_GPIO_WritePin(DHT22_DATA_GPIO_Port, DHT22_DATA_Pin, GPIO_PIN_RESET);
    delay_us(2000); 
    
    // MCU releases and waits for sensor response
    HAL_GPIO_WritePin(DHT22_DATA_GPIO_Port, DHT22_DATA_Pin, GPIO_PIN_SET);
    delay_us(30);
    set_dht22_pin_input();
    
    // Sensor response: wait for low (~80us)
    uint16_t t_start = (uint16_t)__HAL_TIM_GET_COUNTER(&htim1);
    while (HAL_GPIO_ReadPin(DHT22_DATA_GPIO_Port, DHT22_DATA_Pin) == GPIO_PIN_SET) {
        if ((uint16_t)(__HAL_TIM_GET_COUNTER(&htim1) - t_start) > 100) return res;
    }
    // Sensor response: wait for high (~80us)
    t_start = (uint16_t)__HAL_TIM_GET_COUNTER(&htim1);
    while (HAL_GPIO_ReadPin(DHT22_DATA_GPIO_Port, DHT22_DATA_Pin) == GPIO_PIN_RESET) {
        if ((uint16_t)(__HAL_TIM_GET_COUNTER(&htim1) - t_start) > 100) return res;
    }
    // Sensor response: wait for low (start of data)
    t_start = (uint16_t)__HAL_TIM_GET_COUNTER(&htim1);
    while (HAL_GPIO_ReadPin(DHT22_DATA_GPIO_Port, DHT22_DATA_Pin) == GPIO_PIN_SET) {
        if ((uint16_t)(__HAL_TIM_GET_COUNTER(&htim1) - t_start) > 100) return res;
    }
    
    // Read 40 bits
    for (int i = 0; i < 40; i++) {
        // Wait for bit start (50us low pulse to end)
        t_start = (uint16_t)__HAL_TIM_GET_COUNTER(&htim1);
        while (HAL_GPIO_ReadPin(DHT22_DATA_GPIO_Port, DHT22_DATA_Pin) == GPIO_PIN_RESET) {
            if ((uint16_t)(__HAL_TIM_GET_COUNTER(&htim1) - t_start) > 100) return res;
        }
        
        // Measure high pulse width (26-28us = '0', 70us = '1')
        t_start = (uint16_t)__HAL_TIM_GET_COUNTER(&htim1);
        while (HAL_GPIO_ReadPin(DHT22_DATA_GPIO_Port, DHT22_DATA_Pin) == GPIO_PIN_SET) {
            if ((uint16_t)(__HAL_TIM_GET_COUNTER(&htim1) - t_start) > 100) return res;
        }
        uint16_t width = (uint16_t)(__HAL_TIM_GET_COUNTER(&htim1) - t_start);
        
        if (width > 40) {
            data[i / 8] |= (1 << (7 - (i % 8)));
        }
    }
    
    // Verify Checksum and ensure non-all-zero data
    uint8_t checksum = (data[0] + data[1] + data[2] + data[3]) & 0xFF;
    if (data[4] == checksum && (data[0] | data[1] | data[2] | data[3]) != 0) {
        res.hum = (float)((data[0] << 8) | data[1]) / 10.0f;
        res.temp = (float)(((data[2] & 0x7F) << 8) | data[3]) / 10.0f;
        if (data[2] & 0x80) res.temp = -res.temp;
        res.valid = true;
    }
    return res;
}

#define RING_BUFFER_SIZE 20
#define SHED_HIGH_WATERMARK 16
#define SHED_LOW_WATERMARK 10

typedef enum {
    MODE_FULL = 0,
    MODE_DEGRADED = 1
} IngressMode;

typedef struct {
    uint8_t schema_id;
    uint32_t timestamp;
    union {
        float value_f;
        int32_t value_i;
    };
} SensorRawItem;

SensorRawItem ring_buffer[RING_BUFFER_SIZE];
volatile int head = 0;
volatile int tail = 0;
volatile int buf_used = 0;

IngressMode current_mode = MODE_FULL;
uint32_t shed_count = 0;
uint32_t ovf_count = 0;
uint32_t junk_count = 0;

volatile bool tx_busy = false;
uint8_t tx_buf[FRAME_FIXED_COBS_BUF];

void HAL_UART_TxCpltCallback(UART_HandleTypeDef *huart) {
    if (huart->Instance == USART1) {
        tx_busy = false;
    }
}

// Thread-safe ring buffer push
bool rb_push(uint8_t schema_id, uint32_t timestamp, float val_f, int32_t val_i) {
    __disable_irq(); // Protect shared variables
    if (current_mode == MODE_FULL && buf_used >= SHED_HIGH_WATERMARK) {
        current_mode = MODE_DEGRADED;
    } else if (current_mode == MODE_DEGRADED && buf_used <= SHED_LOW_WATERMARK) {
        current_mode = MODE_FULL;
    }

    if (current_mode == MODE_DEGRADED) {
        shed_count++;
        __enable_irq();
        return false; // Load shed!
    }

    if (buf_used >= RING_BUFFER_SIZE) {
        ovf_count++;
        __enable_irq();
        return false; // Overflow panic!
    }

    ring_buffer[head].schema_id = schema_id;
    ring_buffer[head].timestamp = timestamp;
    ring_buffer[head].value_f = val_f; // We are only doing floats (DHT Temp/Hum)
    
    head = (head + 1) % RING_BUFFER_SIZE;
    buf_used++;
    __enable_irq();
    return true;
}

bool rb_pop(SensorRawItem *item) {
    __disable_irq();
    if (buf_used == 0) {
        __enable_irq();
        return false;
    }
    *item = ring_buffer[tail];
    tail = (tail + 1) % RING_BUFFER_SIZE;
    buf_used--;
    __enable_irq();
    return true;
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
  MX_ADC1_Init();
  MX_TIM1_Init();
  MX_USART1_UART_Init();
  /* USER CODE BEGIN 2 */
  HAL_TIM_Base_Start(&htim1); 
  registry_init();             

  // Initialize Aggregators
  FloatAggState temp_agg = {0};
  FloatAggState hum_agg = {0};
  agg_float_reset(&temp_agg);
  agg_float_reset(&hum_agg);

  uint16_t seq = 0;
  uint32_t last_dht_read = 0;

  // Send Boot Frame to host so receiver.py knows we restarted
  boot_frame_t boot;
  frame_pack_boot(&boot, 0x1234); 
  uint8_t cobs_buf[FRAME_BOOT_COBS_BUF];
  size_t cobs_len;
  cobs_encode((uint8_t*)&boot, sizeof(boot), cobs_buf, sizeof(cobs_buf), &cobs_len);
  HAL_UART_Transmit(&huart1, cobs_buf, cobs_len, 100);
  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
      uint32_t now = HAL_GetTick();

      // 1. Poll DHT22 every 2 seconds (Produces Temp AND Humidity)
      if (now - last_dht_read >= 2000) {
          last_dht_read = now;
          dht_result_t result = read_dht22(); 
          
          if (result.valid) {
              // Push Temperature and Humidity into the Ring Buffer!
              rb_push(SCHEMA_ID_DHT22_TEMP, now, result.temp, 0);
              rb_push(SCHEMA_ID_DHT22_HUM, now, result.hum, 0);
          }
      }

      // 2. Consumer Logic: Empty the buffer if UART is free
      if (!tx_busy) {
          SensorRawItem item;
          if (rb_pop(&item)) {
              // Validate
              SensorSchema* schema = registry_get(item.schema_id);
              ValidationResult v_res = schema_validate(schema, &item.value_f, item.timestamp);

              if (v_res == VALID_OK) {
                  AggResult agg;
                  if (item.schema_id == SCHEMA_ID_DHT22_TEMP) {
                      agg = agg_float_push(&temp_agg, item.value_f);
                  } else {
                      agg = agg_float_push(&hum_agg, item.value_f);
                  }

                  if (agg.window_full) {
                      sensor_frame_fixed_t frame;
                      frame_pack_fixed(&frame, item.schema_id, seq++, item.timestamp, agg.mean, 0, true, FLAG_AGGREGATED);
                      
                      size_t out_len;
                      cobs_encode((uint8_t*)&frame, sizeof(frame), tx_buf, sizeof(tx_buf), &out_len);
                      
                      // Transmit using Non-Blocking Interrupts!
                      tx_busy = true;
                      HAL_UART_Transmit_IT(&huart1, tx_buf, out_len);
                      
                      // Reset decimation
                      if (item.schema_id == SCHEMA_ID_DHT22_TEMP) {
                          agg_float_reset(&temp_agg);
                      } else {
                          agg_float_reset(&hum_agg);
                      }
                  }
              } else {
                  junk_count++;
              }
          }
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

  /** Configure the main internal regulator output voltage
  */
  __HAL_RCC_PWR_CLK_ENABLE();
  __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE2);

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSI;
  RCC_OscInitStruct.HSIState = RCC_HSI_ON;
  RCC_OscInitStruct.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSI;
  RCC_OscInitStruct.PLL.PLLM = 8;
  RCC_OscInitStruct.PLL.PLLN = 84;
  RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV2;
  RCC_OscInitStruct.PLL.PLLQ = 4;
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
  * @brief ADC1 Initialization Function
  * @param None
  * @retval None
  */
static void MX_ADC1_Init(void)
{

  /* USER CODE BEGIN ADC1_Init 0 */

  /* USER CODE END ADC1_Init 0 */

  ADC_ChannelConfTypeDef sConfig = {0};

  /* USER CODE BEGIN ADC1_Init 1 */

  /* USER CODE END ADC1_Init 1 */

  /** Configure the global features of the ADC (Clock, Resolution, Data Alignment and number of conversion)
  */
  hadc1.Instance = ADC1;
  hadc1.Init.ClockPrescaler = ADC_CLOCK_SYNC_PCLK_DIV4;
  hadc1.Init.Resolution = ADC_RESOLUTION_12B;
  hadc1.Init.ScanConvMode = DISABLE;
  hadc1.Init.ContinuousConvMode = DISABLE;
  hadc1.Init.DiscontinuousConvMode = DISABLE;
  hadc1.Init.ExternalTrigConvEdge = ADC_EXTERNALTRIGCONVEDGE_NONE;
  hadc1.Init.ExternalTrigConv = ADC_SOFTWARE_START;
  hadc1.Init.DataAlign = ADC_DATAALIGN_RIGHT;
  hadc1.Init.NbrOfConversion = 1;
  hadc1.Init.DMAContinuousRequests = DISABLE;
  hadc1.Init.EOCSelection = ADC_EOC_SINGLE_CONV;
  if (HAL_ADC_Init(&hadc1) != HAL_OK)
  {
    Error_Handler();
  }

  /** Configure for the selected ADC regular channel its corresponding rank in the sequencer and its sample time.
  */
  sConfig.Channel = ADC_CHANNEL_0;
  sConfig.Rank = 1;
  sConfig.SamplingTime = ADC_SAMPLETIME_3CYCLES;
  if (HAL_ADC_ConfigChannel(&hadc1, &sConfig) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN ADC1_Init 2 */

  /* USER CODE END ADC1_Init 2 */

}

/**
  * @brief TIM1 Initialization Function
  * @param None
  * @retval None
  */
static void MX_TIM1_Init(void)
{

  /* USER CODE BEGIN TIM1_Init 0 */

  /* USER CODE END TIM1_Init 0 */

  TIM_ClockConfigTypeDef sClockSourceConfig = {0};
  TIM_MasterConfigTypeDef sMasterConfig = {0};

  /* USER CODE BEGIN TIM1_Init 1 */

  /* USER CODE END TIM1_Init 1 */
  htim1.Instance = TIM1;
  htim1.Init.Prescaler = 83;
  htim1.Init.CounterMode = TIM_COUNTERMODE_UP;
  htim1.Init.Period = 65535;
  htim1.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
  htim1.Init.RepetitionCounter = 0;
  htim1.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_ENABLE;
  if (HAL_TIM_Base_Init(&htim1) != HAL_OK)
  {
    Error_Handler();
  }
  sClockSourceConfig.ClockSource = TIM_CLOCKSOURCE_INTERNAL;
  if (HAL_TIM_ConfigClockSource(&htim1, &sClockSourceConfig) != HAL_OK)
  {
    Error_Handler();
  }
  sMasterConfig.MasterOutputTrigger = TIM_TRGO_RESET;
  sMasterConfig.MasterSlaveMode = TIM_MASTERSLAVEMODE_DISABLE;
  if (HAL_TIMEx_MasterConfigSynchronization(&htim1, &sMasterConfig) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN TIM1_Init 2 */

  /* USER CODE END TIM1_Init 2 */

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
  __HAL_RCC_GPIOH_CLK_ENABLE();
  __HAL_RCC_GPIOA_CLK_ENABLE();
  __HAL_RCC_GPIOB_CLK_ENABLE();

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(DHT22_DATA_GPIO_Port, DHT22_DATA_Pin, GPIO_PIN_SET);

  /*Configure GPIO pin : DHT22_DATA_Pin */
  GPIO_InitStruct.Pin = DHT22_DATA_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_OD;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_HIGH;
  HAL_GPIO_Init(DHT22_DATA_GPIO_Port, &GPIO_InitStruct);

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
