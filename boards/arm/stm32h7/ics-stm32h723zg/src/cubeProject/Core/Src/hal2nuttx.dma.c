#include <main.h>
#include <ics/EmbedLibrary.h>
#include <nuttx/arch.h>
#include <syslog.h>
#include <Core/Inc/dma.h>
#include <Core/Inc/hal2nuttx.h>
extern DMA_HandleTypeDef hdma_spi1_rx;
extern DMA_HandleTypeDef hdma_spi1_tx;
extern DMA_HandleTypeDef hdma_usart2_tx;
extern DMA_HandleTypeDef hdma_usart2_rx;
extern DMA_HandleTypeDef hdma_usart3_tx;
extern DMA_HandleTypeDef hdma_usart3_rx;
//extern SPI_HandleTypeDef hspi1;
extern DMA_HandleTypeDef hdma_adc1;
#if 0
void SPI1_TX_DMA_STREAM_IRQHandler(int irq,void *context,void *arg)
{
  HAL_DMA_IRQHandler(&hdma_spi1_tx);
}

/**
  * @brief This function handles DMA1 stream3 global interrupt.
  */
void SPI1_RX_DMA_STREAM_IRQHandler(int irq,void *context,void *arg)
{
 
  HAL_DMA_IRQHandler(&hdma_spi1_rx);

}
#endif

void ADC1_DMA_STREAM_IRQHandler(int irq,void *context,void *arg)
{
   HAL_DMA_IRQHandler(&hdma_adc1);
}

void USART2_TX_DMA_STREAM_IRQHandler(int irq, void *context, void *arg)
{
    HAL_DMA_IRQHandler(&hdma_usart2_tx);
}

void USART2_RX_DMA_STREAM_IRQHandler(int irq, void *context, void *arg)
{
    HAL_DMA_IRQHandler(&hdma_usart2_rx);
}

void USART3_TX_DMA_STREAM_IRQHandler(int irq, void *context, void *arg)
{
    HAL_DMA_IRQHandler(&hdma_usart3_tx);
}

void USART3_RX_DMA_STREAM_IRQHandler(int irq, void *context, void *arg)
{
    HAL_DMA_IRQHandler(&hdma_usart3_rx);
}
int Hal_Dma_Init(void)
{
    __HAL_RCC_DMA1_CLK_ENABLE();
    __HAL_RCC_DMA2_CLK_ENABLE();

  /* DMA interrupt init */

    irq_attach(STM32_IRQ_FIRST+ADC1_DMA_STREAM_IRQn,ADC1_DMA_STREAM_IRQHandler,NULL);
    up_enable_irq(STM32_IRQ_FIRST+ADC1_DMA_STREAM_IRQn);
    up_prioritize_irq(STM32_IRQ_FIRST+ADC1_DMA_STREAM_IRQn, NVIC_SYSH_PRIORITY_MAX);

    /* UART2 DMA interrupt init */
    irq_attach(STM32_IRQ_FIRST+UART2_TX_DMA_STREAM_IRQn, USART2_TX_DMA_STREAM_IRQHandler, NULL);
    up_enable_irq(STM32_IRQ_FIRST+UART2_TX_DMA_STREAM_IRQn);

    irq_attach(STM32_IRQ_FIRST+UART2_RX_DMA_STREAM_IRQn, USART2_RX_DMA_STREAM_IRQHandler, NULL);
    up_enable_irq(STM32_IRQ_FIRST+UART2_RX_DMA_STREAM_IRQn);

    /* UART3 DMA interrupt init */
    irq_attach(STM32_IRQ_FIRST+UART3_TX_DMA_STREAM_IRQn, USART3_TX_DMA_STREAM_IRQHandler, NULL);
    up_enable_irq(STM32_IRQ_FIRST+UART3_TX_DMA_STREAM_IRQn);

    irq_attach(STM32_IRQ_FIRST+UART3_RX_DMA_STREAM_IRQn, USART3_RX_DMA_STREAM_IRQHandler, NULL);
    up_enable_irq(STM32_IRQ_FIRST+UART3_RX_DMA_STREAM_IRQn);

  #if 0
    irq_attach(STM32_IRQ_FIRST+SPI1_RX_DMA_STREAM_IRQn,SPI1_RX_DMA_STREAM_IRQHandler,NULL);
    up_enable_irq(STM32_IRQ_FIRST+SPI1_RX_DMA_STREAM_IRQn);

    irq_attach(STM32_IRQ_FIRST+SPI1_TX_DMA_STREAM_IRQn,SPI1_TX_DMA_STREAM_IRQHandler,NULL);
    up_enable_irq(STM32_IRQ_FIRST+SPI1_TX_DMA_STREAM_IRQn);
  #endif
  return OK;
}