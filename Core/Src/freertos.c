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
#include <stdio.h>
#include "spif.h"
#include "spi.h"
#include "settings.h"
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

spif_t flash;
static SettingsJob_t settings_job;
/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
/* USER CODE BEGIN Variables */

/* USER CODE END Variables */
/* Definitions for defaultTask */
osThreadId_t defaultTaskHandle;
const osThreadAttr_t defaultTask_attributes = {
  .name = "defaultTask",
  .stack_size = 128 * 4,
  .priority = (osPriority_t) osPriorityNormal,
};

/* Private function prototypes -----------------------------------------------*/
/* USER CODE BEGIN FunctionPrototypes */

/* USER CODE END FunctionPrototypes */

void StartDefaultTask(void *argument);

void MX_FREERTOS_Init(void); /* (MISRA C 2004 rule 8.1) */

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
  /* USER CODE BEGIN StartDefaultTask */
  /* Infinite loop */
  SettingsResult_e result;
  int once = 0;

  spif_err_t res = spif_init(&flash, &hspi1, SPI1_CS_GPIO_Port, SPI1_CS_Pin);
  if (res != SPIF_ERR_NONE)
  {
    printf("spif ERR=init\r\n");
    Error_Handler();
  }
  settings_load_nb(&settings_async_io, 0x0A0000, &settings_job);
  //settings_save_nb(&settings_async_io, 0, 99, 12, &settings_job);
  uint32_t now = HAL_GetTick();
  for(;;)
  {
    result = settings_process(&settings_job);
    if(result != SETTINGS_BUSY && result != SETTINGS_IDLE)
    {
      if (result == SETTINGS_OK)
        {
          if (settings_job.saving)
          {
              printf("save ok sample_ms:%u, alarm_limit:%u\r\n",
                    (unsigned)settings_job.sample_ms,
                    (unsigned)settings_job.alarm_limit);
          }
          else
          {
              printf("load ok sample_ms:%u, alarm_limit:%u, slot:%u\r\n",
                    (unsigned)settings_job.loaded.sample_ms,
                    (unsigned)settings_job.loaded.alarm_limit,
                    (unsigned)settings_job.loaded_slot);
          }
        }
        else if (result == SETTINGS_EMPTY)
        {
          printf("two slot all no setting\r\n");
          printf("will set default setting\r\n");
          settings_save_nb(&settings_async_io, 0x0A0000, 99, 12, &settings_job);
        }
        else
        {
          printf("job err\r\n");
        }
    }
      
        
      
    
    

    if ((result == SETTINGS_IDLE) && (int32_t)(HAL_GetTick() - now) >= 3000)
    {
      now = HAL_GetTick();
      if (once == 0)
      {
        once = 1;
        SettingsResult_e res = settings_load_nb(&settings_async_io, 0x0A0000, &settings_job);
        
      }
      else if (once == 1)
      {
        once = 2;
        SettingsResult_e res = settings_save_nb(&settings_async_io, 0x0A0000, 11, 22, &settings_job);
       
      }
      else if (once == 2)
      {
        once = 3;
        SettingsResult_e res = settings_load_nb(&settings_async_io, 0x0A0000, &settings_job);
      } else if (once == 3)
      {
        once = -1;
        SettingsResult_e res = settings_load_nb(&settings_async_io, 0x0A0000, &settings_job);
      }
    }
    osDelay(1);
  }
  /* USER CODE END StartDefaultTask */
}

/* Private application code --------------------------------------------------*/
/* USER CODE BEGIN Application */

/* USER CODE END Application */

