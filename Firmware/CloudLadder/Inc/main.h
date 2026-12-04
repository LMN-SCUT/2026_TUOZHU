/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.h
  * @brief          : Header for main.c file.
  *                   This file contains the common defines of the application.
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

/* Define to prevent recursive inclusion -------------------------------------*/
#ifndef __MAIN_H
#define __MAIN_H

#ifdef __cplusplus
extern "C" {
#endif

/* Includes ------------------------------------------------------------------*/
#include "stm32f4xx_hal.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */

/* USER CODE END Includes */

/* Exported types ------------------------------------------------------------*/
/* USER CODE BEGIN ET */

/* USER CODE END ET */

/* Exported constants --------------------------------------------------------*/
/* USER CODE BEGIN EC */

/* USER CODE END EC */

/* Exported macro ------------------------------------------------------------*/
/* USER CODE BEGIN EM */

/* USER CODE END EM */

void HAL_TIM_MspPostInit(TIM_HandleTypeDef *htim);

/* Exported functions prototypes ---------------------------------------------*/
void Error_Handler(void);
void SerialControl_Init(void);
void SerialControl_Process(void);
void StepperControl_Init(void);
void StepperControl_SetSpeeds(int16_t elevation_steps_s,
                              int16_t extension_steps_s,
                              int16_t reel_steps_s);
void StepperControl_Stop(void);
void StepperControl_Tick(void);

/* USER CODE BEGIN EFP */

/* USER CODE END EFP */

/* Private defines -----------------------------------------------------------*/
#define STEP_EXTENSION_Pin GPIO_PIN_2
#define STEP_EXTENSION_GPIO_Port GPIOC
#define DIR_EXTENSION_Pin GPIO_PIN_3
#define DIR_EXTENSION_GPIO_Port GPIOC
#define STEP_REEL_Pin GPIO_PIN_2
#define STEP_REEL_GPIO_Port GPIOA
#define DIR_REEL_Pin GPIO_PIN_3
#define DIR_REEL_GPIO_Port GPIOA
#define STEP_ELEVATION_Pin GPIO_PIN_4
#define STEP_ELEVATION_GPIO_Port GPIOC
#define DIR_ELEVATION_Pin GPIO_PIN_5
#define DIR_ELEVATION_GPIO_Port GPIOC
#define LED_RUN_Pin GPIO_PIN_0
#define LED_RUN_GPIO_Port GPIOB
#define LED_STATUS_Pin GPIO_PIN_1
#define LED_STATUS_GPIO_Port GPIOB
#define BUZZER_Pin GPIO_PIN_0
#define BUZZER_GPIO_Port GPIOE
#define LIMIT_1_NC_Pin GPIO_PIN_11
#define LIMIT_1_NC_GPIO_Port GPIOA
#define LIMIT_2_NC_Pin GPIO_PIN_12
#define LIMIT_2_NC_GPIO_Port GPIOA
#define ESTOP_AUX_NC_Pin GPIO_PIN_2
#define ESTOP_AUX_NC_GPIO_Port GPIOD

/* USER CODE BEGIN Private defines */

/* USER CODE END Private defines */

#ifdef __cplusplus
}
#endif

#endif /* __MAIN_H */
