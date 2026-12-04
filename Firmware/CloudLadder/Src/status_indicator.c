#include "status_indicator.h"

#include "serial_control.h"
#include "stepper_control.h"

#define BUZZER_PERIOD_MS 1000U
#define BUZZER_ON_MS 500U

void StatusIndicator_Init(void)
{
  HAL_GPIO_WritePin(GPIOB, LED_RUN_Pin | LED_STATUS_Pin, GPIO_PIN_SET);
  HAL_GPIO_WritePin(BUZZER_GPIO_Port, BUZZER_Pin, GPIO_PIN_RESET);
}

void StatusIndicator_Process(void)
{
  static uint32_t buzzer_cycle_start;
  static bool was_running;
  uint32_t phase;
  bool running = SerialControl_IsRemote() && StepperControl_IsMoving();

  if (running)
  {
    HAL_GPIO_WritePin(GPIOB, LED_RUN_Pin, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(GPIOB, LED_STATUS_Pin, GPIO_PIN_SET);

    if (!was_running)
    {
      buzzer_cycle_start = HAL_GetTick();
    }
    phase = (uint32_t)(HAL_GetTick() - buzzer_cycle_start) % BUZZER_PERIOD_MS;
    HAL_GPIO_WritePin(BUZZER_GPIO_Port, BUZZER_Pin,
                      (phase < BUZZER_ON_MS) ? GPIO_PIN_SET : GPIO_PIN_RESET);
  }
  else
  {
    HAL_GPIO_WritePin(GPIOB, LED_RUN_Pin, GPIO_PIN_SET);
    HAL_GPIO_WritePin(GPIOB, LED_STATUS_Pin,
                      SerialControl_IsIdle() ? GPIO_PIN_RESET : GPIO_PIN_SET);
    HAL_GPIO_WritePin(BUZZER_GPIO_Port, BUZZER_Pin, GPIO_PIN_RESET);
  }

  was_running = running;
}
