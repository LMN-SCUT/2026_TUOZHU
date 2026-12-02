#include "bluetooth.h"

#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#define BT_RX_FRAME_CAPACITY 64U
#define BT_TX_TIMEOUT_MS 50U
#define BT_SEQUENCE_MAX 65535UL

extern UART_HandleTypeDef huart4;

typedef enum
{
  BT_MODE_NONE = 0,
  BT_MODE_FIXED,
  BT_MODE_MANUAL,
  BT_MODE_RETRACT,
  BT_MODE_VISION
} BtMode_t;

typedef struct
{
  uint16_t sequence;
  BtMode_t mode;
  uint16_t distance_mm;
  uint16_t height_mm;
  char response[40];
} BtCommand_t;

static uint8_t bt_rx_byte;
static volatile char bt_rx_buffer[BT_RX_FRAME_CAPACITY];
static volatile uint8_t bt_rx_length;
static volatile bool bt_rx_frame_ready;
static volatile bool bt_rx_overflow;
static bool bt_sequence_valid;
static uint16_t bt_last_sequence;
static char bt_last_response[40];
static uint8_t bt_vision_flash_steps;
static uint32_t bt_vision_next_toggle;
static bool bt_vision_led_on;

static void Bluetooth_SendLine(const char *line)
{
  (void)HAL_UART_Transmit(&huart4, (uint8_t *)line, (uint16_t)strlen(line), BT_TX_TIMEOUT_MS);
}

static bool Bluetooth_ParseUnsigned(const char *text, uint32_t maximum, uint32_t *value)
{
  uint32_t result = 0U;
  const char *cursor = text;

  if (*cursor == '\0')
  {
    return false;
  }

  while (*cursor != '\0')
  {
    uint32_t digit;
    if (*cursor < '0' || *cursor > '9')
    {
      return false;
    }
    digit = (uint32_t)(*cursor - '0');
    if (digit > maximum || result > (maximum - digit) / 10U)
    {
      return false;
    }
    result = result * 10U + digit;
    cursor++;
  }

  *value = result;
  return true;
}

static void Bluetooth_SetModeIndicators(BtMode_t mode)
{
  /* OpenCTR H60 status LEDs are active-low. */
  GPIO_PinState run_led = GPIO_PIN_SET;
  GPIO_PinState status_led = GPIO_PIN_SET;

  switch (mode)
  {
    case BT_MODE_FIXED:
      run_led = GPIO_PIN_RESET;
      break;
    case BT_MODE_MANUAL:
      status_led = GPIO_PIN_RESET;
      break;
    case BT_MODE_RETRACT:
      run_led = GPIO_PIN_RESET;
      status_led = GPIO_PIN_RESET;
      break;
    case BT_MODE_VISION:
      HAL_GPIO_WritePin(GPIOB, LED_RUN_Pin|LED_STATUS_Pin, GPIO_PIN_SET);
      bt_vision_flash_steps = 6U;
      bt_vision_led_on = false;
      bt_vision_next_toggle = HAL_GetTick();
      return;
    case BT_MODE_NONE:
    default:
      break;
  }

  bt_vision_flash_steps = 0U;
  HAL_GPIO_WritePin(GPIOB, LED_RUN_Pin, run_led);
  HAL_GPIO_WritePin(GPIOB, LED_STATUS_Pin, status_led);
}

static void Bluetooth_HandleFrame(const char *frame)
{
  char work[BT_RX_FRAME_CAPACITY];
  char *fields[6];
  char *cursor;
  uint8_t field_count = 0U;
  uint32_t sequence_value;
  uint32_t distance_value = 0U;
  uint32_t height_value = 0U;
  BtCommand_t command = {0};
  const char *reason = NULL;

  (void)snprintf(work, sizeof(work), "%s", frame);
  cursor = work;
  fields[field_count++] = cursor;
  while (*cursor != '\0')
  {
    if (*cursor == ',')
    {
      *cursor = '\0';
      if (field_count >= (sizeof(fields) / sizeof(fields[0])))
      {
        Bluetooth_SendLine("NACK,0,BAD_FORMAT\r\n");
        return;
      }
      fields[field_count++] = cursor + 1;
    }
    cursor++;
  }

  if ((field_count != 3U && field_count != 5U) || strcmp(fields[0], "CMD") != 0 ||
      !Bluetooth_ParseUnsigned(fields[1], BT_SEQUENCE_MAX, &sequence_value))
  {
    Bluetooth_SendLine("NACK,0,BAD_FORMAT\r\n");
    return;
  }
  command.sequence = (uint16_t)sequence_value;

  if (bt_sequence_valid && command.sequence == bt_last_sequence)
  {
    Bluetooth_SendLine(bt_last_response);
    return;
  }

  if (strcmp(fields[2], "FIXED") == 0 && field_count == 3U)
  {
    command.mode = BT_MODE_FIXED;
  }
  else if (strcmp(fields[2], "MANUAL") == 0 && field_count == 5U)
  {
    if (!Bluetooth_ParseUnsigned(fields[3], 1400U, &distance_value) ||
        !Bluetooth_ParseUnsigned(fields[4], 1600U, &height_value) ||
        distance_value < 400U || height_value == 0U)
    {
      reason = "RANGE";
    }
    else
    {
      command.mode = BT_MODE_MANUAL;
      command.distance_mm = (uint16_t)distance_value;
      command.height_mm = (uint16_t)height_value;
    }
  }
  else if (strcmp(fields[2], "RETRACT") == 0 && field_count == 3U)
  {
    command.mode = BT_MODE_RETRACT;
  }
  else if (strcmp(fields[2], "VISION") == 0 && field_count == 3U)
  {
    Bluetooth_SetModeIndicators(BT_MODE_VISION);
    reason = "NOT_READY";
  }
  else if (strcmp(fields[2], "FIXED") == 0 || strcmp(fields[2], "MANUAL") == 0 ||
           strcmp(fields[2], "RETRACT") == 0 || strcmp(fields[2], "VISION") == 0)
  {
    reason = "BAD_FORMAT";
  }
  else
  {
    reason = "UNKNOWN_CMD";
  }

  if (reason != NULL)
  {
    (void)snprintf(command.response, sizeof(command.response), "NACK,%u,%s\r\n",
                   (unsigned int)command.sequence, reason);
  }
  else
  {
    Bluetooth_SetModeIndicators(command.mode);
    (void)snprintf(command.response, sizeof(command.response), "ACK,%u,ACCEPTED\r\n",
                   (unsigned int)command.sequence);
  }

  bt_sequence_valid = true;
  bt_last_sequence = command.sequence;
  (void)snprintf(bt_last_response, sizeof(bt_last_response), "%s", command.response);
  Bluetooth_SendLine(command.response);
}

void Bluetooth_Init(void)
{
  bt_rx_length = 0U;
  bt_rx_frame_ready = false;
  bt_rx_overflow = false;
  bt_sequence_valid = false;
  bt_vision_flash_steps = 0U;
  bt_last_response[0] = '\0';
  Bluetooth_SetModeIndicators(BT_MODE_NONE);
  if (HAL_UART_Receive_IT(&huart4, &bt_rx_byte, 1U) != HAL_OK)
  {
    Error_Handler();
  }
}

void Bluetooth_Process(void)
{
  char frame[BT_RX_FRAME_CAPACITY];
  bool overflow;
  uint8_t length;

  if (bt_vision_flash_steps > 0U &&
      (int32_t)(HAL_GetTick() - bt_vision_next_toggle) >= 0)
  {
    bt_vision_led_on = !bt_vision_led_on;
    HAL_GPIO_WritePin(GPIOB, LED_STATUS_Pin,
                      bt_vision_led_on ? GPIO_PIN_RESET : GPIO_PIN_SET);
    bt_vision_flash_steps--;
    bt_vision_next_toggle = HAL_GetTick() + 100U;
  }

  __disable_irq();
  if (!bt_rx_frame_ready)
  {
    __enable_irq();
    return;
  }
  length = bt_rx_length;
  overflow = bt_rx_overflow;
  memcpy(frame, (const void *)bt_rx_buffer, length + 1U);
  bt_rx_length = 0U;
  bt_rx_frame_ready = false;
  bt_rx_overflow = false;
  __enable_irq();

  if (overflow)
  {
    Bluetooth_SendLine("NACK,0,BAD_FORMAT\r\n");
    return;
  }
  Bluetooth_HandleFrame(frame);
}

void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart)
{
  if (huart->Instance == UART4)
  {
    if (!bt_rx_frame_ready)
    {
      if (bt_rx_byte == '\n')
      {
        if (bt_rx_length > 0U && bt_rx_buffer[bt_rx_length - 1U] == '\r')
        {
          bt_rx_length--;
        }
        bt_rx_buffer[bt_rx_length] = '\0';
        bt_rx_frame_ready = true;
      }
      else if (!bt_rx_overflow)
      {
        if ((bt_rx_byte < 0x20U && bt_rx_byte != '\r') || bt_rx_byte > 0x7EU)
        {
          bt_rx_overflow = true;
        }
        else if (bt_rx_length < (BT_RX_FRAME_CAPACITY - 1U))
        {
          bt_rx_buffer[bt_rx_length++] = (char)bt_rx_byte;
        }
        else
        {
          bt_rx_overflow = true;
        }
      }
    }

    if (HAL_UART_Receive_IT(&huart4, &bt_rx_byte, 1U) != HAL_OK)
    {
      bt_rx_overflow = true;
    }
  }
}

void HAL_UART_ErrorCallback(UART_HandleTypeDef *huart)
{
  if (huart->Instance == UART4)
  {
    bt_rx_overflow = true;
    if (HAL_UART_Receive_IT(&huart4, &bt_rx_byte, 1U) != HAL_OK)
    {
      bt_rx_overflow = true;
    }
  }
}
