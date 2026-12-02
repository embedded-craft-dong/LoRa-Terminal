/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * File Name          : freertos.c
  * Description        : Code for freertos applications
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

/* Includes ------------------------------------------------------------------*/
#include "FreeRTOS.h"
#include "task.h"
#include "main.h"
#include "cmsis_os.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
  /* ZH: 产品接入点（Includes）；业务实现位于Application/Platform，CubeMX块外保持生成器所有。
   * EN: Product integration hook; behavior lives in Application/Platform. Keep generated regions outside USER blocks intact. */
#include "app_runtime.h" /* 启动任务通过运行时入口创建各业务任务/队列；不把所有业务循环塞进CubeMX默认任务。 */
#include "app_platform.h" /* 引入统一故障接口，用于RTOS资源失败和启动失败处理。 */
  /* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
/* USER CODE BEGIN Variables */

/* USER CODE END Variables */
/* Definitions for defaultTask */
osThreadId_t defaultTaskHandle;
const osThreadAttr_t defaultTask_attributes = {
  .name = "defaultTask",
  .stack_size = 1024 * 4,
  .priority = (osPriority_t) osPriorityNormal,
};

/* Private function prototypes -----------------------------------------------*/
/* USER CODE BEGIN FunctionPrototypes */

/* USER CODE END FunctionPrototypes */

void StartDefaultTask(void *argument);

extern void MX_USB_DEVICE_Init(void);
void MX_FREERTOS_Init(void); /* (MISRA C 2004 rule 8.1) */

/* Hook prototypes */
void vApplicationStackOverflowHook(xTaskHandle xTask, signed char *pcTaskName);
void vApplicationMallocFailedHook(void);

/* USER CODE BEGIN 4 */
  /* ZH: 产品接入点（4）；业务实现位于Application/Platform，CubeMX块外保持生成器所有。
   * EN: Product integration hook; behavior lives in Application/Platform. Keep generated regions outside USER blocks intact. */
void vApplicationStackOverflowHook(xTaskHandle task, signed char *name) /* FreeRTOS栈溢出钩子；由内核在配置的检查点调用，不是每次写栈都会立即触发的硬件保护。 */
{
  (void)task; (void)name; /* 显式弃用task和name参数以避免未使用警告；当前没有用它们记录具体是哪一个任务溢出，是诊断信息的实际限制。 */
  app_platform_fault(0xF003U); /* 栈溢出进入平台故障F003；出错上下文的栈可能已经受损，故障处理应尽量简单，不能保证任意破坏后都能完整记录。 */
}
  /* USER CODE END 4 */

/* USER CODE BEGIN 5 */
  /* ZH: 产品接入点（5）；业务实现位于Application/Platform，CubeMX块外保持生成器所有。
   * EN: Product integration hook; behavior lives in Application/Platform. Keep generated regions outside USER blocks intact. */
void vApplicationMallocFailedHook(void) /* FreeRTOS动态分配失败钩子；只有启用对应配置且内核分配路径调用它时才生效。 */
{
  app_platform_fault(0xF004U); /* 用F004区分内存分配失败与栈溢出，交给统一处理。 */
}
  /* USER CODE END 5 */

/**
  * @brief  FreeRTOS initialization
  * @param  None
  * @retval None
  */
void MX_FREERTOS_Init(void) {
  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  /* USER CODE BEGIN RTOS_MUTEX */
  /* add mutexes, ... */
  /* USER CODE END RTOS_MUTEX */

  /* USER CODE BEGIN RTOS_SEMAPHORES */
  /* add semaphores, ... */
  /* USER CODE END RTOS_SEMAPHORES */

  /* USER CODE BEGIN RTOS_TIMERS */
  /* start timers, add new ones, ... */
  /* USER CODE END RTOS_TIMERS */

  /* USER CODE BEGIN RTOS_QUEUES */
  /* add queues, ... */
  /* USER CODE END RTOS_QUEUES */

  /* Create the thread(s) */
  /* creation of defaultTask */
  defaultTaskHandle = osThreadNew(StartDefaultTask, NULL, &defaultTask_attributes);

  /* USER CODE BEGIN RTOS_THREADS */
  /* add threads, ... */
  /* USER CODE END RTOS_THREADS */

  /* USER CODE BEGIN RTOS_EVENTS */
  /* add events, ... */
  /* USER CODE END RTOS_EVENTS */

}

/* USER CODE BEGIN Header_StartDefaultTask */
/**
  * @brief  Function implementing the defaultTask thread.
  * @param  argument: Not used
  * @retval None
  */
/* USER CODE END Header_StartDefaultTask */
void StartDefaultTask(void *argument)
{
  /* init code for USB_DEVICE */
  MX_USB_DEVICE_Init();
  /* USER CODE BEGIN StartDefaultTask */
  /* ZH: 产品接入点（StartDefaultTask）；业务实现位于Application/Platform，CubeMX块外保持生成器所有。
   * EN: Product integration hook; behavior lives in Application/Platform. Keep generated regions outside USER blocks intact. */
  if (!app_runtime_start()) app_platform_fault(0xF002U); /* 默认任务调用app_runtime_start，失败才进入F002故障；成功意味着运行时资源/任务创建流程返回成功，不表示所有外设和用户功能已经实测成功。 */
  osThreadExit(); /* 启动职责完成后退出默认任务，避免再空转一条多余循环；不是停止整个调度器。 */
  /* USER CODE END StartDefaultTask */
}

/* Private application code --------------------------------------------------*/
/* USER CODE BEGIN Application */

/* USER CODE END Application */

