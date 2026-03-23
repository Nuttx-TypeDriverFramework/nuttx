#include <Core/Inc/main.h>
#include <time.h>
#include <stdbool.h>
#include <string.h>
#include <nuttx/config.h>
#include <Core/Inc/hal2nuttx.h>

/*
 private static readonly string S2ControlName = "S2";
 private static readonly string LED0ControlName = "LED0";
 private static readonly string LED1ControlName = "LED1";
 private static readonly string CpName = "CP";
*/

#define S2ControlName "S2"
#define LED0ControlName "LED0"
#define LED1ControlName "LED1"
#define CpName "CP"
FUNC_EXPORT_TO_CSHARP int Hal_Gpio_SetValue(const char * name, bool value)
{
  if(strcmp(name, LED0ControlName) == 0)
  {
    HAL_GPIO_WritePin(LED1_GPIO_Port, LED1_Pin, value?GPIO_PIN_SET:GPIO_PIN_RESET);
    return 0;
  }
  else if(strcmp(name, LED1ControlName) == 0)
  {
    HAL_GPIO_WritePin(LED2_GPIO_Port, LED2_Pin, value?GPIO_PIN_SET:GPIO_PIN_RESET);
    return 0;
  }
  else if(strcmp(name, S2ControlName) == 0)
  {
    HAL_GPIO_WritePin(LED3_GPIO_Port, LED3_Pin, value?GPIO_PIN_SET:GPIO_PIN_RESET); //todo 改成S2_CTRL_GPIO_Port, S2_CTRL_Pin
    return 0;
  }
  else
  {
    return -1;
  }
}

//int Hal_Gpio_GetValue(string name,ref bool value);
FUNC_EXPORT_TO_CSHARP int Hal_Gpio_GetValue(const char * name, bool * value)
{
  if(strcmp(name, S2ControlName) == 0)
  {
    GPIO_PinState pinState = HAL_GPIO_ReadPin(LED3_GPIO_Port, LED3_Pin);
    *value = (pinState == GPIO_PIN_SET)?true:false;
    return 0;
  }
  else if(strcmp(name, LED0ControlName) == 0)
  {
    GPIO_PinState pinState = HAL_GPIO_ReadPin(LED1_GPIO_Port, LED1_Pin);
    *value = (pinState == GPIO_PIN_SET)?true:false;
    return 0;
  }
  else if(strcmp(name, LED1ControlName) == 0)
  {
    GPIO_PinState pinState = HAL_GPIO_ReadPin(LED2_GPIO_Port, LED2_Pin);
    *value = (pinState == GPIO_PIN_SET)?true:false;
    return 0;
  }
  else if(strcmp(name, CpName) == 0)
  {
    GPIO_PinState pinState = HAL_GPIO_ReadPin(PWM_INPUT1_GPIO_Port, PWM_INPUT1_Pin);
    *value = (pinState == GPIO_PIN_SET)?true:false;
    return 0;
  }
}
void  Hal_Gpio_Init(void)
{
  GPIO_InitTypeDef GPIO_InitStruct = {0};

  /* GPIO Ports Clock Enable */
  __HAL_RCC_GPIOE_CLK_ENABLE();
  __HAL_RCC_GPIOC_CLK_ENABLE();
  __HAL_RCC_GPIOF_CLK_ENABLE();
  __HAL_RCC_GPIOH_CLK_ENABLE();
  __HAL_RCC_GPIOA_CLK_ENABLE();
  __HAL_RCC_GPIOB_CLK_ENABLE();
  __HAL_RCC_GPIOG_CLK_ENABLE();
  __HAL_RCC_GPIOD_CLK_ENABLE();

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(GPIOE, LED1_Pin|LED2_Pin|LED3_Pin, GPIO_PIN_RESET);

  /*Configure GPIO pin Output Level */
 // HAL_GPIO_WritePin(ETH_RESET_GPIO_Port, ETH_RESET_Pin, GPIO_PIN_RESET); 不要配置这个引脚 因为它在phy初始化函数里会被配置成输出模式并且被拉低一段时间来重置以太网芯片

  /*Configure GPIO pin : BOOT_MODE_KEY_Pin */
  GPIO_InitStruct.Pin = BOOT_MODE_KEY_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(BOOT_MODE_KEY_GPIO_Port, &GPIO_InitStruct);

  /*Configure GPIO pins : LED1_Pin LED2_Pin LED3_Pin */
  GPIO_InitStruct.Pin = LED1_Pin|LED2_Pin|LED3_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOE, &GPIO_InitStruct);

  /*Configure GPIO pins : PE6 PE11 PE12 */
  GPIO_InitStruct.Pin = GPIO_PIN_6|GPIO_PIN_11|GPIO_PIN_12;
  GPIO_InitStruct.Mode = GPIO_MODE_ANALOG;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(GPIOE, &GPIO_InitStruct);

  /*Configure GPIO pins : PC13 PC14 PC15 PC8
                           PC9 PC10 PC12 */
  GPIO_InitStruct.Pin = GPIO_PIN_13|GPIO_PIN_14|GPIO_PIN_15|GPIO_PIN_8
                          |GPIO_PIN_9|GPIO_PIN_10|GPIO_PIN_12;
  GPIO_InitStruct.Mode = GPIO_MODE_ANALOG;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(GPIOC, &GPIO_InitStruct);

  /*Configure GPIO pins : PF6 PF7 PF9 PF10 */
  GPIO_InitStruct.Pin = GPIO_PIN_6|GPIO_PIN_7|GPIO_PIN_9|GPIO_PIN_10;
  GPIO_InitStruct.Mode = GPIO_MODE_ANALOG;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(GPIOF, &GPIO_InitStruct);

  /*Configure GPIO pin : ETH_RESET_Pin */
 /* GPIO_InitStruct.Pin = ETH_RESET_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(ETH_RESET_GPIO_Port, &GPIO_InitStruct);*/

  /*Configure GPIO pins : PB0 PB2 PB3 PB4
                           PB5 PB6 */
  GPIO_InitStruct.Pin = GPIO_PIN_0|GPIO_PIN_2|GPIO_PIN_3|GPIO_PIN_4
                          |GPIO_PIN_5|GPIO_PIN_6;
  GPIO_InitStruct.Mode = GPIO_MODE_ANALOG;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);

  /*Configure GPIO pins : PD11 PD13 PD2 PD3
                           PD4 PD7 */
  GPIO_InitStruct.Pin = GPIO_PIN_11|GPIO_PIN_13|GPIO_PIN_2|GPIO_PIN_3
                          |GPIO_PIN_4|GPIO_PIN_7;
  GPIO_InitStruct.Mode = GPIO_MODE_ANALOG;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(GPIOD, &GPIO_InitStruct);

  /*Configure GPIO pin : TF_CARD_CD_Pin */
  GPIO_InitStruct.Pin = TF_CARD_CD_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(TF_CARD_CD_GPIO_Port, &GPIO_InitStruct);

  /*Configure GPIO pins : PG3 PG6 PG7 PG9
                           PG10 */
  GPIO_InitStruct.Pin = GPIO_PIN_3|GPIO_PIN_6|GPIO_PIN_7|GPIO_PIN_9
                          |GPIO_PIN_10;
  GPIO_InitStruct.Mode = GPIO_MODE_ANALOG;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(GPIOG, &GPIO_InitStruct);

  /*Configure GPIO pins : PA8 PA15 */
  GPIO_InitStruct.Pin = GPIO_PIN_8|GPIO_PIN_15;
  GPIO_InitStruct.Mode = GPIO_MODE_ANALOG;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);
}