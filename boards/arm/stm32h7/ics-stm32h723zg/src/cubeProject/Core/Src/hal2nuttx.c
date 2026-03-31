#include "main.h"
#include <time.h>
#include <errno.h>
#include <stdbool.h>
#include <string.h>
#include <pthread.h>
#include <semaphore.h>
#include <Core/Inc/hal2nuttx.h>
#include <Core/Inc/hal2nuttx.tim.h>
#include <Core/Inc/hal2nuttx.adc.h>
// 返回自系统启动以来的毫秒数
#if 1
extern volatile clock_t g_system_ticks;
uint32_t HAL_GetTick(void)
{
     return g_system_ticks*10;
}
void HAL_Delay(uint32_t Delay)
{
   struct timespec req;
  struct timespec rem;
   req.tv_sec = Delay / 1000;
  req.tv_nsec = (Delay % 1000) * 1000000L;

  while (nanosleep(&req, &rem) == -1 && errno == EINTR)
  {
    req = rem;
  }
}
#endif
void Error_Handler(void)
{
  /* USER CODE BEGIN Error_Handler_Debug */
  /* User can add his own implementation to report the HAL error return state */
  __disable_irq();
  while (1)
  {
  }
  /* USER CODE END Error_Handler_Debug */
}
static uint32_t pwm_last_valid_update_tick = 0;
#define PWM_TIMEOUT_MS 50  // PWM超时时间500ms 因为tick=10ms
void UpdateCpAdc();
// [UnmanagedCallersOnly(EntryPoint = "Managed_CpChange")]
// public static void Managed_CpChange(float cp)
__weak void Managed_CpChange(float cp)
{
  
}




void * bsp_thread(void *arg)
{
    float duty_temp = 0;
    float freq_temp = 0;
    uint32_t last_update_os_ticks = 0;
    uint32_t last_last_update_os_tick = 0;
     // 初始化上次更新时间
    Hal_Get_Cp_Pwm_State(&duty_temp, &freq_temp, &last_last_update_os_tick);
    pwm_last_valid_update_tick = last_last_update_os_tick;
    while(1)
    {
       // ========== PWM状态监测部分 ==========
        Hal_Get_Cp_Pwm_State(&duty_temp, &freq_temp, &last_update_os_ticks);
        // 如果HAL返回的时间戳发生了变化，认为是一次新的有效更新
        if (last_update_os_ticks != last_last_update_os_tick)
        {
            cp_duty = duty_temp;
            cp_freq = freq_temp;
            last_last_update_os_tick = last_update_os_ticks;
            pwm_last_valid_update_tick = last_update_os_ticks;
        }
        else
        {
            // HAL的时间戳未更新，判断是否超时
            uint32_t current_tick = clock_get_sched_ticks();
            uint32_t tick_diff = current_tick - pwm_last_valid_update_tick;
            
            if (tick_diff > PWM_TIMEOUT_MS)
            {
                // PWM无效，判断GPIO电平以决定0%/100%
                GPIO_PinState cp_state = HAL_GPIO_ReadPin(PWM_INPUT1_GPIO_Port, PWM_INPUT1_Pin);
                
                if (cp_state == GPIO_PIN_SET)
                {
                    cp_duty = 100.0f; // 100%
                }
                else
                {
                    cp_duty = 0.0f; // 0%
                }
                cp_freq = 0.0f;
            }
        }
        // 检查PWM占空比，如果为0则直接采样
        if(cp_duty==0 || cp_duty==100)
        {
          InternalAdc1Start(CpAdcStartRequester_Task);
        }
        UpdateCpValue();
        UpdatePpAdc();
        // Add a small delay to prevent this loop from consuming too much CPU
        usleep(1000*100); // 100ms
    }
    return NULL;
}

void Hal_Gpio_Init(void);
void Hal_Adc_Init(void);
int Hal_Tim4_Init(void);
int Hal_Tim4_Start(float duty);
int Hal_Tim3_Init(void);
int Hal_Tim3_Start(void);
FUNC_EXPORT_TO_CSHARP int  Hal_Bsp_Init(void)
{
  Hal_Gpio_Init();
  Hal_Adc_Init();
  Hal_Tim4_Init();
  #ifdef CONFIG_ICS_NATIVEAOT_CSHARP_OBJECT_FILE_NAME
  if (0==strcmp("SECC.o",CONFIG_ICS_NATIVEAOT_CSHARP_OBJECT_FILE_NAME))
  {
    Hal_Tim4_Start(5);// 5% duty cycle
  }
  else if(0==strcmp("EVCC.o",CONFIG_ICS_NATIVEAOT_CSHARP_OBJECT_FILE_NAME))
  {
    Hal_Tim4_Start(0); // 0% duty cycle
  }
  else
  #endif
  {
    Hal_Tim4_Start(0); // 0% duty cycle
  }
  Hal_Tim3_Init();
  Hal_Tim3_Start();

  //create bsp thread
  pthread_t bsp_thread_id;
  pthread_create(&bsp_thread_id, NULL, bsp_thread, NULL);
  pthread_setname_np(bsp_thread_id, "bsp_thread");
  pthread_detach(bsp_thread_id);//分离线程
  return OK;
}
void arm_dma_initialize(void)
{

}
