#include "serial_control.h"
#include "stepper_control.h"
#include "oled_display.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define SERIAL_RX_FRAME_CAPACITY 80U
#define SERIAL_TX_TIMEOUT_MS 50U
#define CONTROL_SEQUENCE_MAX 65535UL
#define CONTROL_TIMEOUT_MS 500U
#define CONTROL_RATE_LIMIT 10000L
#define TARGET_HEIGHT_MAX_MM 1600UL
#define TARGET_SPAN_MIN_MM 400UL
#define TARGET_SPAN_MAX_MM 1400UL
#define TEST_MODE_SWITCHING 0U

extern UART_HandleTypeDef huart2;

typedef enum
{
  CONTROL_MODE_IDLE = 0,
  CONTROL_MODE_REMOTE,
  CONTROL_MODE_VISION
} ControlMode_t;

typedef struct
{
  uint16_t sequence;
  int16_t elevation_steps_s;
  int16_t extension_steps_s;
  int16_t reel_steps_s;
  char response[48];
} ControlFrame_t;

static uint8_t rx_byte;
static volatile char rx_frame[SERIAL_RX_FRAME_CAPACITY];
static volatile uint8_t rx_length;
static volatile bool rx_ready;
static volatile bool rx_overflow;
static ControlMode_t control_mode = CONTROL_MODE_IDLE;
static uint32_t last_control_frame_tick;
static bool sequence_valid;
static uint16_t last_sequence;
static char last_sequence_response[48];
static uint16_t target_height_mm;
static uint16_t target_span_mm;
static bool target_position_valid;
static bool tilt_data_received;
static uint32_t last_tilt_tick;

const char *SerialControl_GetModeName(void)
{
  switch (control_mode)
  {
    case CONTROL_MODE_IDLE:
      return "IDLE";
    case CONTROL_MODE_REMOTE:
      return "REMOTE";
    case CONTROL_MODE_VISION:
      return "VISION";
    default:
      return "UNKNOWN";
  }
}

bool SerialControl_IsIdle(void)
{
  return control_mode == CONTROL_MODE_IDLE;
}

bool SerialControl_IsRemote(void)
{
  return control_mode == CONTROL_MODE_REMOTE;
}

static void SerialControl_SendLine(const char *line)
{
  (void)HAL_UART_Transmit(&huart2, (uint8_t *)line, (uint16_t)strlen(line), SERIAL_TX_TIMEOUT_MS);
}

static bool ParseUnsigned(const char *text, uint32_t maximum, uint32_t *value)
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

static bool ParseSignedRate(const char *text, int16_t *value)
{
  const char *digits = text;
  uint32_t magnitude;
  int32_t signed_value;

  if (*digits == '-')
  {
    digits++;
    if (!ParseUnsigned(digits, (uint32_t)CONTROL_RATE_LIMIT, &magnitude) || magnitude == 0U)
    {
      return false;
    }
    signed_value = -(int32_t)magnitude;
  }
  else
  {
    if (*digits == '+')
    {
      digits++;
    }
    if (!ParseUnsigned(digits, (uint32_t)CONTROL_RATE_LIMIT, &magnitude))
    {
      return false;
    }
    signed_value = (int32_t)magnitude;
  }

  *value = (int16_t)signed_value;
  return true;
}

static uint8_t SplitFields(char *text, char **fields, uint8_t capacity)
{
  uint8_t count = 1U;
  char *cursor = text;
  fields[0] = text;

  while (*cursor != '\0')
  {
    if (*cursor == ',')
    {
      *cursor = '\0';
      if (count >= capacity)
      {
        return 0U;
      }
      fields[count++] = cursor + 1;
    }
    cursor++;
  }
  return count;
}

static void SetMode(ControlMode_t mode)
{
  control_mode = mode;
  StepperControl_Stop();
}

static void HandleModeCommand(char **fields, uint8_t count)
{
  const char *name;

  if (count != 2U)
  {
    SerialControl_SendLine("NACK,MODE,BAD_FORMAT\r\n");
    return;
  }
  if (strcmp(fields[1], "IDLE") == 0)
  {
    SetMode(CONTROL_MODE_IDLE);
    name = "IDLE";
  }
  else if (strcmp(fields[1], "REMOTE") == 0)
  {
#if TEST_MODE_SWITCHING
    if (control_mode != CONTROL_MODE_IDLE)
    {
      SerialControl_SendLine("NACK,MODE,GO_IDLE_FIRST\r\n");
      return;
    }
#endif
    SetMode(CONTROL_MODE_REMOTE);
    last_control_frame_tick = HAL_GetTick();
    name = "REMOTE";
  }
  else if (strcmp(fields[1], "VISION") == 0)
  {
#if TEST_MODE_SWITCHING
    if (control_mode != CONTROL_MODE_IDLE)
    {
      SerialControl_SendLine("NACK,MODE,GO_IDLE_FIRST\r\n");
      return;
    }
#endif
    SetMode(CONTROL_MODE_VISION);
    name = "VISION";
  }
  else
  {
    SerialControl_SendLine("NACK,MODE,UNKNOWN_MODE\r\n");
    return;
  }

  {
    char response[32];
    (void)snprintf(response, sizeof(response), "ACK,MODE,%s\r\n", name);
    SerialControl_SendLine(response);
  }
}

static void HandleControlCommand(char **fields, uint8_t count)
{
  uint32_t seq_value;
  uint16_t sequence;
  int16_t speeds[3];
  uint8_t i;
  ControlFrame_t frame = {0};
  const char *reason = NULL;

  if (count != 5U || !ParseUnsigned(fields[1], CONTROL_SEQUENCE_MAX, &seq_value))
  {
    SerialControl_SendLine("NACK,CTRL,BAD_FORMAT\r\n");
    return;
  }
  sequence = (uint16_t)seq_value;
  if (sequence_valid && sequence == last_sequence)
  {
    SerialControl_SendLine(last_sequence_response);
    return;
  }
  frame.sequence = sequence;

  if (control_mode != CONTROL_MODE_REMOTE)
  {
    reason = "NOT_REMOTE";
  }
  else
  {
    for (i = 0U; i < 3U; i++)
    {
      if (!ParseSignedRate(fields[i + 2U], &speeds[i]))
      {
        reason = "RANGE";
        break;
      }
    }
    if (reason == NULL)
    {
      frame.elevation_steps_s = speeds[0];
      frame.extension_steps_s = speeds[1];
      frame.reel_steps_s = speeds[2];
    }
  }

  if (reason != NULL)
  {
    (void)snprintf(frame.response, sizeof(frame.response), "NACK,%u,%s\r\n",
                   (unsigned int)sequence, reason);
  }
  else
  {
    StepperControl_SetSpeeds(frame.elevation_steps_s,
                             frame.extension_steps_s,
                             frame.reel_steps_s);
    last_control_frame_tick = HAL_GetTick();
    (void)snprintf(frame.response, sizeof(frame.response), "ACK,%u,REMOTE\r\n",
                   (unsigned int)sequence);
  }

  sequence_valid = true;
  last_sequence = sequence;
  (void)snprintf(last_sequence_response, sizeof(last_sequence_response), "%s", frame.response);
  SerialControl_SendLine(frame.response);
}

static void HandleTargetCommand(char **fields, uint8_t count)
{
  uint32_t height_value;
  uint32_t span_value;
  char response[48];

  if (count != 3U)
  {
    SerialControl_SendLine("NACK,TARGET,BAD_FORMAT\r\n");
    return;
  }
  if (!ParseUnsigned(fields[1], TARGET_HEIGHT_MAX_MM, &height_value) ||
      !ParseUnsigned(fields[2], TARGET_SPAN_MAX_MM, &span_value) ||
      span_value < TARGET_SPAN_MIN_MM)
  {
    SerialControl_SendLine("NACK,TARGET,RANGE\r\n");
    return;
  }

  target_height_mm = (uint16_t)height_value;
  target_span_mm = (uint16_t)span_value;
  target_position_valid = true;
  (void)snprintf(response, sizeof(response), "ACK,TARGET,%u,%u\r\n",
                 (unsigned int)target_height_mm,
                 (unsigned int)target_span_mm);
  SerialControl_SendLine(response);
}

static void HandleFrame(const char *frame)
{
  char work[SERIAL_RX_FRAME_CAPACITY];
  char *fields[6];
  uint8_t count;
  char response[48];

  (void)snprintf(work, sizeof(work), "%s", frame);
  count = SplitFields(work, fields, (uint8_t)(sizeof(fields) / sizeof(fields[0])));
  if (count == 0U)
  {
    SerialControl_SendLine("NACK,FRAME,BAD_FORMAT\r\n");
  }
  else if (strcmp(fields[0], "MODE") == 0)
  {
    HandleModeCommand(fields, count);
  }
  else if (strcmp(fields[0], "CTRL") == 0)
  {
    HandleControlCommand(fields, count);
  }
  else if (strcmp(fields[0], "TILT") == 0)
  {
    uint32_t current, peak, valid, token;
    if (count != 6U || strcmp(fields[1], "DATA") != 0 ||
        !ParseUnsigned(fields[2], 900U, &current) ||
        !ParseUnsigned(fields[3], 900U, &peak) || peak < current ||
        !ParseUnsigned(fields[4], 1U, &valid) ||
        !ParseUnsigned(fields[5], 0xFFFFFFFFUL, &token))
    {
      SerialControl_SendLine("NACK,TILT,BAD_FORMAT\r\n");
    }
    else
    {
      (void)token;
      last_tilt_tick = HAL_GetTick();
      tilt_data_received = true;
      OledDisplay_SetTiltTenths((int16_t)peak, valid != 0U);
    }
  }
  else if (strcmp(fields[0], "TARGET") == 0)
  {
    HandleTargetCommand(fields, count);
  }
  else
  {
    (void)snprintf(response, sizeof(response), "NACK,FRAME,UNKNOWN_CMD\r\n");
    SerialControl_SendLine(response);
  }
}

void SerialControl_Init(void)
{
  rx_length = 0U;
  rx_ready = false;
  rx_overflow = false;
  control_mode = CONTROL_MODE_IDLE;
  sequence_valid = false;
  last_sequence_response[0] = '\0';
  target_height_mm = 0U;
  target_span_mm = 0U;
  target_position_valid = false;
  tilt_data_received = false;
  last_tilt_tick = 0U;
  OledDisplay_SetTiltTenths(0, false);
  StepperControl_Stop();
  HAL_GPIO_WritePin(GPIOB, LED_RUN_Pin|LED_STATUS_Pin, GPIO_PIN_SET);
  if (HAL_UART_Receive_IT(&huart2, &rx_byte, 1U) != HAL_OK)
  {
    Error_Handler();
  }
}

void SerialControl_Process(void)
{
  char frame[SERIAL_RX_FRAME_CAPACITY];
  bool overflow;
  uint8_t length;

  if (tilt_data_received &&
      (uint32_t)(HAL_GetTick() - last_tilt_tick) > 1500U)
  {
    tilt_data_received = false;
    OledDisplay_SetTiltTenths(0, false);
  }

  if (control_mode == CONTROL_MODE_REMOTE &&
      (uint32_t)(HAL_GetTick() - last_control_frame_tick) > CONTROL_TIMEOUT_MS)
  {
    SetMode(CONTROL_MODE_IDLE);
    SerialControl_SendLine("STATE,IDLE,TIMEOUT\r\n");
  }

  __disable_irq();
  if (!rx_ready)
  {
    __enable_irq();
    return;
  }
  length = rx_length;
  overflow = rx_overflow;
  memcpy(frame, (const void *)rx_frame, length + 1U);
  rx_length = 0U;
  rx_ready = false;
  rx_overflow = false;
  __enable_irq();

  if (overflow)
  {
    SerialControl_SendLine("NACK,FRAME,OVERFLOW\r\n");
    return;
  }
  HandleFrame(frame);
}

bool SerialControl_GetTargetPosition(uint16_t *height_mm, uint16_t *span_mm)
{
  if (!target_position_valid || height_mm == NULL || span_mm == NULL)
  {
    return false;
  }
  *height_mm = target_height_mm;
  *span_mm = target_span_mm;
  return true;
}

void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart)
{
  if (huart->Instance != USART2)
  {
    return;
  }

  if (!rx_ready)
  {
    if (rx_byte == '\n')
    {
      if (rx_length > 0U && rx_frame[rx_length - 1U] == '\r')
      {
        rx_length--;
      }
      rx_frame[rx_length] = '\0';
      rx_ready = true;
    }
    else if (!rx_overflow)
    {
      if (rx_byte >= 0x20U && rx_byte <= 0x7EU && rx_length < SERIAL_RX_FRAME_CAPACITY - 1U)
      {
        rx_frame[rx_length++] = (char)rx_byte;
      }
      else
      {
        rx_overflow = true;
      }
    }
  }

  if (HAL_UART_Receive_IT(&huart2, &rx_byte, 1U) != HAL_OK)
  {
    rx_overflow = true;
  }
}

void HAL_UART_ErrorCallback(UART_HandleTypeDef *huart)
{
  if (huart->Instance == USART2)
  {
    rx_overflow = true;
    if (HAL_UART_Receive_IT(&huart2, &rx_byte, 1U) != HAL_OK)
    {
      rx_overflow = true;
    }
  }
}
