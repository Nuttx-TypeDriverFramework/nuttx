
#include <nuttx/irq.h>
#include <nuttx/arch.h>
//size_t
#include <sys/types.h>
#include "mse102x.port.h"

#include <main.h>
#include <Core/Inc/spi.h>
#include <Core/Inc/hal2nuttx.h>
#include <semaphore.h>
#include <stm32h7xx_hal.h>
#include <board.h>

void Mse102x_Reset_Pin_Init(void)
{
  __HAL_RCC_GPIOD_CLK_ENABLE();
  GPIO_InitTypeDef GPIO_InitStruct = {0};
  GPIO_InitStruct.Pin = ETH_RESET_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
  HAL_GPIO_Init(ETH_RESET_GPIO_Port, &GPIO_InitStruct);
  HAL_GPIO_WritePin(ETH_RESET_GPIO_Port,ETH_RESET_Pin,GPIO_PIN_SET);
}
void Mse102x_Set_Reset_Pin(bool state)
{
  HAL_GPIO_WritePin(ETH_RESET_GPIO_Port,ETH_RESET_Pin,state?GPIO_PIN_RESET:GPIO_PIN_SET);
}

static Mse102X_Gpio_Interrupt_Callback _Mse102x_Gpio_Interrupt_Callback;
static void *gpio_interrupt_callback_arg;

int Mse102X_Gpio_Interrupt(int irq, FAR void *context, FAR void *arg)
{
  HAL_GPIO_EXTI_IRQHandler(MSE102_INTERRUPT_Pin);
  return 0;
}
void HAL_GPIO_EXTI_Callback(uint16_t GPIO_Pin)
{
  if(GPIO_Pin == MSE102_INTERRUPT_Pin)
  {
    _Mse102x_Gpio_Interrupt_Callback(gpio_interrupt_callback_arg);
  }
}
void Mse102X_Gpio_Interrupt_Init(Mse102X_Gpio_Interrupt_Callback cb,void *arg)
{
    __HAL_RCC_GPIOB_CLK_ENABLE();
    GPIO_InitTypeDef GPIO_InitStruct = {0};
    GPIO_InitStruct.Pin = MSE102_INTERRUPT_Pin;
    GPIO_InitStruct.Mode = GPIO_MODE_IT_RISING;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    HAL_GPIO_Init(MSE102_INTERRUPT_GPIO_Port, &GPIO_InitStruct);
    _Mse102x_Gpio_Interrupt_Callback=cb;
    gpio_interrupt_callback_arg=arg;
    irq_attach(STM32_IRQ_FIRST+MSE102_INTERRUPT_EXTI_IRQn,Mse102X_Gpio_Interrupt,arg);
    up_enable_irq(STM32_IRQ_FIRST+MSE102_INTERRUPT_EXTI_IRQn);
}


/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file    spi.c
  * @brief   This file provides code for the configuration
  *          of the SPI instances.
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
#include "spi.h"

/* USER CODE BEGIN 0 */

/* USER CODE END 0 */

SPI_HandleTypeDef hspi1;
DMA_HandleTypeDef hdma_spi1_rx;
DMA_HandleTypeDef hdma_spi1_tx;

/* SPI1 init function */

int Nuttx_SPI1_IRQHandler(int irq,void *context,void *arg)
{
  /* USER CODE BEGIN SPI1_IRQn 0 */

  /* USER CODE END SPI1_IRQn 0 */
  HAL_SPI_IRQHandler(&hspi1);
  /* USER CODE BEGIN SPI1_IRQn 1 */
  return 0;
  /* USER CODE END SPI1_IRQn 1 */
}


void HAL_SPI_MspInit(SPI_HandleTypeDef* spiHandle)
{

  GPIO_InitTypeDef GPIO_InitStruct = {0};
  if(spiHandle->Instance==SPI1)
  {
  /* USER CODE BEGIN SPI1_MspInit 0 */

  /* USER CODE END SPI1_MspInit 0 */
    /* SPI1 clock enable */
    __HAL_RCC_SPI1_CLK_ENABLE();

    __HAL_RCC_GPIOG_CLK_ENABLE();
    __HAL_RCC_GPIOD_CLK_ENABLE();
    __HAL_RCC_GPIOA_CLK_ENABLE();
    /**SPI1 GPIO Configuration
    PG9     ------> SPI1_MISO
    PG11     ------> SPI1_SCK
    PD7     ------> SPI1_MOSI
    PA4     ------> SPI1_NSS
    */
    GPIO_InitStruct.Pin = GPIO_PIN_9|GPIO_PIN_11;
    GPIO_InitStruct.Mode = GPIO_MODE_AF_PP;
    GPIO_InitStruct.Pull = GPIO_PULLUP;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
    GPIO_InitStruct.Alternate = GPIO_AF5_SPI1;
    HAL_GPIO_Init(GPIOG, &GPIO_InitStruct);

    GPIO_InitStruct.Pin = GPIO_PIN_7;
    GPIO_InitStruct.Mode = GPIO_MODE_AF_PP;
    GPIO_InitStruct.Pull = GPIO_PULLUP;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
    GPIO_InitStruct.Alternate = GPIO_AF5_SPI1;
    HAL_GPIO_Init(GPIOD, &GPIO_InitStruct);

    GPIO_InitStruct.Pin = GPIO_PIN_4;
    GPIO_InitStruct.Mode = GPIO_MODE_AF_PP;
    GPIO_InitStruct.Pull = GPIO_PULLUP;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
    GPIO_InitStruct.Alternate = GPIO_AF5_SPI1;
    HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

    /* SPI1 DMA Init */
    /* SPI1_RX Init */
    hdma_spi1_rx.Instance = SPI1_RX_DMA_STREAM;
    hdma_spi1_rx.Init.Request = DMA_REQUEST_SPI1_RX;
    hdma_spi1_rx.Init.Direction = DMA_PERIPH_TO_MEMORY;
    hdma_spi1_rx.Init.PeriphInc = DMA_PINC_DISABLE;
    hdma_spi1_rx.Init.MemInc = DMA_MINC_ENABLE;
    hdma_spi1_rx.Init.PeriphDataAlignment = DMA_PDATAALIGN_BYTE;
    hdma_spi1_rx.Init.MemDataAlignment = DMA_MDATAALIGN_BYTE;
    hdma_spi1_rx.Init.Mode = DMA_NORMAL;
    hdma_spi1_rx.Init.Priority = DMA_PRIORITY_LOW;
    hdma_spi1_rx.Init.FIFOMode = DMA_FIFOMODE_DISABLE;
    if (HAL_DMA_Init(&hdma_spi1_rx) != HAL_OK)
    {
      Error_Handler();
    }

    __HAL_LINKDMA(spiHandle,hdmarx,hdma_spi1_rx);

    /* SPI1_TX Init */
    hdma_spi1_tx.Instance = SPI1_TX_DMA_STREAM;
    hdma_spi1_tx.Init.Request = DMA_REQUEST_SPI1_TX;
    hdma_spi1_tx.Init.Direction = DMA_MEMORY_TO_PERIPH;
    hdma_spi1_tx.Init.PeriphInc = DMA_PINC_DISABLE;
    hdma_spi1_tx.Init.MemInc = DMA_MINC_ENABLE;
    hdma_spi1_tx.Init.PeriphDataAlignment = DMA_PDATAALIGN_BYTE;
    hdma_spi1_tx.Init.MemDataAlignment = DMA_MDATAALIGN_BYTE;
    hdma_spi1_tx.Init.Mode = DMA_NORMAL;
    hdma_spi1_tx.Init.Priority = DMA_PRIORITY_LOW;
    hdma_spi1_tx.Init.FIFOMode = DMA_FIFOMODE_DISABLE;
    if (HAL_DMA_Init(&hdma_spi1_tx) != HAL_OK)
    {
      Error_Handler();
    }

    __HAL_LINKDMA(spiHandle,hdmatx,hdma_spi1_tx);

    /* SPI1 interrupt Init */
    //HAL_NVIC_SetPriority(SPI1_IRQn, 1, 0);
    //HAL_NVIC_EnableIRQ(SPI1_IRQn);
    irq_attach(STM32_IRQ_FIRST+SPI1_IRQn, Nuttx_SPI1_IRQHandler, NULL);
    up_enable_irq(STM32_IRQ_FIRST+SPI1_IRQn);
  /* USER CODE BEGIN SPI1_MspInit 1 */

  /* USER CODE END SPI1_MspInit 1 */
  }
}

void HAL_SPI_MspDeInit(SPI_HandleTypeDef* spiHandle)
{

  if(spiHandle->Instance==SPI1)
  {
  /* USER CODE BEGIN SPI1_MspDeInit 0 */

  /* USER CODE END SPI1_MspDeInit 0 */
    /* Peripheral clock disable */
    __HAL_RCC_SPI1_CLK_DISABLE();

    /**SPI1 GPIO Configuration
    PG9     ------> SPI1_MISO
    PG11     ------> SPI1_SCK
    PD7     ------> SPI1_MOSI
    PA4     ------> SPI1_NSS
    */
    HAL_GPIO_DeInit(GPIOG, GPIO_PIN_9|GPIO_PIN_11);

    HAL_GPIO_DeInit(GPIOD, GPIO_PIN_7);

    HAL_GPIO_DeInit(GPIOA, GPIO_PIN_4);

    /* SPI1 DMA DeInit */
    HAL_DMA_DeInit(spiHandle->hdmarx);
    HAL_DMA_DeInit(spiHandle->hdmatx);

    /* SPI1 interrupt Deinit */
    up_disable_irq(STM32_IRQ_FIRST+SPI1_IRQn);
  /* USER CODE BEGIN SPI1_MspDeInit 1 */

  /* USER CODE END SPI1_MspDeInit 1 */
  }
}
//定义传输完成信号量
sem_t spi_transfer_complete;
void Mse102X_Spi_Init(void)
{
  hspi1.Instance = SPI1;
  hspi1.Init.Mode = SPI_MODE_MASTER;
  hspi1.Init.Direction = SPI_DIRECTION_2LINES;
  hspi1.Init.DataSize = SPI_DATASIZE_8BIT;
  hspi1.Init.CLKPolarity = SPI_POLARITY_HIGH;
  hspi1.Init.CLKPhase = SPI_PHASE_2EDGE;
  hspi1.Init.NSS = SPI_NSS_HARD_OUTPUT;
  hspi1.Init.BaudRatePrescaler = SPI_BAUDRATEPRESCALER_16;
  hspi1.Init.FirstBit = SPI_FIRSTBIT_MSB;
  hspi1.Init.TIMode = SPI_TIMODE_DISABLE;
  hspi1.Init.CRCCalculation = SPI_CRCCALCULATION_DISABLE;
  hspi1.Init.CRCPolynomial = 0x0;
  hspi1.Init.NSSPMode = SPI_NSS_PULSE_DISABLE;
  hspi1.Init.NSSPolarity = SPI_NSS_POLARITY_LOW;
  hspi1.Init.FifoThreshold = SPI_FIFO_THRESHOLD_01DATA;
  hspi1.Init.TxCRCInitializationPattern = SPI_CRC_INITIALIZATION_ALL_ZERO_PATTERN;
  hspi1.Init.RxCRCInitializationPattern = SPI_CRC_INITIALIZATION_ALL_ZERO_PATTERN;
  hspi1.Init.MasterSSIdleness = SPI_MASTER_SS_IDLENESS_00CYCLE;
  hspi1.Init.MasterInterDataIdleness = SPI_MASTER_INTERDATA_IDLENESS_00CYCLE;
  hspi1.Init.MasterReceiverAutoSusp = SPI_MASTER_RX_AUTOSUSP_DISABLE;
  hspi1.Init.MasterKeepIOState = SPI_MASTER_KEEP_IO_STATE_ENABLE;
  hspi1.Init.IOSwap = SPI_IO_SWAP_DISABLE;
  if (HAL_SPI_Init(&hspi1) != HAL_OK)
  {
    Error_Handler();
  }
  //初始化传输完成信号量
  sem_init(&spi_transfer_complete,0,0);
}
void Mse102X_Spi_DeInit(void)
{
    HAL_SPI_DeInit(&hspi1);
}

//SPI传输完成回调函数
void HAL_SPI_TxCpltCallback(SPI_HandleTypeDef *hspi)
{
    //释放传输完成信号量
    sem_post(&spi_transfer_complete);
}
void HAL_SPI_RxCpltCallback(SPI_HandleTypeDef *hspi)
{
    //释放传输完成信号量
    sem_post(&spi_transfer_complete);
}
void HAL_SPI_TxRxCpltCallback(SPI_HandleTypeDef *hspi)
{
    //释放传输完成信号量
    sem_post(&spi_transfer_complete);
}

void Mse102X_Spi_Transfer(FAR uint8_t *txbuf,FAR uint8_t *rxbuf,size_t len)
{
    uint32_t alignedAddr;
    uint32_t offset;
    uint32_t alignedLen;
    //清空传输完成信号量
    while(sem_trywait(&spi_transfer_complete)==0);
    if(txbuf && rxbuf)
    {
        // txbuf: CPU -> DMA, need Clean (write back to main memory)
        alignedAddr = (uint32_t)txbuf & ~(__SCB_DCACHE_LINE_SIZE - 1U);
        offset = ((uint32_t)txbuf) & (__SCB_DCACHE_LINE_SIZE - 1U);
        alignedLen = len + offset;
        SCB_CleanDCache_by_Addr((uint32_t *)alignedAddr, alignedLen);

        // rxbuf: DMA -> CPU, need Invalidate (discard old cache)
        alignedAddr = (uint32_t)rxbuf & ~(__SCB_DCACHE_LINE_SIZE - 1U);
        offset = ((uint32_t)rxbuf) & (__SCB_DCACHE_LINE_SIZE - 1U);
        alignedLen = len + offset;
        SCB_InvalidateDCache_by_Addr((uint32_t *)alignedAddr, alignedLen);

        HAL_SPI_TransmitReceive_DMA(&hspi1,txbuf,rxbuf,len);
    }
    else if(txbuf)
    {
        // Only transmit: Clean txbuf
        alignedAddr = (uint32_t)txbuf & ~(__SCB_DCACHE_LINE_SIZE - 1U);
        offset = ((uint32_t)txbuf) & (__SCB_DCACHE_LINE_SIZE - 1U);
        alignedLen = len + offset;
        SCB_CleanDCache_by_Addr((uint32_t *)alignedAddr, alignedLen);

        HAL_SPI_Transmit_DMA(&hspi1,txbuf,len);
    }
    else if(rxbuf)
    {
        // Only receive: Invalidate rxbuf
		    alignedAddr = (uint32_t)rxbuf & ~(__SCB_DCACHE_LINE_SIZE - 1U);
        offset = ((uint32_t)rxbuf) & (__SCB_DCACHE_LINE_SIZE - 1U);
        alignedLen = len + offset;
        SCB_InvalidateDCache_by_Addr((uint32_t *)alignedAddr, alignedLen);

        HAL_SPI_Receive_DMA(&hspi1,rxbuf,len);
    }
    //等待传输完成
    sem_wait(&spi_transfer_complete);
}