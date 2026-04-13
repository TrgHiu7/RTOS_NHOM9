/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Main program body
  ******************************************************************************
  */
/* USER CODE END Header */
/* Includes ------------------------------------------------------------------*/
#include "main.h"
#include "cmsis_os.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include <stdio.h>
#include <string.h>
#include "i2c_lcd.h"
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
/* Cac he so quy doi (Calibration Factors) */
#define WIND_SPEED_FACTOR   2.4f  // 1 xung/s = 2.4 km/h
#define RAIN_BUCKET_VOLUME  0.2f  // 1 lan lat gau = 0.2 mm mua
/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
I2C_HandleTypeDef hi2c1;

TIM_HandleTypeDef htim2;

UART_HandleTypeDef huart1;

osThreadId defaultTaskHandle;
/* USER CODE BEGIN PV */
TIM_HandleTypeDef htim2; // Dat vao vung an toan de khong bi xoa

// Bien chia se giua ISR va Task
volatile uint32_t wind_pulse_count = 0;
volatile uint32_t rain_tip_count = 0;

// Bien luu tru du lieu tinh toan thoi tiet
float current_wind_speed = 0.0f;
float total_rain_mm = 0.0f;
char wind_direction_str[4] = "--";
uint8_t temp_val = 0;
uint8_t hum_val = 0;

// Khai bao the hien (instance) quan ly man hinh LCD
I2C_LCD_HandleTypeDef hlcd1;
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_I2C1_Init(void);
static void MX_TIM2_Init(void);
static void MX_USART1_UART_Init(void);
void StartDefaultTask(void const * argument);

/* USER CODE BEGIN PFP */
void MX_TIM2_Init(void); // Khai bao nguyen mau ham Timer 2
void Calculate_Wind_Direction(void);
void Delay_us(uint16_t us);
void Set_Pin_Output(GPIO_TypeDef *GPIOx, uint16_t GPIO_Pin);
void Set_Pin_Input(GPIO_TypeDef *GPIOx, uint16_t GPIO_Pin);
uint8_t DHT11_Read_Byte(void);
void Read_DHT11(uint8_t *temp, uint8_t *hum);
/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */

/**
  * @brief  EXTI Line Interrupt Callback
  */
void HAL_GPIO_EXTI_Callback(uint16_t GPIO_Pin)
{
  uint32_t current_time = HAL_GetTick();
  
  if (GPIO_Pin == GPIO_PIN_0) // Toc do gio (PB0)
  {
      wind_pulse_count++;
  }
  
  if (GPIO_Pin == GPIO_PIN_1) // Luong mua (PB1)
  {
      static uint32_t last_rain_time = 0;
      if (current_time - last_rain_time > 50) 
      {
          rain_tip_count++;
          last_rain_time = current_time;
      }
  }
}

/**
  * @brief  Doc trang thai 8 chan PA0-PA7 de xac dinh huong gio
  */
void Calculate_Wind_Direction(void)
{
    uint16_t portA_state = GPIOA->IDR & 0x00FF; 
    
    if      ((portA_state & GPIO_PIN_0) == 0) strcpy(wind_direction_str, "N ");
    else if ((portA_state & GPIO_PIN_1) == 0) strcpy(wind_direction_str, "NE");
    else if ((portA_state & GPIO_PIN_2) == 0) strcpy(wind_direction_str, "E ");
    else if ((portA_state & GPIO_PIN_3) == 0) strcpy(wind_direction_str, "SE");
    else if ((portA_state & GPIO_PIN_4) == 0) strcpy(wind_direction_str, "S ");
    else if ((portA_state & GPIO_PIN_5) == 0) strcpy(wind_direction_str, "SW");
    else if ((portA_state & GPIO_PIN_6) == 0) strcpy(wind_direction_str, "W ");
    else if ((portA_state & GPIO_PIN_7) == 0) strcpy(wind_direction_str, "NW");
    else strcpy(wind_direction_str, "--");
}

/* --------------------------------------------------------------------------
 * CAC HAM HO TRO CHO DHT11
 * -------------------------------------------------------------------------- */
void Delay_us(uint16_t us)
{
    __HAL_TIM_SET_COUNTER(&htim2, 0);
    while (__HAL_TIM_GET_COUNTER(&htim2) < us);
}

void Set_Pin_Output(GPIO_TypeDef *GPIOx, uint16_t GPIO_Pin)
{
    GPIO_InitTypeDef GPIO_InitStruct = {0};
    GPIO_InitStruct.Pin = GPIO_Pin;
    GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(GPIOx, &GPIO_InitStruct);
}

void Set_Pin_Input(GPIO_TypeDef *GPIOx, uint16_t GPIO_Pin)
{
    GPIO_InitTypeDef GPIO_InitStruct = {0};
    GPIO_InitStruct.Pin = GPIO_Pin;
    GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    HAL_GPIO_Init(GPIOx, &GPIO_InitStruct);
}

uint8_t DHT11_Read_Byte(void)
{
    uint8_t i, j;
    for (j = 0; j < 8; j++)
    {
        uint16_t timeout = 10000;
        while (!(HAL_GPIO_ReadPin(GPIOB, GPIO_PIN_5)) && timeout) timeout--;
        Delay_us(40);
        if (!(HAL_GPIO_ReadPin(GPIOB, GPIO_PIN_5)))
        {
            i &= ~(1 << (7 - j));
        }
        else
        {
            i |= (1 << (7 - j));
            timeout = 10000;
            while ((HAL_GPIO_ReadPin(GPIOB, GPIO_PIN_5)) && timeout) timeout--;
        }
    }
    return i;
}

void Read_DHT11(uint8_t *temp, uint8_t *hum)
{
    uint8_t rh_byte1, rh_byte2, temp_byte1, temp_byte2, sum;
    uint8_t response = 0;

    Set_Pin_Output(GPIOB, GPIO_PIN_5);
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_5, 0);
    osDelay(18);
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_5, 1);
    Delay_us(20);
    Set_Pin_Input(GPIOB, GPIO_PIN_5);

    __disable_irq();

    Delay_us(40);
    if (!(HAL_GPIO_ReadPin(GPIOB, GPIO_PIN_5)))
    {
        Delay_us(80);
        if ((HAL_GPIO_ReadPin(GPIOB, GPIO_PIN_5))) response = 1;
    }

    if (response)
    {
        uint16_t timeout = 10000;
        while ((HAL_GPIO_ReadPin(GPIOB, GPIO_PIN_5)) && timeout) timeout--;

        rh_byte1 = DHT11_Read_Byte();
        rh_byte2 = DHT11_Read_Byte();
        temp_byte1 = DHT11_Read_Byte();
        temp_byte2 = DHT11_Read_Byte();
        sum = DHT11_Read_Byte();
    }

    __enable_irq();

    if (response && (rh_byte1 + rh_byte2 + temp_byte1 + temp_byte2 == sum))
    {
        *hum = rh_byte1;
        *temp = temp_byte1;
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
  MX_I2C1_Init();
  MX_TIM2_Init();
  MX_USART1_UART_Init();
  /* USER CODE BEGIN 2 */
  // Khoi tao va kich hoat Timer 2 dung cho Delay_us
  MX_TIM2_Init();
  HAL_TIM_Base_Start(&htim2);
  /* USER CODE END 2 */

  /* USER CODE BEGIN RTOS_MUTEX */
  /* add mutexes, ... */
  /* USER CODE END RTOS_MUTEX */

  /* USER CODE BEGIN RTOS_SEMAPHORES */
  /* add semaphores, ... */
  /* USER CODE END RTOS_SEMAPHORES */

  /* USER CODE BEGIN RTOS_TIMERS */
  /* start timers, add new ones, ... */
  /* USER CODE END RTOS_TIMERS */

  /* USER CODE BEGIN RTOS_QUEUES */
  /* add queues, ... */
  /* USER CODE END RTOS_QUEUES */

  /* Create the thread(s) */
  /* definition and creation of defaultTask */
  osThreadDef(defaultTask, StartDefaultTask, osPriorityNormal, 0, 256);
  defaultTaskHandle = osThreadCreate(osThread(defaultTask), NULL);

  /* USER CODE BEGIN RTOS_THREADS */
  /* add threads, ... */
  /* USER CODE END RTOS_THREADS */

  /* Start scheduler */
  osKernelStart();

  /* We should never get here as control is now taken by the scheduler */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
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
  * @brief TIM2 Initialization Function
  * @param None
  * @retval None
  */
static void MX_TIM2_Init(void)
{

  /* USER CODE BEGIN TIM2_Init 0 */

  /* USER CODE END TIM2_Init 0 */

  TIM_ClockConfigTypeDef sClockSourceConfig = {0};
  TIM_MasterConfigTypeDef sMasterConfig = {0};

  /* USER CODE BEGIN TIM2_Init 1 */

  /* USER CODE END TIM2_Init 1 */
  htim2.Instance = TIM2;
  htim2.Init.Prescaler = 71;
  htim2.Init.CounterMode = TIM_COUNTERMODE_UP;
  htim2.Init.Period = 65535;
  htim2.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
  htim2.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
  if (HAL_TIM_Base_Init(&htim2) != HAL_OK)
  {
    Error_Handler();
  }
  sClockSourceConfig.ClockSource = TIM_CLOCKSOURCE_INTERNAL;
  if (HAL_TIM_ConfigClockSource(&htim2, &sClockSourceConfig) != HAL_OK)
  {
    Error_Handler();
  }
  sMasterConfig.MasterOutputTrigger = TIM_TRGO_RESET;
  sMasterConfig.MasterSlaveMode = TIM_MASTERSLAVEMODE_DISABLE;
  if (HAL_TIMEx_MasterConfigSynchronization(&htim2, &sMasterConfig) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN TIM2_Init 2 */

  /* USER CODE END TIM2_Init 2 */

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
  __HAL_RCC_GPIOD_CLK_ENABLE();
  __HAL_RCC_GPIOA_CLK_ENABLE();
  __HAL_RCC_GPIOB_CLK_ENABLE();

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(GPIOB, GPIO_PIN_2|GPIO_PIN_5, GPIO_PIN_SET);

  /*Configure GPIO pins : PA0 PA1 PA2 PA3
                           PA4 PA5 PA6 PA7 */
  GPIO_InitStruct.Pin = GPIO_PIN_0|GPIO_PIN_1|GPIO_PIN_2|GPIO_PIN_3
                          |GPIO_PIN_4|GPIO_PIN_5|GPIO_PIN_6|GPIO_PIN_7;
  GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
  GPIO_InitStruct.Pull = GPIO_PULLUP;
  HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

  /*Configure GPIO pins : PB0 PB1 */
  GPIO_InitStruct.Pin = GPIO_PIN_0|GPIO_PIN_1;
  GPIO_InitStruct.Mode = GPIO_MODE_IT_FALLING;
  GPIO_InitStruct.Pull = GPIO_PULLUP;
  HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);

  /*Configure GPIO pins : PB2 PB5 */
  GPIO_InitStruct.Pin = GPIO_PIN_2|GPIO_PIN_5;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);

  /* EXTI interrupt init*/
  HAL_NVIC_SetPriority(EXTI0_IRQn, 5, 0);
  HAL_NVIC_EnableIRQ(EXTI0_IRQn);

  HAL_NVIC_SetPriority(EXTI1_IRQn, 5, 0);
  HAL_NVIC_EnableIRQ(EXTI1_IRQn);

  /* USER CODE BEGIN MX_GPIO_Init_2 */

  /* USER CODE END MX_GPIO_Init_2 */
}

/* USER CODE BEGIN 4 */
/**
  * @brief TIM2 Initialization Function (Dung cho microsecond delay)
  */

/* USER CODE END 4 */

/* USER CODE BEGIN Header_StartDefaultTask */
/**
  * @brief  Function implementing the defaultTask thread.
  */
/* USER CODE END Header_StartDefaultTask */
void StartDefaultTask(void const * argument)
{
  /* USER CODE BEGIN 5 */
  char lcd_buffer[32];
  uint32_t local_wind_pulse = 0;

  // Cho dien ap on dinh khi vua cap nguon / Reset tranh loi HD44780
  osDelay(100);

  // Cau hinh va khoi tao I2C LCD
  hlcd1.hi2c = &hi2c1;
  hlcd1.address = 0x4E; // Doi thanh 0x7E neu van khong thay chu

  lcd_init(&hlcd1);
  lcd_clear(&hlcd1);

  /* Infinite loop */
  for(;;)
  {
      // 1. Doc cam bien DHT11
      Read_DHT11(&temp_val, &hum_val);

      // 2. Snapshot bien dem cua cac ngat ngoai
      __disable_irq(); 
      local_wind_pulse = wind_pulse_count;
      wind_pulse_count = 0;
      __enable_irq();

      // 3. Tinh toan thong so gio va mua
      current_wind_speed = (float)local_wind_pulse * WIND_SPEED_FACTOR;
      total_rain_mm = (float)rain_tip_count * RAIN_BUCKET_VOLUME;
      Calculate_Wind_Direction();

      // 4. Hien thi Dong 1: Toc do gio, Huong gio, Nhiet do
      sprintf(lcd_buffer, "W:%4.1f %-2s T:%02dC", current_wind_speed, wind_direction_str, temp_val);
      lcd_gotoxy(&hlcd1, 0, 0);
      lcd_puts(&hlcd1, lcd_buffer);
      
      // 5. Hien thi Dong 2: Luong mua, Do am
      sprintf(lcd_buffer, "R:%4.1fmm H:%02d%%", total_rain_mm, hum_val);
      lcd_gotoxy(&hlcd1, 0, 1);
      lcd_puts(&hlcd1, lcd_buffer);

      // 6. Dong goi du lieu thanh chuoi JSON va gui qua UART cho ESP32
            char uart_buf[100];
            sprintf(uart_buf, "{\"temp\":%d,\"hum\":%d,\"wind\":%.1f,\"rain\":%.1f,\"dir\":\"%s\"}\n",
                    temp_val, hum_val, current_wind_speed, total_rain_mm, wind_direction_str);

            // Gui qua UART1 voi timeout 100ms
            HAL_UART_Transmit(&huart1, (uint8_t*)uart_buf, strlen(uart_buf), 100);

      // Nghi 1 giay, nhuong CPU cho task khac
      osDelay(1000);
  }
  /* USER CODE END 5 */
}

/**
  * @brief  Period elapsed callback in non blocking mode
  * @note   This function is called  when TIM4 interrupt took place, inside
  * HAL_TIM_IRQHandler(). It makes a direct call to HAL_IncTick() to increment
  * a global variable "uwTick" used as application time base.
  * @param  htim : TIM handle
  * @retval None
  */
void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim)
{
  /* USER CODE BEGIN Callback 0 */

  /* USER CODE END Callback 0 */
  if (htim->Instance == TIM4)
  {
    HAL_IncTick();
  }
  /* USER CODE BEGIN Callback 1 */

  /* USER CODE END Callback 1 */
}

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
