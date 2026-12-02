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

/* Exported functions prototypes ---------------------------------------------*/
void Error_Handler(void);

/* USER CODE BEGIN EFP */

/* USER CODE END EFP */

/* Private defines -----------------------------------------------------------*/
#define ACC_INT_Pin GPIO_PIN_13
#define ACC_INT_GPIO_Port GPIOC
#define ACC_INT_EXTI_IRQn EXTI15_10_IRQn
#define BAT_SENSE_Pin GPIO_PIN_0
#define BAT_SENSE_GPIO_Port GPIOC
#define HEADPHONE_DETECT_Pin GPIO_PIN_1
#define HEADPHONE_DETECT_GPIO_Port GPIOC
#define MCU_CHG_PGOOD_N_Pin GPIO_PIN_2
#define MCU_CHG_PGOOD_N_GPIO_Port GPIOC
#define MCU_CHG_STAT_N_Pin GPIO_PIN_3
#define MCU_CHG_STAT_N_GPIO_Port GPIOC
#define LA0_Pin GPIO_PIN_4
#define LA0_GPIO_Port GPIOA
#define LA1_Pin GPIO_PIN_5
#define LA1_GPIO_Port GPIOA
#define LA2_Pin GPIO_PIN_6
#define LA2_GPIO_Port GPIOA
#define LA3_Pin GPIO_PIN_7
#define LA3_GPIO_Port GPIOA
#define TOUCH_INT_Pin GPIO_PIN_4
#define TOUCH_INT_GPIO_Port GPIOC
#define TOUCH_INT_EXTI_IRQn EXTI4_IRQn
#define TOUCH_RST_Pin GPIO_PIN_5
#define TOUCH_RST_GPIO_Port GPIOC
#define ENC_PUSH_Pin GPIO_PIN_7
#define ENC_PUSH_GPIO_Port GPIOE
#define POWER_KEY_Pin GPIO_PIN_8
#define POWER_KEY_GPIO_Port GPIOE
#define POWER_KEY_EXTI_IRQn EXTI9_5_IRQn
#define POWER_HOLD_Pin GPIO_PIN_9
#define POWER_HOLD_GPIO_Port GPIOE
#define MOTOR_EN_Pin GPIO_PIN_10
#define MOTOR_EN_GPIO_Port GPIOE
#define AMP_EN_Pin GPIO_PIN_11
#define AMP_EN_GPIO_Port GPIOE
#define WIFI_EN_Pin GPIO_PIN_12
#define WIFI_EN_GPIO_Port GPIOE
#define WIFI_BOOT_Pin GPIO_PIN_13
#define WIFI_BOOT_GPIO_Port GPIOE
#define SCREEN_SD_CS_Pin GPIO_PIN_14
#define SCREEN_SD_CS_GPIO_Port GPIOE
#define SCREEN_POWER_EN_Pin GPIO_PIN_15
#define SCREEN_POWER_EN_GPIO_Port GPIOE
#define ES8388_IIC2_SCL_Pin GPIO_PIN_10
#define ES8388_IIC2_SCL_GPIO_Port GPIOB
#define ES8388_IIC2_SDA_Pin GPIO_PIN_11
#define ES8388_IIC2_SDA_GPIO_Port GPIOB
#define Lora_UART_Tx_Pin GPIO_PIN_8
#define Lora_UART_Tx_GPIO_Port GPIOD
#define Lora_UART_RX_Pin GPIO_PIN_9
#define Lora_UART_RX_GPIO_Port GPIOD
#define LCD_BL_Pin GPIO_PIN_12
#define LCD_BL_GPIO_Port GPIOD
#define TOUCH_BUS_EN_Pin GPIO_PIN_13
#define TOUCH_BUS_EN_GPIO_Port GPIOD
#define USB_500MA_EN_Pin GPIO_PIN_14
#define USB_500MA_EN_GPIO_Port GPIOD
#define FUEL_ALERT_N_Pin GPIO_PIN_15
#define FUEL_ALERT_N_GPIO_Port GPIOD
#define FUEL_ALERT_N_EXTI_IRQn EXTI15_10_IRQn
#define LORA_AUX_Pin GPIO_PIN_0
#define LORA_AUX_GPIO_Port GPIOD
#define LORA_AUX_EXTI_IRQn EXTI0_IRQn
#define LORA_M0_Pin GPIO_PIN_1
#define LORA_M0_GPIO_Port GPIOD
#define LCD_CS_Pin GPIO_PIN_3
#define LCD_CS_GPIO_Port GPIOD
#define LCD_DC_Pin GPIO_PIN_4
#define LCD_DC_GPIO_Port GPIOD
#define LCD_RST_Pin GPIO_PIN_5
#define LCD_RST_GPIO_Port GPIOD
#define LORA_M1_Pin GPIO_PIN_6
#define LORA_M1_GPIO_Port GPIOD
#define SD_DETECT_Pin GPIO_PIN_7
#define SD_DETECT_GPIO_Port GPIOD
#define SD_DETECT_EXTI_IRQn EXTI9_5_IRQn
#define ESP32_UART_TX_Pin GPIO_PIN_6
#define ESP32_UART_TX_GPIO_Port GPIOB
#define ESP32_UART_RX_Pin GPIO_PIN_7
#define ESP32_UART_RX_GPIO_Port GPIOB
#define TOUCH_IIC1_SCL_Pin GPIO_PIN_8
#define TOUCH_IIC1_SCL_GPIO_Port GPIOB
#define TOUCH_IIC1_SDA_Pin GPIO_PIN_9
#define TOUCH_IIC1_SDA_GPIO_Port GPIOB

/* USER CODE BEGIN Private defines */

/* USER CODE END Private defines */

#ifdef __cplusplus
}
#endif

#endif /* __MAIN_H */
