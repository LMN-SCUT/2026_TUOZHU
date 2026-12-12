#include "status_indicator.h"

#include "serial_control.h"
#include "stepper_control.h"

void StatusIndicator_Init(void)
{
  HAL_GPIO_WritePin(GPIOB, LED_RUN_Pin | LED_STATUS_Pin, GPIO_PIN_SET);
  HAL_GPIO_WritePin(BUZZER_GPIO_Port, BUZZER_Pin, GPIO_PIN_RESET);
}

void StatusIndicator_Process(void)
{
  bool running = SerialControl_IsRemote() && StepperControl_IsMoving();

  if (running)
  {
    HAL_GPIO_WritePin(GPIOB, LED_RUN_Pin, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(GPIOB, LED_STATUS_Pin, GPIO_PIN_SET);

    /* Temporarily disabled for bench testing; keep buzzer output low. */
    HAL_GPIO_WritePin(BUZZER_GPIO_Port, BUZZER_Pin, GPIO_PIN_RESET);
  }
  else
  {
    HAL_GPIO_WritePin(GPIOB, LED_RUN_Pin, GPIO_PIN_SET);
    HAL_GPIO_WritePin(GPIOB, LED_STATUS_Pin,
                      SerialControl_IsIdle() ? GPIO_PIN_RESET : GPIO_PIN_SET);
    HAL_GPIO_WritePin(BUZZER_GPIO_Port, BUZZER_Pin, GPIO_PIN_RESET);
  }

}
