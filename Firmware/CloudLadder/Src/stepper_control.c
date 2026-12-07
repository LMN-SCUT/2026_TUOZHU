#include "stepper_control.h"

#define STEP_TIMER_TICK_HZ 20000U
#define STEP_RATE_LIMIT 10000
#define STEP_PULSE_TICKS 1U

typedef struct
{
  GPIO_TypeDef *step_port;
  uint16_t step_pin;
  GPIO_TypeDef *dir_port;
  uint16_t dir_pin;
  volatile int16_t requested_steps_s;
  uint32_t phase;
  uint8_t pulse_ticks_remaining;
  uint8_t direction_setup_ticks;
  uint8_t direction_valid;
  uint8_t direction_positive;
} StepperAxis_t;

TIM_HandleTypeDef htim6;
static StepperAxis_t axes[3] = {
    {GPIOC, STEP_ELEVATION_Pin, GPIOC, DIR_ELEVATION_Pin, 0, 0U, 0U, 0U, 0U, 0U},
    {GPIOC, STEP_EXTENSION_Pin, GPIOC, DIR_EXTENSION_Pin, 0, 0U, 0U, 0U, 0U, 0U},
    {GPIOA, STEP_REEL_Pin, GPIOA, DIR_REEL_Pin, 0, 0U, 0U, 0U, 0U, 0U}};

void StepperControl_Init(void)
{
  __HAL_RCC_TIM6_CLK_ENABLE();
  htim6.Instance = TIM6;
  /* APB1 timer clock = 84 MHz; /84 gives 1 MHz, /50 gives a 20 kHz tick. */
  htim6.Init.Prescaler = 83U;
  htim6.Init.CounterMode = TIM_COUNTERMODE_UP;
  htim6.Init.Period = 49U;
  htim6.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
  htim6.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;

  if (HAL_TIM_Base_Init(&htim6) != HAL_OK)
  {
    Error_Handler();
  }

  HAL_NVIC_SetPriority(TIM6_DAC_IRQn, 6U, 0U);
  HAL_NVIC_EnableIRQ(TIM6_DAC_IRQn);
  if (HAL_TIM_Base_Start_IT(&htim6) != HAL_OK)
  {
    Error_Handler();
  }
}

void StepperControl_SetSpeeds(int16_t elevation_steps_s,
                              int16_t extension_steps_s,
                              int16_t reel_steps_s)
{
  axes[0].requested_steps_s = elevation_steps_s;
  axes[1].requested_steps_s = extension_steps_s;
  axes[2].requested_steps_s = reel_steps_s;
}

void StepperControl_Stop(void)
{
  StepperControl_SetSpeeds(0, 0, 0);
}

bool StepperControl_IsMoving(void)
{
  return axes[0].requested_steps_s != 0 ||
         axes[1].requested_steps_s != 0 ||
         axes[2].requested_steps_s != 0;
}

void StepperControl_Tick(void)
{
  uint8_t i;

  for (i = 0U; i < 3U; i++)
  {
    StepperAxis_t *axis = &axes[i];
    int16_t requested = axis->requested_steps_s;
    uint32_t rate = (uint32_t)((requested < 0) ? -requested : requested);
    uint8_t pulse_due = 0U;

    if (rate == 0U)
    {
      axis->phase = 0U;
    }
    else
    {
      axis->phase += rate;
      if (axis->phase >= STEP_TIMER_TICK_HZ)
      {
        axis->phase -= STEP_TIMER_TICK_HZ;
        pulse_due = 1U;
      }
    }

    if (axis->pulse_ticks_remaining > 0U)
    {
      axis->pulse_ticks_remaining--;
      if (axis->pulse_ticks_remaining == 0U)
      {
        HAL_GPIO_WritePin(axis->step_port, axis->step_pin, GPIO_PIN_RESET);
      }
      continue;
    }

    if (rate == 0U)
    {
      continue;
    }

    if (!axis->direction_valid || axis->direction_positive != (requested > 0))
    {
      axis->direction_positive = (requested > 0);
      axis->direction_valid = 1U;
      HAL_GPIO_WritePin(axis->dir_port, axis->dir_pin,
                        axis->direction_positive ? GPIO_PIN_SET : GPIO_PIN_RESET);
      axis->phase = 0U;
      axis->direction_setup_ticks = 1U;
      continue;
    }

    if (axis->direction_setup_ticks > 0U)
    {
      axis->direction_setup_ticks--;
      continue;
    }

    if (pulse_due)
    {
      HAL_GPIO_WritePin(axis->step_port, axis->step_pin, GPIO_PIN_SET);
      axis->pulse_ticks_remaining = STEP_PULSE_TICKS;
    }
  }
}

void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim)
{
  if (htim->Instance == TIM6)
  {
    StepperControl_Tick();
  }
}
