#include "stm32f4xx.h"
#include "tilt_sender.h"
#include "../../Common/tilt_protocol.h"
#include <math.h>

static TiltParser parser;
static TiltMessage state = {TILT_DATA, 0, 0, 0, 0, 0};
static volatile uint32_t pending_token;
static volatile uint8_t tx_busy, tx_pos;
static uint8_t tx[TILT_FRAME_SIZE];
static uint32_t last_send;

void TiltSender_Init(void)
{
  GPIO_InitTypeDef gpio;
  USART_InitTypeDef uart;
  TIM_TimeBaseInitTypeDef timer;
  NVIC_InitTypeDef irq;
  RCC_AHB1PeriphClockCmd(RCC_AHB1Periph_GPIOC, ENABLE);
  RCC_APB1PeriphClockCmd(RCC_APB1Periph_UART4 | RCC_APB1Periph_TIM2, ENABLE);
  GPIO_StructInit(&gpio);
  gpio.GPIO_Pin = GPIO_Pin_10 | GPIO_Pin_11;
  gpio.GPIO_Mode = GPIO_Mode_AF;
  gpio.GPIO_OType = GPIO_OType_PP;
  gpio.GPIO_PuPd = GPIO_PuPd_UP;
  gpio.GPIO_Speed = GPIO_Speed_50MHz;
  GPIO_PinAFConfig(GPIOC, GPIO_PinSource10, GPIO_AF_UART4);
  GPIO_PinAFConfig(GPIOC, GPIO_PinSource11, GPIO_AF_UART4);
  GPIO_Init(GPIOC, &gpio);
  USART_StructInit(&uart);
  uart.USART_BaudRate = TILT_BAUD;
  USART_Init(UART4, &uart);
  USART_Cmd(UART4, ENABLE);
  irq.NVIC_IRQChannel = UART4_IRQn;
  irq.NVIC_IRQChannelPreemptionPriority = 2;
  irq.NVIC_IRQChannelSubPriority = 0;
  irq.NVIC_IRQChannelCmd = ENABLE;
  NVIC_Init(&irq);
  USART_ITConfig(UART4, USART_IT_RXNE, ENABLE);
  /* Free-running 0.1 ms ticks independent of AX_Delay's SysTick ownership.
     Existing 168 MHz clock tree: APB1 timers = 84 MHz. */
  TIM_TimeBaseStructInit(&timer);
  timer.TIM_Prescaler = 8399;
  timer.TIM_Period = 0xFFFFFFFFU;
  TIM_TimeBaseInit(TIM2, &timer);
  TIM_Cmd(TIM2, ENABLE);
}

void UART4_IRQHandler(void)
{
  uint32_t sr = UART4->SR;
  if (sr & (USART_SR_RXNE | USART_SR_ORE | USART_SR_NE | USART_SR_FE | USART_SR_PE)) {
    uint8_t byte = (uint8_t)UART4->DR;
    TiltMessage message;
    if (sr & (USART_SR_ORE | USART_SR_NE | USART_SR_FE | USART_SR_PE)) parser.count = 0;
    else if (TiltFeed(&parser, byte, &message) && message.type == TILT_RESET)
      pending_token = message.token;
  }
  if ((UART4->SR & USART_SR_TXE) && (UART4->CR1 & USART_CR1_TXEIE)) {
    if (tx_pos < TILT_FRAME_SIZE) UART4->DR = tx[tx_pos++];
    else { UART4->CR1 &= ~USART_CR1_TXEIE; tx_busy = 0; }
  }
}

void TiltSender_Process(void)
{
  uint32_t token, mask = __get_PRIMASK();
  uint32_t now = TIM2->CNT;
  __disable_irq();
  token = pending_token;
  pending_token = 0;
  __set_PRIMASK(mask);
  if (token && token != state.token) {
    state.token = token;
    state.peak = 0;
    state.current = 0;
    state.valid = 0;
    last_send = now - 2000U;
  }
  if (now - last_send < 2000U || tx_busy) return;
  last_send = now;
  TiltEncode(tx, &state);
  state.seq++;
  tx_pos = 0;
  tx_busy = 1;
  USART_ITConfig(UART4, USART_IT_TXE, ENABLE);
}

void TiltSender_Sample(float angle, int valid)
{
  /* Apply reset before counting this sample; never modify leveling feedback. */
  TiltSender_Process();
  state.valid = valid ? 1 : 0;
  if (valid) {
    state.current = (uint16_t)(fabsf(angle) * 10.0f + 0.5f);
    if (state.current > 900U) state.current = 900U;
    if (state.current > state.peak) state.peak = state.current;
  }
  TiltSender_Process();
}
