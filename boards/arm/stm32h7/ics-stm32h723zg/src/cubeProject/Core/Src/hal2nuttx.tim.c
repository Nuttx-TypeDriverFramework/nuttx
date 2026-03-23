#include <main.h>
#include <stdint.h>
#include <nuttx/arch.h>
#include <Core/Inc/tim.h>
#include <Core/Inc/adc.h>
#include <Core/Inc/hal2nuttx.h>
#include <Core/Inc/hal2nuttx.adc.h>
uint32_t clock_get_sched_ticks(void);


//cube code start:


TIM_HandleTypeDef htim4;
TIM_HandleTypeDef htim3;

int Hal_Tim3_Init(void)
{

  /* USER CODE BEGIN TIM3_Init 0 */

  /* USER CODE END TIM3_Init 0 */

  TIM_ClockConfigTypeDef sClockSourceConfig = {0};
  TIM_MasterConfigTypeDef sMasterConfig = {0};
  TIM_IC_InitTypeDef sConfigIC = {0};

  /* USER CODE BEGIN TIM3_Init 1 */

  /* USER CODE END TIM3_Init 1 */
  htim3.Instance = TIM3;
  htim3.Init.Prescaler = 274;
  htim3.Init.CounterMode = TIM_COUNTERMODE_UP;
  htim3.Init.Period = 65535;
  htim3.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
  htim3.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
  if (HAL_TIM_Base_Init(&htim3) != HAL_OK)
  {
    Error_Handler();
  }
  sClockSourceConfig.ClockSource = TIM_CLOCKSOURCE_INTERNAL;
  if (HAL_TIM_ConfigClockSource(&htim3, &sClockSourceConfig) != HAL_OK)
  {
    Error_Handler();
  }
  if (HAL_TIM_IC_Init(&htim3) != HAL_OK)
  {
    Error_Handler();
  }
  sMasterConfig.MasterOutputTrigger = TIM_TRGO_RESET;
  sMasterConfig.MasterSlaveMode = TIM_MASTERSLAVEMODE_DISABLE;
  if (HAL_TIMEx_MasterConfigSynchronization(&htim3, &sMasterConfig) != HAL_OK)
  {
    Error_Handler();
  }
  sConfigIC.ICPolarity = TIM_INPUTCHANNELPOLARITY_RISING;
  sConfigIC.ICSelection = TIM_ICSELECTION_DIRECTTI;
  sConfigIC.ICPrescaler = TIM_ICPSC_DIV1;
  sConfigIC.ICFilter = 0;
  if (HAL_TIM_IC_ConfigChannel(&htim3, &sConfigIC, TIM_CHANNEL_1) != HAL_OK)
  {
    Error_Handler();
  }
  sConfigIC.ICPolarity = TIM_INPUTCHANNELPOLARITY_FALLING;
  if (HAL_TIM_IC_ConfigChannel(&htim3, &sConfigIC, TIM_CHANNEL_2) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN TIM3_Init 2 */

  /* USER CODE END TIM3_Init 2 */
  return 0;
}
/* TIM4 init function */
int Hal_Tim4_Init(void)
{

  /* USER CODE BEGIN TIM4_Init 0 */

  /* USER CODE END TIM4_Init 0 */

  TIM_MasterConfigTypeDef sMasterConfig = {0};
  TIM_OC_InitTypeDef sConfigOC = {0};

  /* USER CODE BEGIN TIM4_Init 1 */

  /* USER CODE END TIM4_Init 1 */
  htim4.Instance = TIM4;
  htim4.Init.Prescaler = 274;
  htim4.Init.CounterMode = TIM_COUNTERMODE_UP;
  htim4.Init.Period = 999;
  htim4.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
  htim4.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_ENABLE;
  if (HAL_TIM_PWM_Init(&htim4) != HAL_OK)
  {
    Error_Handler();
  }
  sMasterConfig.MasterOutputTrigger = TIM_TRGO_RESET;
  sMasterConfig.MasterSlaveMode = TIM_MASTERSLAVEMODE_DISABLE;
  if (HAL_TIMEx_MasterConfigSynchronization(&htim4, &sMasterConfig) != HAL_OK)
  {
    Error_Handler();
  }
  sConfigOC.OCMode = TIM_OCMODE_PWM1;
  sConfigOC.Pulse = 0;
  sConfigOC.OCPolarity = TIM_OCPOLARITY_HIGH;
  sConfigOC.OCFastMode = TIM_OCFAST_DISABLE;
  if (HAL_TIM_PWM_ConfigChannel(&htim4, &sConfigOC, TIM_CHANNEL_2) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN TIM4_Init 2 */

  /* USER CODE END TIM4_Init 2 */
  HAL_TIM_MspPostInit(&htim4);
  return 0;
}

void HAL_TIM_Base_MspInit(TIM_HandleTypeDef* tim_baseHandle)
{

  GPIO_InitTypeDef GPIO_InitStruct = {0};
  if(tim_baseHandle->Instance==TIM3)
  {
  /* USER CODE BEGIN TIM3_MspInit 0 */

  /* USER CODE END TIM3_MspInit 0 */
    /* TIM3 clock enable */
    __HAL_RCC_TIM3_CLK_ENABLE();

    __HAL_RCC_GPIOC_CLK_ENABLE();
    /**TIM3 GPIO Configuration
    PC6     ------> TIM3_CH1
    PC7     ------> TIM3_CH2
    */
    GPIO_InitStruct.Pin = PWM_INPUT1_Pin|PWM_INPUT2_Pin;
    GPIO_InitStruct.Mode = GPIO_MODE_AF_PP;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
    GPIO_InitStruct.Alternate = GPIO_AF2_TIM3;
    HAL_GPIO_Init(GPIOC, &GPIO_InitStruct);

    /* TIM3 interrupt Init */
    //HAL_NVIC_SetPriority(TIM3_IRQn, 1, 0);
    //HAL_NVIC_EnableIRQ(TIM3_IRQn);
  /* USER CODE BEGIN TIM3_MspInit 1 */

  /* USER CODE END TIM3_MspInit 1 */
  }
}

void HAL_TIM_PWM_MspInit(TIM_HandleTypeDef* tim_pwmHandle)
{

  if(tim_pwmHandle->Instance==TIM4)
  {
  /* USER CODE BEGIN TIM4_MspInit 0 */

  /* USER CODE END TIM4_MspInit 0 */
    /* TIM4 clock enable */
    __HAL_RCC_TIM4_CLK_ENABLE();
  /* USER CODE BEGIN TIM4_MspInit 1 */

  /* USER CODE END TIM4_MspInit 1 */
  }
}
void HAL_TIM_MspPostInit(TIM_HandleTypeDef* timHandle)
{

  GPIO_InitTypeDef GPIO_InitStruct = {0};
  if(timHandle->Instance==TIM4)
  {
  /* USER CODE BEGIN TIM4_MspPostInit 0 */

  /* USER CODE END TIM4_MspPostInit 0 */

    __HAL_RCC_GPIOB_CLK_ENABLE();
    /**TIM4 GPIO Configuration
    PB7     ------> TIM4_CH2
    */
    GPIO_InitStruct.Pin = PWM_OUTPUT_Pin;
    GPIO_InitStruct.Mode = GPIO_MODE_AF_PP;
    GPIO_InitStruct.Pull = GPIO_PULLUP;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
    GPIO_InitStruct.Alternate = GPIO_AF2_TIM4;
    HAL_GPIO_Init(PWM_OUTPUT_GPIO_Port, &GPIO_InitStruct);

  /* USER CODE BEGIN TIM4_MspPostInit 1 */

  /* USER CODE END TIM4_MspPostInit 1 */
  }

}

void HAL_TIM_Base_MspDeInit(TIM_HandleTypeDef* tim_baseHandle)
{

  if(tim_baseHandle->Instance==TIM3)
  {
  /* USER CODE BEGIN TIM3_MspDeInit 0 */

  /* USER CODE END TIM3_MspDeInit 0 */
    /* Peripheral clock disable */
    __HAL_RCC_TIM3_CLK_DISABLE();

    /**TIM3 GPIO Configuration
    PC6     ------> TIM3_CH1
    PC7     ------> TIM3_CH2
    */
    HAL_GPIO_DeInit(GPIOC, PWM_INPUT1_Pin|PWM_INPUT2_Pin);

    /* TIM3 interrupt Deinit */
    HAL_NVIC_DisableIRQ(TIM3_IRQn);
  /* USER CODE BEGIN TIM3_MspDeInit 1 */

  /* USER CODE END TIM3_MspDeInit 1 */
  }
}

void HAL_TIM_PWM_MspDeInit(TIM_HandleTypeDef* tim_pwmHandle)
{

  if(tim_pwmHandle->Instance==TIM4)
  {
  /* USER CODE BEGIN TIM4_MspDeInit 0 */

  /* USER CODE END TIM4_MspDeInit 0 */
    /* Peripheral clock disable */
    __HAL_RCC_TIM4_CLK_DISABLE();
  /* USER CODE BEGIN TIM4_MspDeInit 1 */

  /* USER CODE END TIM4_MspDeInit 1 */
  }
}

/* USER CODE BEGIN 1 */

/* USER CODE END 1 */



//cube code end

/**
  * @brief  设置PWM占空比（精度0.01%，例如5000表示50.00%）
  * @param  htim: 定时器句柄
  * @param  channel: 定时器通道
  * @param  duty: 占空比值 (0~10000，其中10000 = 100%)
  * 
  * @note   实现逻辑：
  *         1. 首先对输入参数进行边界检查，确保占空比不超过10000（100%）
  *         2. 获取定时器的自动重装载值（ARR），这是PWM周期的最大值
  *         3. 根据占空比计算脉冲宽度值：pulse = ((ARR + 1) * duty + 5000) / 10000
  *         4. 设置指定通道的比较值（CCR），从而控制PWM输出占空比
  */
void PWM_SetDuty(TIM_HandleTypeDef *htim, uint32_t channel, uint16_t duty)
{
    uint32_t arr;
    uint32_t pulse;

    if (duty > 10000)
        duty = 10000;

    arr = __HAL_TIM_GET_AUTORELOAD(htim);

    /* 简单整除（不舍入）：pulse = (arr+1)*duty/10000 */
    pulse = ((arr + 1) * duty) / 10000;

    __HAL_TIM_SET_COMPARE(htim, channel, pulse);
}
FUNC_EXPORT_TO_CSHARP int Hal_Tim4_Start(float duty)
{
    HAL_TIM_Base_Start(&htim4);
    HAL_TIM_PWM_Start(&htim4, TIM_CHANNEL_2);
    PWM_SetDuty(&htim4, TIM_CHANNEL_2, duty*100);
    return OK;
}
//定义期望设置的duty变量
float forwardDuty;

FUNC_EXPORT_TO_CSHARP int Hal_SetCpDuty(float duty)
{
    forwardDuty=duty;
    PWM_SetDuty(&htim4, TIM_CHANNEL_2, duty*100);
    return OK;
}

/* ========= 捕获时间 ========= */
volatile uint32_t cp_rise_tick      = 0;
volatile uint32_t cp_last_rise_tick = 0;
volatile uint32_t cp_fall_tick      = 0;

/* ========= 计算值 ========= */
volatile uint32_t cp_period_tick = 0;
volatile uint32_t cp_high_tick   = 0;

volatile float    cp_duty = 0.0f;     // %
volatile float    cp_freq = 0.0f;     // Hz
/* ========= 状态 ========= */
volatile uint8_t  cp_got_fall = 0;
/* ========= 周期监督 ========= */
volatile uint32_t cp_expect_period = 0;   // 最近一次“可信 PWM 周期”
volatile uint32_t cp_last_update_os_tick = 0;  // 上次更新时的OS tick，用于应用层超时检测

void UpdateCpAdc();
void HAL_TIM_IC_CaptureCallback(TIM_HandleTypeDef *htim)
{
    uint32_t now;

    if (htim->Instance != TIM3)
        return;
    #ifdef __NuttX__
    cp_last_update_os_tick=clock_get_sched_ticks();
    #endif
    /* ========== 上升沿：CH1 ========== */
    if (htim->Channel == HAL_TIM_ACTIVE_CHANNEL_1)
    {
        //启动ADC采样
        InternalAdc1Start(CpAdcStartRequester_Isr);
        now = HAL_TIM_ReadCapturedValue(htim, TIM_CHANNEL_1);

        cp_last_rise_tick = cp_rise_tick;
        cp_rise_tick      = now;

        cp_got_fall = 0;

        /* 周期计算 */
        if (cp_last_rise_tick != 0)
        {
            cp_period_tick =
                (cp_rise_tick >= cp_last_rise_tick) ?
                (cp_rise_tick - cp_last_rise_tick) :
                ((htim->Init.Period - cp_last_rise_tick + 1) + cp_rise_tick);

            /* 建立"期望周期"（非常关键） */
            cp_expect_period = cp_period_tick;
        }
        }

    /* ========== 下降沿：CH2 ========== */
    else if (htim->Channel == HAL_TIM_ACTIVE_CHANNEL_2)
    {
        //停止ADC采样
        //InternalAdc1Stop();
        //  UpdateCpAdc();
        if(Adc1_Started==true) //下降沿到了 尽然ADC还在采样 不行，必须在下降沿到来之前 ADC采样就结束
        {
          if(last_cp_adc_start_requester==CpAdcStartRequester_Isr) //如果是中断启动的ADC采样  在下降沿还没有采样完毕 说明采样时间设置不合理 直接死机
          {
            //__disable_irq();
            //while(1);
            //太严格了 改为强制停止采样
            Adc1_Started=false;
            HAL_ADC_Stop_DMA(&hadc1);
            memset((void*)adc1_value,0,ADC1_VALUE_BUFFER_LENGTH*sizeof(uint32_t));
          }
          else
          { //如果是任务启动的ADC采样 则可以在这里停止
            Adc1_Started=false;
            HAL_ADC_Stop_DMA(&hadc1);
            memset((void*)adc1_value,0,ADC1_VALUE_BUFFER_LENGTH*sizeof(uint32_t));
          }
        }

        now = HAL_TIM_ReadCapturedValue(htim, TIM_CHANNEL_2);

        cp_fall_tick = now;
        cp_got_fall  = 1;

        cp_high_tick =
            (cp_fall_tick >= cp_rise_tick) ?
            (cp_fall_tick - cp_rise_tick) :
            ((htim->Init.Period - cp_rise_tick + 1) + cp_fall_tick);
    }

    /* ========== duty / freq（仅在 PWM 模式）========== */
    if (cp_expect_period > 0 && cp_got_fall)
    {
        cp_duty = ((float)cp_high_tick / (float)cp_expect_period) * 100.0f;
        cp_freq = 1000000.0f / (float)cp_expect_period;
        //secc.cp_pwm_duty_detect = cp_duty;
        //secc.cp_pwm_freq_detect = cp_freq;
    }
}
FUNC_EXPORT_TO_CSHARP int Hal_Get_Cp_Pwm_State(float *p_duty, float *p_freq, uint32_t *last_update_tick)
{
    if (p_duty)
        *p_duty = cp_duty;
    if (p_freq)
        *p_freq = cp_freq;
    if (last_update_tick)
        *last_update_tick = cp_last_update_os_tick;

    return OK;
}

FUNC_EXPORT_TO_CSHARP uint32_t Hal_Tim3_Get_Last_Update_Tick(void)
{
    return cp_last_update_os_tick;
}

int Nuttx_TIM3_IRQHandler(int irq, void *context, void *arg)
{

    HAL_TIM_IRQHandler(&htim3);
    return OK;
}

FUNC_EXPORT_TO_CSHARP int Hal_Tim3_Start(void)
{
    HAL_TIM_IC_Start_IT(&htim3, TIM_CHANNEL_1); // 上升沿
    HAL_TIM_IC_Start_IT(&htim3, TIM_CHANNEL_2); // 下降沿
    irq_attach(STM32_IRQ_FIRST+TIM3_IRQn, Nuttx_TIM3_IRQHandler, NULL);
    up_enable_irq(STM32_IRQ_FIRST+TIM3_IRQn);
    up_prioritize_irq(STM32_IRQ_FIRST+TIM3_IRQn, NVIC_SYSH_PRIORITY_MAX + NVIC_SYSH_PRIORITY_STEP);
    return OK;
}