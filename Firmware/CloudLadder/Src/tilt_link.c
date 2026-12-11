#include "tilt_link.h"
#include "oled_display.h"
#include "serial_control.h"
#include "../../Common/tilt_protocol.h"
#include <stdio.h>

extern UART_HandleTypeDef huart2;
static UART_HandleTypeDef tilt_uart;
static volatile uint8_t rx[256];
static volatile uint16_t head, tail;
static volatile bool rx_error;
static TiltParser parser;
static uint32_t last_rx, reset_started, last_tx, reset_token;
static uint16_t last_seq, peak;
static uint32_t last_token;
static bool received, sensor_valid, resetting, reset_failed;

void TiltLink_Init(void)
{
  GPIO_InitTypeDef gpio = {0};
  __HAL_RCC_GPIOC_CLK_ENABLE();
  __HAL_RCC_UART4_CLK_ENABLE();
  gpio.Pin = GPIO_PIN_10 | GPIO_PIN_11;
  gpio.Mode = GPIO_MODE_AF_PP;
  gpio.Pull = GPIO_PULLUP;
  gpio.Speed = GPIO_SPEED_FREQ_HIGH;
  gpio.Alternate = GPIO_AF8_UART4;
  HAL_GPIO_Init(GPIOC, &gpio);
  tilt_uart.Instance = UART4;
  tilt_uart.Init.BaudRate = TILT_BAUD;
  tilt_uart.Init.WordLength = UART_WORDLENGTH_8B;
  tilt_uart.Init.StopBits = UART_STOPBITS_1;
  tilt_uart.Init.Parity = UART_PARITY_NONE;
  tilt_uart.Init.Mode = UART_MODE_TX_RX;
  tilt_uart.Init.HwFlowCtl = UART_HWCONTROL_NONE;
  tilt_uart.Init.OverSampling = UART_OVERSAMPLING_16;
  if (HAL_UART_Init(&tilt_uart) != HAL_OK) Error_Handler();
  HAL_NVIC_SetPriority(UART4_IRQn, 7U, 0U);
  HAL_NVIC_EnableIRQ(UART4_IRQn);
  /* Dedicated IRQ ring; USART2 HAL callbacks remain owned by serial_control. */
  UART4->CR1 |= USART_CR1_RXNEIE;
  OledDisplay_SetTiltTenths(0, false);
}

void UART4_IRQHandler(void)
{
  uint32_t sr = UART4->SR;
  if (sr & (USART_SR_RXNE | USART_SR_ORE | USART_SR_NE | USART_SR_FE | USART_SR_PE)) {
    uint8_t byte = (uint8_t)UART4->DR;
    uint16_t next = (uint16_t)((head + 1U) & 255U);
    if (sr & (USART_SR_ORE | USART_SR_NE | USART_SR_FE | USART_SR_PE)) rx_error = true;
    else if (next == tail) rx_error = true;
    else { rx[head] = byte; head = next; }
  }
}

bool TiltLink_Reset(uint32_t token)
{
  if (!token) return false;
  if ((resetting || reset_failed) && reset_token == token) return true;
  reset_token = token;
  resetting = true;
  reset_failed = false;
  reset_started = HAL_GetTick();
  last_tx = reset_started - 300U;
  OledDisplay_SetTiltTenths(0, false);
  return true;
}

void TiltLink_Process(void)
{
  TiltMessage message;
  uint32_t now = HAL_GetTick();
  char response[64];
  if (rx_error) {
    uint32_t mask = __get_PRIMASK();
    __disable_irq();
    tail = head;
    rx_error = false;
    __set_PRIMASK(mask);
    parser.count = 0;
    sensor_valid = false;
  }
  while (tail != head) {
    uint8_t byte = rx[tail];
    tail = (uint16_t)((tail + 1U) & 255U);
    if (!TiltFeed(&parser, byte, &message) || message.type != TILT_DATA) continue;
    if (received && message.seq == last_seq && message.token == last_token) continue;
    received = true;
    last_rx = now;
    last_seq = message.seq;
    last_token = message.token;
    sensor_valid = message.valid != 0;
    peak = message.peak;
    if ((resetting || reset_failed) && message.token == reset_token) {
      resetting = false;
      reset_failed = false;
      (void)snprintf(response, sizeof(response), "ACK,TILT,RESET,%lu\r\n", (unsigned long)reset_token);
      (void)HAL_UART_Transmit(&huart2, (uint8_t *)response, (uint16_t)strlen(response), 50U);
    }
  }
  if (resetting && now - reset_started >= 5000U) {
    resetting = false;
    reset_failed = true;
    (void)snprintf(response, sizeof(response), "NACK,TILT,TIMEOUT,%lu\r\n", (unsigned long)reset_token);
    (void)HAL_UART_Transmit(&huart2, (uint8_t *)response, (uint16_t)strlen(response), 50U);
  }
  if (resetting && now - last_tx >= 300U) {
    uint8_t frame[TILT_FRAME_SIZE];
    TiltMessage request = {TILT_RESET, 0, 0, 0, 0, 0};
    request.token = reset_token;
    TiltEncode(frame, &request);
    last_tx = now;
    (void)HAL_UART_Transmit(&tilt_uart, frame, sizeof(frame), 25U);
  }
  OledDisplay_SetTiltTenths((int16_t)peak,
      received && sensor_valid && !resetting && !reset_failed && now - last_rx <= 1500U);
}
