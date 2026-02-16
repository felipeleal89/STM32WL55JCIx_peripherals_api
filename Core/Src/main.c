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
#include <stdio.h>
#include <string.h>

#include "dht20_api.h"
#include "display_api.h"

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
I2C_HandleTypeDef hi2c1;
SPI_HandleTypeDef hspi1;
UART_HandleTypeDef huart2;

/* USER CODE BEGIN PV */
static dht20_t g_dht20 = {0};
static uint8_t g_uart_rx_byte = 0;
static volatile uint32_t g_uart_rx_count = 0;
static volatile uint8_t g_uart_last_byte = 0;

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
/* USER CODE BEGIN PFP */
static void MX_GPIO_Init(void);
static void MX_I2C1_Init(void);
static void MX_SPI1_Init(void);
static void MX_USART2_UART_Init(void);
static void UI_Draw(float temp_c, float rh);
static void UART_StartRxIT(void);

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */
static void SetLeds(GPIO_PinState led1, GPIO_PinState led2, GPIO_PinState led3)
{
  HAL_GPIO_WritePin(LED_GPIO_Port, LED1_Pin, led1);
  HAL_GPIO_WritePin(LED_GPIO_Port, LED2_Pin, led2);
  HAL_GPIO_WritePin(LED_GPIO_Port, LED3_Pin, led3);
}

static fw_status_t DhtI2cWrite(void *user_ctx,
                               uint8_t i2c_addr,
                               const uint8_t *tx,
                               size_t tx_len,
                               uint32_t timeout_ms)
{
  I2C_HandleTypeDef *hi2c = (I2C_HandleTypeDef *)user_ctx;
  if ((hi2c == NULL) || (tx == NULL) || (tx_len == 0U)) {
    return FW_STATUS_ERR_INVALID_ARG;
  }
  return (HAL_I2C_Master_Transmit(hi2c, (uint16_t)(i2c_addr << 1), (uint8_t *)tx, (uint16_t)tx_len, timeout_ms) == HAL_OK)
             ? FW_STATUS_OK
             : FW_STATUS_ERR_IO;
}

static fw_status_t DhtI2cRead(void *user_ctx,
                              uint8_t i2c_addr,
                              uint8_t *rx,
                              size_t rx_len,
                              uint32_t timeout_ms)
{
  I2C_HandleTypeDef *hi2c = (I2C_HandleTypeDef *)user_ctx;
  if ((hi2c == NULL) || (rx == NULL) || (rx_len == 0U)) {
    return FW_STATUS_ERR_INVALID_ARG;
  }
  return (HAL_I2C_Master_Receive(hi2c, (uint16_t)(i2c_addr << 1), rx, (uint16_t)rx_len, timeout_ms) == HAL_OK)
             ? FW_STATUS_OK
             : FW_STATUS_ERR_IO;
}

static uint32_t AppGetTimeMs(void *user_ctx)
{
  (void)user_ctx;
  return HAL_GetTick();
}

static void AppDelayMs(void *user_ctx, uint32_t delay_ms)
{
  (void)user_ctx;
  HAL_Delay(delay_ms);
}

static fw_status_t DispWriteCmd(void *user_ctx, uint8_t cmd)
{
  SPI_HandleTypeDef *hspi = (SPI_HandleTypeDef *)user_ctx;
  if (hspi == NULL) {
    return FW_STATUS_ERR_INVALID_ARG;
  }

  HAL_GPIO_WritePin(DISP_CTL_GPIO_Port, DISP_CS_Pin, GPIO_PIN_RESET);
  HAL_GPIO_WritePin(DISP_CTL_GPIO_Port, DISP_DC_Pin, GPIO_PIN_RESET);
  if (HAL_SPI_Transmit(hspi, &cmd, 1U, 100U) != HAL_OK) {
    HAL_GPIO_WritePin(DISP_CTL_GPIO_Port, DISP_CS_Pin, GPIO_PIN_SET);
    return FW_STATUS_ERR_IO;
  }
  HAL_GPIO_WritePin(DISP_CTL_GPIO_Port, DISP_CS_Pin, GPIO_PIN_SET);
  return FW_STATUS_OK;
}

static fw_status_t DispWriteData(void *user_ctx, const uint8_t *data, size_t len)
{
  SPI_HandleTypeDef *hspi = (SPI_HandleTypeDef *)user_ctx;
  if ((hspi == NULL) || (data == NULL) || (len == 0U)) {
    return FW_STATUS_ERR_INVALID_ARG;
  }

  HAL_GPIO_WritePin(DISP_CTL_GPIO_Port, DISP_CS_Pin, GPIO_PIN_RESET);
  HAL_GPIO_WritePin(DISP_CTL_GPIO_Port, DISP_DC_Pin, GPIO_PIN_SET);
  if (HAL_SPI_Transmit(hspi, (uint8_t *)data, (uint16_t)len, 1000U) != HAL_OK) {
    HAL_GPIO_WritePin(DISP_CTL_GPIO_Port, DISP_CS_Pin, GPIO_PIN_SET);
    return FW_STATUS_ERR_IO;
  }
  HAL_GPIO_WritePin(DISP_CTL_GPIO_Port, DISP_CS_Pin, GPIO_PIN_SET);
  return FW_STATUS_OK;
}

static void DispSetReset(void *user_ctx, bool level)
{
  (void)user_ctx;
  HAL_GPIO_WritePin(DISP_CTL_GPIO_Port, DISP_RST_Pin, level ? GPIO_PIN_SET : GPIO_PIN_RESET);
}

static void DispSetBacklight(void *user_ctx, uint8_t percent)
{
  (void)user_ctx;
  /* Keep BL gate on/off only. Visual dimming is handled in display_api.c. */
  HAL_GPIO_WritePin(DISP_BL_GPIO_Port, DISP_BL_Pin, (percent > 0U) ? GPIO_PIN_SET : GPIO_PIN_RESET);
}

static void DispDelayMs(void *user_ctx, uint32_t delay_ms)
{
  (void)user_ctx;
  HAL_Delay(delay_ms);
}

static void FormatFixed1(char *dst, size_t dst_len, float value)
{
  int scaled = (int)(value * 10.0f);
  int abs_scaled = (scaled < 0) ? -scaled : scaled;
  int whole = abs_scaled / 10;
  int frac = abs_scaled % 10;

  if (scaled < 0) {
    (void)snprintf(dst, dst_len, "-%d.%d", whole, frac);
  } else {
    (void)snprintf(dst, dst_len, "%d.%d", whole, frac);
  }
}

static void UI_Draw(float temp_c, float rh)
{
  static uint8_t ui_initialized = 0;
  const uint16_t ui_cyan = 0x07FF;
  static char prev_temp_str[20] = "";
  static char prev_rh_str[20] = "";
  char temp_str[20];
  char rh_str[20];
  char fixed[12];

  if (ui_initialized == 0U) {
    display_fill_color(0x0000);
    display_draw_text_scaled(8, 8, "TEMP", ui_cyan, 2);
    display_draw_text_scaled(8, 100, "RH", ui_cyan, 2);
    ui_initialized = 1U;
  }

  FormatFixed1(fixed, sizeof(fixed), temp_c);
  (void)snprintf(temp_str, sizeof(temp_str), "%sC", fixed);

  FormatFixed1(fixed, sizeof(fixed), rh);
  (void)snprintf(rh_str, sizeof(rh_str), "%s%%", fixed);

  if (strcmp(temp_str, prev_temp_str) != 0) {
    display_draw_rect(8, 36, 156, 52, 0x0000);
    display_draw_text_scaled(8, 40, temp_str, ui_cyan, 3);
    (void)strncpy(prev_temp_str, temp_str, sizeof(prev_temp_str) - 1U);
    prev_temp_str[sizeof(prev_temp_str) - 1U] = '\0';
  }

  if (strcmp(rh_str, prev_rh_str) != 0) {
    display_draw_rect(8, 128, 156, 52, 0x0000);
    display_draw_text_scaled(8, 132, rh_str, ui_cyan, 3);
    (void)strncpy(prev_rh_str, rh_str, sizeof(prev_rh_str) - 1U);
    prev_rh_str[sizeof(prev_rh_str) - 1U] = '\0';
  }
}

static void UART_StartRxIT(void)
{
  (void)HAL_UART_Receive_IT(&huart2, &g_uart_rx_byte, 1U);
}

void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart)
{
  if (huart == &huart2) {
    g_uart_last_byte = g_uart_rx_byte;
    g_uart_rx_count++;
    UART_StartRxIT();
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
  /* USER CODE BEGIN 2 */
  dht20_io_t dht_io = {
      .i2c_write = DhtI2cWrite,
      .i2c_read = DhtI2cRead,
      .get_time_ms = AppGetTimeMs,
      .delay_ms = AppDelayMs,
      .user_ctx = &hi2c1,
  };
  display_bus_t disp_bus = {
      .write_cmd = DispWriteCmd,
      .write_data = DispWriteData,
      .set_reset = DispSetReset,
      .set_backlight = DispSetBacklight,
      .delay_ms = DispDelayMs,
      .user_ctx = &hspi1,
  };
  display_cfg_t disp_cfg = {
      .width = 170,
      .height = 320,
      .x_offset_0 = 35,
      .y_offset_0 = 0,
      .x_offset_90 = 0,
      .y_offset_90 = 35,
      .x_offset_180 = 35,
      .y_offset_180 = 0,
      .x_offset_270 = 0,
      .y_offset_270 = 35,
      .spi_clock_hz = 8000000,
  };

  MX_GPIO_Init();
  MX_I2C1_Init();
  MX_SPI1_Init();
  MX_USART2_UART_Init();
  UART_StartRxIT();

  (void)display_init(&disp_bus, &disp_cfg);
  display_set_rotation(DISPLAY_ROTATION_90);
  display_backlight_set(50);
  (void)dht20_init(&g_dht20, &dht_io, DHT20_I2C_ADDR_DEFAULT, 100U);

  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
    static float t = 0.0f;
    static float h = 0.0f;
    static uint8_t dht_pending = 0U;
    static uint32_t dht_deadline_ms = 0U;
    static uint32_t next_dht_trigger_ms = 0U;
    static uint32_t last_ui_ms = 0U;
    uint32_t now_ms = HAL_GetTick();

    if ((dht_pending == 0U) && (now_ms >= next_dht_trigger_ms)) {
      if (dht20_start_measurement(&g_dht20) == FW_STATUS_OK) {
        dht_pending = 1U;
        dht_deadline_ms = now_ms + 120U;
      } else {
        SetLeds(GPIO_PIN_SET, GPIO_PIN_RESET, GPIO_PIN_RESET);
        next_dht_trigger_ms = now_ms + 200U;
      }
    }

    if (dht_pending != 0U) {
      dht20_sample_t sample;
      fw_status_t st = dht20_read_measurement(&g_dht20, &sample);

      if (st == FW_STATUS_OK) {
        t = sample.temperature_c;
        h = sample.humidity_rh;
        dht_pending = 0U;
        next_dht_trigger_ms = now_ms + 200U;
        SetLeds(GPIO_PIN_RESET, GPIO_PIN_SET, GPIO_PIN_RESET);
      } else if ((st != FW_STATUS_ERR_INVALID_STATE) || (now_ms >= dht_deadline_ms)) {
        dht_pending = 0U;
        next_dht_trigger_ms = now_ms + 200U;
        SetLeds(GPIO_PIN_SET, GPIO_PIN_RESET, GPIO_PIN_RESET);
      }
    }

    if ((now_ms - last_ui_ms) >= 15U) {
      UI_Draw(t, h);
      last_ui_ms = now_ms;
    }

    HAL_Delay(1);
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
  __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE2);

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_MSI;
  RCC_OscInitStruct.MSIState = RCC_MSI_ON;
  RCC_OscInitStruct.MSICalibrationValue = RCC_MSICALIBRATION_DEFAULT;
  RCC_OscInitStruct.MSIClockRange = RCC_MSIRANGE_8;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_NONE;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** Configure the SYSCLKSource, HCLK, PCLK1 and PCLK2 clocks dividers
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK3|RCC_CLOCKTYPE_HCLK
                              |RCC_CLOCKTYPE_SYSCLK|RCC_CLOCKTYPE_PCLK1
                              |RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_MSI;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV1;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;
  RCC_ClkInitStruct.AHBCLK3Divider = RCC_SYSCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_0) != HAL_OK)
  {
    Error_Handler();
  }
}

/* USER CODE BEGIN 4 */
static void MX_GPIO_Init(void)
{
  GPIO_InitTypeDef GPIO_InitStruct = {0};

  __HAL_RCC_GPIOA_CLK_ENABLE();
  __HAL_RCC_GPIOB_CLK_ENABLE();

  HAL_GPIO_WritePin(LED_GPIO_Port, LED1_Pin | LED2_Pin | LED3_Pin, GPIO_PIN_RESET);
  HAL_GPIO_WritePin(DISP_CTL_GPIO_Port, DISP_CS_Pin | DISP_DC_Pin | DISP_RST_Pin, GPIO_PIN_SET);
  HAL_GPIO_WritePin(DISP_BL_GPIO_Port, DISP_BL_Pin, GPIO_PIN_RESET);

  GPIO_InitStruct.Pin = LED1_Pin | LED2_Pin | LED3_Pin | DISP_BL_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);

  GPIO_InitStruct.Pin = DISP_CS_Pin | DISP_DC_Pin | DISP_RST_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
  HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

  GPIO_InitStruct.Pin = DHT20_SCL_Pin | DHT20_SDA_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_AF_OD;
  GPIO_InitStruct.Pull = GPIO_PULLUP;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
  GPIO_InitStruct.Alternate = GPIO_AF4_I2C1;
  HAL_GPIO_Init(DHT20_I2C_GPIO_Port, &GPIO_InitStruct);

  GPIO_InitStruct.Pin = DISP_SCK_Pin | DISP_MOSI_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_AF_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
  GPIO_InitStruct.Alternate = GPIO_AF5_SPI1;
  HAL_GPIO_Init(DISP_SPI_GPIO_Port, &GPIO_InitStruct);

  GPIO_InitStruct.Pin = UART_TX_Pin | UART_RX_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_AF_PP;
  GPIO_InitStruct.Pull = GPIO_PULLUP;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
  GPIO_InitStruct.Alternate = GPIO_AF7_USART2;
  HAL_GPIO_Init(UART_GPIO_Port, &GPIO_InitStruct);
}

static void MX_I2C1_Init(void)
{
  __HAL_RCC_I2C1_CLK_ENABLE();

  hi2c1.Instance = I2C1;
  hi2c1.Init.Timing = 0x00303D5B;
  hi2c1.Init.OwnAddress1 = 0;
  hi2c1.Init.AddressingMode = I2C_ADDRESSINGMODE_7BIT;
  hi2c1.Init.DualAddressMode = I2C_DUALADDRESS_DISABLE;
  hi2c1.Init.OwnAddress2 = 0;
  hi2c1.Init.OwnAddress2Masks = I2C_OA2_NOMASK;
  hi2c1.Init.GeneralCallMode = I2C_GENERALCALL_DISABLE;
  hi2c1.Init.NoStretchMode = I2C_NOSTRETCH_DISABLE;
  if (HAL_I2C_Init(&hi2c1) != HAL_OK) {
    Error_Handler();
  }
  if (HAL_I2CEx_ConfigAnalogFilter(&hi2c1, I2C_ANALOGFILTER_ENABLE) != HAL_OK) {
    Error_Handler();
  }
  if (HAL_I2CEx_ConfigDigitalFilter(&hi2c1, 0) != HAL_OK) {
    Error_Handler();
  }
}

static void MX_SPI1_Init(void)
{
  __HAL_RCC_SPI1_CLK_ENABLE();

  hspi1.Instance = SPI1;
  hspi1.Init.Mode = SPI_MODE_MASTER;
  hspi1.Init.Direction = SPI_DIRECTION_2LINES;
  hspi1.Init.DataSize = SPI_DATASIZE_8BIT;
  hspi1.Init.CLKPolarity = SPI_POLARITY_LOW;
  hspi1.Init.CLKPhase = SPI_PHASE_1EDGE;
  hspi1.Init.NSS = SPI_NSS_SOFT;
  hspi1.Init.BaudRatePrescaler = SPI_BAUDRATEPRESCALER_2;
  hspi1.Init.FirstBit = SPI_FIRSTBIT_MSB;
  hspi1.Init.TIMode = SPI_TIMODE_DISABLE;
  hspi1.Init.CRCCalculation = SPI_CRCCALCULATION_DISABLE;
  hspi1.Init.CRCPolynomial = 7;
  hspi1.Init.CRCLength = SPI_CRC_LENGTH_DATASIZE;
  hspi1.Init.NSSPMode = SPI_NSS_PULSE_DISABLE;
  if (HAL_SPI_Init(&hspi1) != HAL_OK) {
    Error_Handler();
  }
}

static void MX_USART2_UART_Init(void)
{
  __HAL_RCC_USART2_CLK_ENABLE();

  huart2.Instance = USART2;
  huart2.Init.BaudRate = 115200;
  huart2.Init.WordLength = UART_WORDLENGTH_8B;
  huart2.Init.StopBits = UART_STOPBITS_1;
  huart2.Init.Parity = UART_PARITY_NONE;
  huart2.Init.Mode = UART_MODE_TX_RX;
  huart2.Init.HwFlowCtl = UART_HWCONTROL_NONE;
  huart2.Init.OverSampling = UART_OVERSAMPLING_16;
  huart2.Init.OneBitSampling = UART_ONE_BIT_SAMPLE_DISABLE;
  huart2.AdvancedInit.AdvFeatureInit = UART_ADVFEATURE_NO_INIT;
  if (HAL_UART_Init(&huart2) != HAL_OK) {
    Error_Handler();
  }

  HAL_NVIC_SetPriority(USART2_IRQn, 0, 0);
  HAL_NVIC_EnableIRQ(USART2_IRQn);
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
