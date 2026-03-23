#ifndef HAL2NUTTX_ADC_H
#define HAL2NUTTX_ADC_H

enum CpAdcStartRequester
{
    CpAdcStartRequester_None=0,
    CpAdcStartRequester_Task=1,
    CpAdcStartRequester_Isr=2,
};
extern void InternalAdc1Start(enum CpAdcStartRequester requester);
extern ADC_HandleTypeDef hadc1;
extern ADC_HandleTypeDef hadc2;
extern DMA_HandleTypeDef hdma_adc1;
extern DMA_HandleTypeDef hdma_adc2;
extern bool Adc1_Started;
extern enum CpAdcStartRequester last_cp_adc_start_requester;

//ADC采集的总通道个数
#define TOTAL_ADC1_CHANNELS 1
#define TOTAL_ADC2_CHANNELS 1

#define ADC1_VALUE_BUFFER_LENGTH 15
#define ADC2_VALUE_BUFFER_LENGTH 100
// 固定地址（SRAM1），避免链接到外部存储；确保32字节对齐
#define ADC1_VALUE_BASE_ADDR 0x30000000U
#define ADC2_VALUE_BASE_ADDR ((ADC1_VALUE_BASE_ADDR + (ADC1_VALUE_BUFFER_LENGTH * sizeof(uint32_t)) + 31U) & ~31U)

extern volatile uint32_t *const adc1_value;
extern volatile uint32_t *const adc2_value;

#define CP_VOLTAGE_ADC1_CHANNEL_INDEX 0  //ADC1通道0用于采集CP电压
#define PP_VOLTAGE_ADC2_CHANNEL_INDEX 0  //ADC2通道0用于采集PP电压

//定义一段时间内cp的电压值
#define CP_VOLTAGES_PERIOD_LENGTH 1000

extern float total_cp_voltage;

void UpdateCpAdc(void);
void UpdatePpAdc(void);
void UpdateCpValue(void);
#endif