#include <main.h>
#include <ics/EmbedLibrary.h>
#include <nuttx/arch.h>
#include <nuttx/kthread.h>
#include <syslog.h>
#include <Core/Inc/adc.h>
#include <Core/Inc/hal2nuttx.h>
#include <Core/Inc/hal2nuttx.adc.h>
#include <Core/Inc/gpio.h>
#include <ics/EmbedLibrary.h>
volatile uint32_t *const adc1_value = (uint32_t *)ADC1_VALUE_BASE_ADDR;
volatile uint32_t *const adc2_value = (uint32_t *)ADC2_VALUE_BASE_ADDR;

int cp_voltages_period_index=0;
float cp_voltages_period[CP_VOLTAGES_PERIOD_LENGTH];

float total_cp_voltage=0.0f;//滤波后值
float total_cp_instant_voltage=0.0f;//瞬时值
float pp_voltages[ADC2_VALUE_BUFFER_LENGTH/TOTAL_ADC2_CHANNELS];
float total_pp_voltage=0.0f;


//cube code start:

ADC_HandleTypeDef hadc1;
ADC_HandleTypeDef hadc2;
DMA_HandleTypeDef hdma_adc1;
DMA_HandleTypeDef hdma_adc2;


void Hal_Adc1_Init(void)
{
  
  /* USER CODE BEGIN ADC1_Init 0 */

  /* USER CODE END ADC1_Init 0 */

  ADC_MultiModeTypeDef multimode = {0};
  ADC_ChannelConfTypeDef sConfig = {0};

  /* USER CODE BEGIN ADC1_Init 1 */

  /* USER CODE END ADC1_Init 1 */

  /** Common config
  */
  hadc1.Instance = ADC1;
  hadc1.Init.ClockPrescaler = ADC_CLOCK_ASYNC_DIV1;
  hadc1.Init.Resolution = ADC_RESOLUTION_16B;
  hadc1.Init.ScanConvMode = ADC_SCAN_DISABLE;
  hadc1.Init.EOCSelection = ADC_EOC_SINGLE_CONV;
  hadc1.Init.LowPowerAutoWait = DISABLE;
  hadc1.Init.ContinuousConvMode = ENABLE;
  hadc1.Init.NbrOfConversion = 1;
  hadc1.Init.DiscontinuousConvMode = DISABLE;
  hadc1.Init.ExternalTrigConv = ADC_SOFTWARE_START;
  hadc1.Init.ExternalTrigConvEdge = ADC_EXTERNALTRIGCONVEDGE_NONE;
  hadc1.Init.ConversionDataManagement = ADC_CONVERSIONDATA_DMA_ONESHOT;
  hadc1.Init.Overrun = ADC_OVR_DATA_PRESERVED;
  hadc1.Init.LeftBitShift = ADC_LEFTBITSHIFT_NONE;
  hadc1.Init.OversamplingMode = DISABLE;
  hadc1.Init.Oversampling.Ratio = 1;
  if (HAL_ADC_Init(&hadc1) != HAL_OK)
  {
    Error_Handler();
  }

  /** Configure the ADC multi-mode
  */
  multimode.Mode = ADC_MODE_INDEPENDENT;
  if (HAL_ADCEx_MultiModeConfigChannel(&hadc1, &multimode) != HAL_OK)
  {
    Error_Handler();
  }

  /** Configure Regular Channel
  */
  sConfig.Channel = ADC_CHANNEL_3;
  sConfig.Rank = ADC_REGULAR_RANK_1;
  sConfig.SamplingTime = ADC_SAMPLETIME_16CYCLES_5;
  sConfig.SingleDiff = ADC_SINGLE_ENDED;
  sConfig.OffsetNumber = ADC_OFFSET_NONE;
  sConfig.Offset = 0;
  sConfig.OffsetSignedSaturation = DISABLE;
  if (HAL_ADC_ConfigChannel(&hadc1, &sConfig) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN ADC1_Init 2 */

  /* USER CODE END ADC1_Init 2 */
}

void Hal_Adc2_Init(void)
{
  
  /* USER CODE BEGIN ADC2_Init 0 */

  /* USER CODE END ADC2_Init 0 */

  ADC_ChannelConfTypeDef sConfig = {0};

  /* USER CODE BEGIN ADC2_Init 1 */

  /* USER CODE END ADC2_Init 1 */

  /** Common config
  */
  hadc2.Instance = ADC2;
  hadc2.Init.ClockPrescaler = ADC_CLOCK_ASYNC_DIV1;
  hadc2.Init.Resolution = ADC_RESOLUTION_16B;
  hadc2.Init.ScanConvMode = ADC_SCAN_DISABLE;
  hadc2.Init.EOCSelection = ADC_EOC_SINGLE_CONV;
  hadc2.Init.LowPowerAutoWait = DISABLE;
  hadc2.Init.ContinuousConvMode = ENABLE;
  hadc2.Init.NbrOfConversion = 1;
  hadc2.Init.DiscontinuousConvMode = DISABLE;
  hadc2.Init.ExternalTrigConv = ADC_SOFTWARE_START;
  hadc2.Init.ExternalTrigConvEdge = ADC_EXTERNALTRIGCONVEDGE_NONE;
  hadc2.Init.ConversionDataManagement = ADC_CONVERSIONDATA_DMA_CIRCULAR;
  hadc2.Init.Overrun = ADC_OVR_DATA_PRESERVED;
  hadc2.Init.LeftBitShift = ADC_LEFTBITSHIFT_NONE;
  hadc2.Init.OversamplingMode = DISABLE;
  hadc2.Init.Oversampling.Ratio = 1;
  if (HAL_ADC_Init(&hadc2) != HAL_OK)
  {
    Error_Handler();
  }

  /** Configure Regular Channel
  */
  sConfig.Channel = ADC_CHANNEL_5;
  sConfig.Rank = ADC_REGULAR_RANK_1;
  sConfig.SamplingTime = ADC_SAMPLETIME_8CYCLES_5;
  sConfig.SingleDiff = ADC_SINGLE_ENDED;
  sConfig.OffsetNumber = ADC_OFFSET_NONE;
  sConfig.Offset = 0;
  sConfig.OffsetSignedSaturation = DISABLE;
  if (HAL_ADC_ConfigChannel(&hadc2, &sConfig) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN ADC2_Init 2 */

  /* USER CODE END ADC2_Init 2 */

}

static uint32_t HAL_RCC_ADC12_CLK_ENABLED=0;
void HAL_ADC_MspInit(ADC_HandleTypeDef* adcHandle)
{
 
  GPIO_InitTypeDef GPIO_InitStruct = {0};
  if(adcHandle->Instance==ADC1)
  {
  /* USER CODE BEGIN ADC1_MspInit 0 */

  /* USER CODE END ADC1_MspInit 0 */
    /* ADC1 clock enable */
    HAL_RCC_ADC12_CLK_ENABLED++;
    if(HAL_RCC_ADC12_CLK_ENABLED==1){
      __HAL_RCC_ADC12_CLK_ENABLE();
    }

    __HAL_RCC_GPIOA_CLK_ENABLE();
    /**ADC1 GPIO Configuration
    PA6     ------> ADC1_INP3
    */
    GPIO_InitStruct.Pin = CP_VOL_Pin;
    GPIO_InitStruct.Mode = GPIO_MODE_ANALOG;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    HAL_GPIO_Init(CP_VOL_GPIO_Port, &GPIO_InitStruct);

    /* ADC1 DMA Init */
    /* ADC1 Init */
    hdma_adc1.Instance = ADC1_DMA_STREAM;
    hdma_adc1.Init.Request = DMA_REQUEST_ADC1;
    hdma_adc1.Init.Direction = DMA_PERIPH_TO_MEMORY;
    hdma_adc1.Init.PeriphInc = DMA_PINC_DISABLE;
    hdma_adc1.Init.MemInc = DMA_MINC_ENABLE;
    hdma_adc1.Init.PeriphDataAlignment = DMA_PDATAALIGN_WORD;
    hdma_adc1.Init.MemDataAlignment = DMA_MDATAALIGN_WORD;
    hdma_adc1.Init.Mode = DMA_CIRCULAR;
    hdma_adc1.Init.Priority = DMA_PRIORITY_LOW;
    hdma_adc1.Init.FIFOMode = DMA_FIFOMODE_DISABLE;
    if (HAL_DMA_Init(&hdma_adc1) != HAL_OK)
    {
      Error_Handler();
    }

    __HAL_LINKDMA(adcHandle,DMA_Handle,hdma_adc1);

  /* USER CODE BEGIN ADC1_MspInit 1 */

  /* USER CODE END ADC1_MspInit 1 */
  }
  else if(adcHandle->Instance==ADC2)
  {
  /* USER CODE BEGIN ADC2_MspInit 0 */

  /* USER CODE END ADC2_MspInit 0 */
    /* ADC2 clock enable */
    HAL_RCC_ADC12_CLK_ENABLED++;
    if(HAL_RCC_ADC12_CLK_ENABLED==1){
      __HAL_RCC_ADC12_CLK_ENABLE();
    }

    __HAL_RCC_GPIOB_CLK_ENABLE();
    /**ADC2 GPIO Configuration
    PB1     ------> ADC2_INP5
    */
    GPIO_InitStruct.Pin = PP_VOL_Pin;
    GPIO_InitStruct.Mode = GPIO_MODE_ANALOG;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    HAL_GPIO_Init(PP_VOL_GPIO_Port, &GPIO_InitStruct);

    /* ADC2 DMA Init */
    /* ADC2 Init */
    hdma_adc2.Instance = ADC2_DMA_STREAM;
    hdma_adc2.Init.Request = DMA_REQUEST_ADC2;
    hdma_adc2.Init.Direction = DMA_PERIPH_TO_MEMORY;
    hdma_adc2.Init.PeriphInc = DMA_PINC_DISABLE;
    hdma_adc2.Init.MemInc = DMA_MINC_ENABLE;
    hdma_adc2.Init.PeriphDataAlignment = DMA_PDATAALIGN_WORD;
    hdma_adc2.Init.MemDataAlignment = DMA_MDATAALIGN_WORD;
    hdma_adc2.Init.Mode = DMA_CIRCULAR;
    hdma_adc2.Init.Priority = DMA_PRIORITY_LOW;
    hdma_adc2.Init.FIFOMode = DMA_FIFOMODE_DISABLE;
    if (HAL_DMA_Init(&hdma_adc2) != HAL_OK)
    {
      Error_Handler();
    }

    __HAL_LINKDMA(adcHandle,DMA_Handle,hdma_adc2);

  /* USER CODE BEGIN ADC2_MspInit 1 */

  /* USER CODE END ADC2_MspInit 1 */
  }
}

void HAL_ADC_MspDeInit(ADC_HandleTypeDef* adcHandle)
{
  if(adcHandle->Instance==ADC1)
  {
  /* USER CODE BEGIN ADC1_MspDeInit 0 */

  /* USER CODE END ADC1_MspDeInit 0 */
    /* Peripheral clock disable */
    HAL_RCC_ADC12_CLK_ENABLED--;
    if(HAL_RCC_ADC12_CLK_ENABLED==0){
      __HAL_RCC_ADC12_CLK_DISABLE();
    }

    /**ADC1 GPIO Configuration
    PA6     ------> ADC1_INP3
    */
    HAL_GPIO_DeInit(CP_VOL_GPIO_Port, CP_VOL_Pin);

    /* ADC1 DMA DeInit */
    HAL_DMA_DeInit(adcHandle->DMA_Handle);

    /* ADC1 interrupt Deinit */
  /* USER CODE BEGIN ADC1:ADC_IRQn disable */
    /**
    * Uncomment the line below to disable the "ADC_IRQn" interrupt
    * Be aware, disabling shared interrupt may affect other IPs
    */
    /* HAL_NVIC_DisableIRQ(ADC_IRQn); */
  /* USER CODE END ADC1:ADC_IRQn disable */

  /* USER CODE BEGIN ADC1_MspDeInit 1 */

  /* USER CODE END ADC1_MspDeInit 1 */
  }
  else if(adcHandle->Instance==ADC2)
  {
  /* USER CODE BEGIN ADC2_MspDeInit 0 */

  /* USER CODE END ADC2_MspDeInit 0 */
    /* Peripheral clock disable */
    HAL_RCC_ADC12_CLK_ENABLED--;
    if(HAL_RCC_ADC12_CLK_ENABLED==0){
      __HAL_RCC_ADC12_CLK_DISABLE();
    }

    /**ADC2 GPIO Configuration
    PB1     ------> ADC2_INP5
    */
    HAL_GPIO_DeInit(PP_VOL_GPIO_Port, PP_VOL_Pin);

    /* ADC2 DMA DeInit */
    HAL_DMA_DeInit(adcHandle->DMA_Handle);

    /* ADC2 interrupt Deinit */
  /* USER CODE BEGIN ADC2:ADC_IRQn disable */
    /**
    * Uncomment the line below to disable the "ADC_IRQn" interrupt
    * Be aware, disabling shared interrupt may affect other IPs
    */
    /* HAL_NVIC_DisableIRQ(ADC_IRQn); */
  /* USER CODE END ADC2:ADC_IRQn disable */

  /* USER CODE BEGIN ADC2_MspDeInit 1 */

  /* USER CODE END ADC2_MspDeInit 1 */
  }
}

//cube code end

bool Adc1_Started=false;
//上一次CP开启采样的请求者
enum CpAdcStartRequester last_cp_adc_start_requester=CpAdcStartRequester_None;

void InternalAdc1Start(enum CpAdcStartRequester requester)
{
  
  if(Adc1_Started==false)
  {
    last_cp_adc_start_requester=requester;
    Adc1_Started=true;
    memset(adc1_value,0,ADC1_VALUE_BUFFER_LENGTH*sizeof(uint32_t));
    SCB_InvalidateDCache_by_Addr((uint32_t*)adc1_value,ADC1_VALUE_BUFFER_LENGTH*sizeof(uint32_t));
    HAL_ADC_Start_DMA(&hadc1,(uint32_t*)adc1_value,ADC1_VALUE_BUFFER_LENGTH);
  }
}
void HAL_ADC_ConvCpltCallback(ADC_HandleTypeDef *hadc)
{
    // Conversion complete callback for ADC1
    if(hadc->Instance == ADC1)
    {
        // Invalidate D-Cache for the ADC1 data buffer to ensure data coherency
        SCB_InvalidateDCache_by_Addr((uint32_t*)adc1_value,ADC1_VALUE_BUFFER_LENGTH*sizeof(uint32_t));
        UpdateCpAdc();
        Adc1_Started=false;
        HAL_ADC_Stop_DMA(&hadc1);
        last_cp_adc_start_requester=CpAdcStartRequester_None;
        
    }
}
int Nuttx_ADC_IRQHandler(int irq, void *context, void *arg)
{
    HAL_ADC_IRQHandler((ADC_HandleTypeDef*)arg);
    return OK;
}

bool IsCpNotify=false;
El_Queue_t CpNotifyQueue=NULL;
void CpNotify(float cp_instant_voltage)
{
   //通知信号量
   if(IsCpNotify)
   {
      El_SendQueue(CpNotifyQueue,&cp_instant_voltage,sizeof(float),true);
   }
}

void *cp_semaphore_wait_thread(void *arg)
{
    float cp_instant_voltage;
    while(1)
    {
        El_ReceiveQueue(CpNotifyQueue,&cp_instant_voltage,sizeof(float),El_WAIT_FOREVER,false);
        Managed_CpChange(cp_instant_voltage);
    }
    return NULL;
}
FUNC_EXPORT_TO_CSHARP void Hal_Set_Cp_Notify(bool isNotify)
{
  IsCpNotify=isNotify;
}

void Hal_Adc_Init(void)
{
    //创建信号量
  CpNotifyQueue=El_CreateQueue("CpNotifyQueue",sizeof(float),10);
  //create 信号量等待线程
  pthread_t cp_semaphore_thread_id;
  pthread_create(&cp_semaphore_thread_id, NULL, cp_semaphore_wait_thread, NULL);
  pthread_setname_np(cp_semaphore_thread_id, "cp_semaphore_thread");
  pthread_detach(cp_semaphore_thread_id);//分离线程

  Hal_Adc1_Init();
  Hal_Adc2_Init();

  irq_attach(STM32_IRQ_FIRST+ADC_IRQn, Nuttx_ADC_IRQHandler, &hadc1);
  up_enable_irq(STM32_IRQ_FIRST+ADC_IRQn);
  up_prioritize_irq(STM32_IRQ_FIRST+ADC_IRQn, NVIC_SYSH_PRIORITY_MAX);

  HAL_ADCEx_Calibration_Start(&hadc1,ADC_CALIB_OFFSET,ADC_SINGLE_ENDED);
  HAL_ADCEx_Calibration_Start(&hadc2,ADC_CALIB_OFFSET,ADC_SINGLE_ENDED);

  InternalAdc1Start(CpAdcStartRequester_Task);
  HAL_ADC_Start_DMA(&hadc2,(uint32_t*)adc2_value,ADC2_VALUE_BUFFER_LENGTH);
  
}

void UpdateCpAdc()
{
    SCB_InvalidateDCache_by_Addr((uint32_t*)adc1_value,ADC1_VALUE_BUFFER_LENGTH*sizeof(uint32_t));
    float voltage;
    int valid_count = 0;
    static float cp_voltages[ADC1_VALUE_BUFFER_LENGTH/TOTAL_ADC1_CHANNELS];
    for(int i=0;i<ADC1_VALUE_BUFFER_LENGTH/TOTAL_ADC1_CHANNELS;i++)
    {
        voltage = ((float)adc1_value[i * TOTAL_ADC1_CHANNELS + CP_VOLTAGE_ADC1_CHANNEL_INDEX]) * 3.3f / 65535.0f;
        voltage=voltage*3;//7.66666f;
        cp_voltages[i]=voltage;
    }
    voltage=cp_voltages[0];
    for(int i=1;i<ADC1_VALUE_BUFFER_LENGTH/TOTAL_ADC1_CHANNELS;i++)
    {
       if(voltage<cp_voltages[i])
       {
        voltage=cp_voltages[i];
       }
    }
    CpNotify(voltage);
    total_cp_instant_voltage=voltage;
    if(cp_voltages_period_index<CP_VOLTAGES_PERIOD_LENGTH)
    {
        cp_voltages_period[cp_voltages_period_index]=voltage;
        cp_voltages_period_index++;
    }
    
    
}
uint32_t cp_value_old_update_tick=0;
void UpdateCpValue(void)
{
   uint32_t now_tick=clock_get_sched_ticks();
   if(now_tick - cp_value_old_update_tick >(1000/10))
   {
      //获取到一段时间内的最大值作为最终值
      float max_voltage=cp_voltages_period[0];
      for(int i=1;i<cp_voltages_period_index;i++)
      {
          if(max_voltage<cp_voltages_period[i])
          {
              max_voltage=cp_voltages_period[i];
          }
      }
      total_cp_voltage = max_voltage;
      cp_voltages_period_index=0;
      cp_value_old_update_tick=now_tick;
   }
  
}
FUNC_EXPORT_TO_CSHARP int Hal_Get_Cp_Voltage(float* p_volt)   
{
    // 直接返回最新采集的CP电压值
    *p_volt = total_cp_voltage;
    return OK;
}
void UpdatePpAdc(void)
{
    SCB_InvalidateDCache_by_Addr((uint32_t*)adc2_value,ADC2_VALUE_BUFFER_LENGTH*sizeof(uint32_t));
    float voltage;
    int valid_count = 0;
    for(int i=0;i<ADC2_VALUE_BUFFER_LENGTH/TOTAL_ADC2_CHANNELS;i++)
    {
        voltage = ((float)adc2_value[i * TOTAL_ADC2_CHANNELS + PP_VOLTAGE_ADC2_CHANNEL_INDEX]) * 3.3f / 65535.0f;
        voltage=voltage*10000/(3.3f*4-voltage); //分压计算得到PP端电阻两端电压
        pp_voltages[i]=voltage;
    }
    voltage=0;
    for(int i=0;i<ADC2_VALUE_BUFFER_LENGTH/TOTAL_ADC2_CHANNELS;i++)
    {
        voltage+=pp_voltages[i];
        valid_count++;
    }
    if(valid_count>0)
    {
        total_pp_voltage=voltage/valid_count;
    }
    else
    {
        total_pp_voltage=0.0f;
    }
}
FUNC_EXPORT_TO_CSHARP int Hal_Get_Pp_Resistor(float* res)
{
    *res=total_pp_voltage;
    return OK;
}
