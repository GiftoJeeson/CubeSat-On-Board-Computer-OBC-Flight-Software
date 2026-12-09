/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * File Name          : freertos.c
  * Description        : Code for freertos applications
  ******************************************************************************
  */
/* USER CODE END Header */

/* Includes ------------------------------------------------------------------*/
#include "FreeRTOS.h"
#include "task.h"
#include "semphr.h"
#include "queue.h"
#include "main.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include <stdio.h>
#include <string.h>
#include "mode.h"
#include "packet.h"
/* USER CODE END Includes */

/* Private variables ---------------------------------------------------------*/
/* USER CODE BEGIN Variables */
extern UART_HandleTypeDef huart2;

static SemaphoreHandle_t xUartMutex = NULL;
static QueueHandle_t xCmdQueue = NULL;

static volatile obc_mode_t g_current_mode = MODE_BOOT;
static volatile float g_soc_percent = 85.0f;
static volatile float g_rate_dps = 3.5f;
static volatile uint32_t g_sensor_age_ms = 100U;
/* USER CODE END Variables */

/* Private function prototypes -----------------------------------------------*/
/* USER CODE BEGIN FunctionPrototypes */
static void command_task(void *argument);
static void mode_task(void *argument);
static void telemetry_task(void *argument);
static void uart_print_safe(const char *msg);
static const char* mode_to_str(obc_mode_t m);
/* USER CODE END FunctionPrototypes */

/* Private application code --------------------------------------------------*/
/* USER CODE BEGIN Application */

void MX_FREERTOS_Init(void)
{
  xUartMutex = xSemaphoreCreateMutex();

  /* Queue holds up to 8 single-character ground commands */
  xCmdQueue = xQueueCreate(8, sizeof(uint8_t));

  /* Command receiver gets highest priority (idle + 4) */
  xTaskCreate(command_task, "cmd", 256, NULL, tskIDLE_PRIORITY + 4, NULL);

  /* Mode management gets high priority (idle + 3) */
  xTaskCreate(mode_task, "mode", 512, NULL, tskIDLE_PRIORITY + 3, NULL);

  /* Telemetry downlink gets normal priority (idle + 2) */
  xTaskCreate(telemetry_task, "tlm", 512, NULL, tskIDLE_PRIORITY + 2, NULL);
}

static void uart_print_safe(const char *msg)
{
  if (xUartMutex != NULL)
  {
    if (xSemaphoreTake(xUartMutex, pdMS_TO_TICKS(100)) == pdTRUE)
    {
      HAL_UART_Transmit(&huart2, (uint8_t *)msg, (uint16_t)strlen(msg), HAL_MAX_DELAY);
      xSemaphoreGive(xUartMutex);
    }
  }
}

static const char* mode_to_str(obc_mode_t m)
{
  switch (m)
  {
    case MODE_BOOT:      return "BOOT";
    case MODE_DETUMBLE:  return "DETUMBLE";
    case MODE_NOMINAL:   return "NOMINAL";
    case MODE_LOW_POWER: return "LOW_POWER";
    case MODE_SAFE:      return "SAFE";
    default:             return "UNKNOWN";
  }
}

/* Task 1: Listens for single-key ground commands over UART2 and pushes to Queue */
static void command_task(void *argument)
{
  (void)argument;
  uint8_t rx_byte = 0;

  uart_print_safe("\r\n--- OBC Ground Commands ---\r\n"
                  " [d] High spin (3.5 dps -> DETUMBLE)\r\n"
                  " [n] Nominal state (85% SoC, 0.2 dps -> NOMINAL)\r\n"
                  " [l] Low battery (20% SoC -> LOW_POWER)\r\n"
                  " [s] Sensor timeout (6000 ms -> SAFE)\r\n"
                  " [r] Recover from SAFE (fast-forward 60s streak)\r\n"
                  "---------------------------\r\n");

  for (;;)
  {
    /* Poll UART2 for 1 byte with a short 10ms timeout */
    if (HAL_UART_Receive(&huart2, &rx_byte, 1, 10) == HAL_OK)
    {
      /* Ignore newline/carriage return characters */
      if (rx_byte != '\r' && rx_byte != '\n')
      {
        xQueueSend(xCmdQueue, &rx_byte, 0);
      }
    }
    vTaskDelay(pdMS_TO_TICKS(50));
  }
}

/* Task 2: Processes queued commands and updates OBC operating mode */
static void mode_task(void *argument)
{
  (void)argument;
  obc_inputs_t inputs;
  uint8_t cmd = 0;
  uint32_t valid_streak_ms = 0;
  char msg[96];

  for (;;)
  {
    /* Check if any ground command arrived in the queue */
    while (xQueueReceive(xCmdQueue, &cmd, 0) == pdTRUE)
    {
      switch (cmd)
      {
        case 'd':
        case 'D':
          g_rate_dps = 3.5f;
          g_sensor_age_ms = 100U;
          uart_print_safe("[CMD] Set spin = 3.5 dps\r\n");
          break;

        case 'n':
        case 'N':
          g_soc_percent = 85.0f;
          g_rate_dps = 0.2f;
          g_sensor_age_ms = 100U;
          uart_print_safe("[CMD] Set SoC = 85%, spin = 0.2 dps\r\n");
          break;

        case 'l':
        case 'L':
          g_soc_percent = 20.0f;
          g_sensor_age_ms = 100U;
          uart_print_safe("[CMD] Set SoC = 20% (Low Battery)\r\n");
          break;

        case 's':
        case 'S':
          g_sensor_age_ms = 6000U; /* Exceeds SENSOR_TIMEOUT_MS (5000) */
          valid_streak_ms = 0U;
          uart_print_safe("[CMD] Simulated sensor timeout!\r\n");
          break;

        case 'r':
        case 'R':
          g_sensor_age_ms = 100U;
          valid_streak_ms = SAFE_RECOVERY_MS; /* Meets 60000ms recovery rule */
          uart_print_safe("[CMD] Sensor valid streak = 60s (SAFE recovery ready)\r\n");
          break;

        default:
          snprintf(msg, sizeof(msg), "[CMD] Unknown key: '%c'\r\n", cmd);
          uart_print_safe(msg);
          break;
      }
    }

    /* Update continuous valid streak if sensors are healthy */
    if (g_sensor_age_ms < SENSOR_TIMEOUT_MS)
    {
      valid_streak_ms += 1000U;
    }

    inputs.soc_percent = g_soc_percent;
    inputs.rate_dps = g_rate_dps;
    inputs.ms_since_valid_data = g_sensor_age_ms;
    inputs.ms_valid_streak = valid_streak_ms;

    obc_mode_t next = mode_next(g_current_mode, &inputs);

    if (next != g_current_mode)
    {
      snprintf(msg, sizeof(msg), "[MODE] Transition: %s -> %s\r\n",
               mode_to_str(g_current_mode), mode_to_str(next));
      uart_print_safe(msg);
      g_current_mode = next;
    }

    vTaskDelay(pdMS_TO_TICKS(1000));
  }
}

/* Task 3: Encodes and transmits telemetry packets every 1.5 seconds */
static void telemetry_task(void *argument)
{
  (void)argument;
  housekeeping_t hk;
  housekeeping_t hk_check;
  uint8_t pkt_buf[HK_PACKET_LEN];
  char msg[120];

  vTaskDelay(pdMS_TO_TICKS(300));

  for (;;)
  {
    hk.mode = g_current_mode;
    hk.soc_percent = g_soc_percent;
    hk.rate_dps = g_rate_dps;

    size_t len = pkt_encode_hk(&hk, pkt_buf, sizeof(pkt_buf));

    if (len == HK_PACKET_LEN && pkt_decode_hk(pkt_buf, len, &hk_check) == PKT_OK)
    {
      snprintf(msg, sizeof(msg),
               "[TLM] Mode=%-9s | Hex: %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X\r\n",
               mode_to_str(hk.mode),
               pkt_buf[0], pkt_buf[1], pkt_buf[2], pkt_buf[3], pkt_buf[4],
               pkt_buf[5], pkt_buf[6], pkt_buf[7], pkt_buf[8], pkt_buf[9]);
      uart_print_safe(msg);
    }

    vTaskDelay(pdMS_TO_TICKS(1500));
  }
}

/* USER CODE END Application */
