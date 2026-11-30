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

/* USER CODE BEGIN EFP */

/* USER CODE END EFP */

/* Private defines -----------------------------------------------------------*/
#define STEP_A_Pin GPIO_PIN_2
#define STEP_A_GPIO_Port GPIOC
#define DIR_A_Pin GPIO_PIN_3
#define DIR_A_GPIO_Port GPIOC
#define EN_A_SAFE_INPUT_Pin GPIO_PIN_2
#define EN_A_SAFE_INPUT_GPIO_Port GPIOA
#define EN_B_SAFE_INPUT_Pin GPIO_PIN_3
#define EN_B_SAFE_INPUT_GPIO_Port GPIOA
#define STEP_B_Pin GPIO_PIN_4
#define STEP_B_GPIO_Port GPIOC
#define DIR_B_Pin GPIO_PIN_5
#define DIR_B_GPIO_Port GPIOC
#define LED_RUN_Pin GPIO_PIN_0
#define LED_RUN_GPIO_Port GPIOB
#define LED_STATUS_Pin GPIO_PIN_1
#define LED_STATUS_GPIO_Port GPIOB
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
