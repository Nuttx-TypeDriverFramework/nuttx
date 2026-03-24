
#include "stm32h7xx_hal.h"
#include <ics/EmbedLibrary.h>
#include <ics/uart.h>
#include <nuttx/arch.h>
#include <nuttx/kmalloc.h>
#include <nuttx/mqueue.h>
#include <nuttx/wqueue.h>
#include <nuttx/sched.h>
#include <syslog.h>
#include <time.h>
#include <semaphore.h>
#include <stdint.h>
#include <stddef.h>
#include <stdlib.h>
#include <stdint.h>
#include <inttypes.h>
#include <pthread.h>
#include <hal2nuttx.h>

void Error_Handler(void);

#define UART_COUNT 3

// UART object structure
struct UartObject
{
    int Index;
    UART_HandleTypeDef *HuartHandle;
    uint8_t *RxBuffer;
    uint32_t RxBufferSize;
    El_Semaphore_t TxCompleteSem;
    bool IsOpen;
};

// Global event queue for all UART devices (shared by all UARTs)
static El_Queue_t g_GlobalEventQueue = NULL;

// Local UART handles
UART_HandleTypeDef huart1;
UART_HandleTypeDef huart2;
UART_HandleTypeDef huart3;

// Local DMA handles
DMA_HandleTypeDef hdma_usart1_tx;
DMA_HandleTypeDef hdma_usart1_rx;
DMA_HandleTypeDef hdma_usart2_tx;
DMA_HandleTypeDef hdma_usart2_rx;
DMA_HandleTypeDef hdma_usart3_tx;
DMA_HandleTypeDef hdma_usart3_rx;

// Global objects for USART1, USART2, USART3
struct UartObject UartObjects[UART_COUNT] = {0};

struct UartObject* GetUartObject(UART_HandleTypeDef *huart)
{
    for (size_t i = 0; i < UART_COUNT; i++)
    {
        if (UartObjects[i].HuartHandle == huart)
        {
            return &UartObjects[i];
        }
    }
    return NULL;
}

static int Nuttx_Uart_IRQHandler(int irq, void *context, void *arg)
{
    struct UartObject *obj = (struct UartObject *)arg;
    HAL_UART_IRQHandler(obj->HuartHandle);
    return OK;
}

static bool UART_Init(uint8_t uartIndex, UartConfigNative *cfg)
{
    UART_HandleTypeDef *huart = NULL;
    struct UartObject *UartObject = &UartObjects[uartIndex];
    UartObject->Index = uartIndex;
    UartObject->IsOpen = false;
    
    // Set RxBuffer and RxBufferSize from config
    UartObject->RxBuffer = cfg->RxBuffer;
    UartObject->RxBufferSize = cfg->RxBufferSize;

    // Initialize semaphore for TX
    UartObject->TxCompleteSem = El_CreateSemaphore("uart.tx");
    if (UartObject->TxCompleteSem == NULL)
    {
        return false;
    }

    // Map uartIndex to UART handle
    if (uartIndex == 0)
    {
        huart = &huart1;
        huart->Instance = USART1;
        UartObject->HuartHandle = huart;
        
    }
    else if (uartIndex == 1)
    {
        huart = &huart2;
        huart->Instance = USART2;
        UartObject->HuartHandle = huart;
    }
    else if (uartIndex == 2)
    {
        huart = &huart3;
        huart->Instance = USART3;
        UartObject->HuartHandle = huart;
    }
    else
    {
        return false;
    }

    // Reset UART if already initialized
    if (huart->gState != HAL_UART_STATE_RESET)
    {
        HAL_UART_DeInit(huart);
    }

    // Configure UART parameters
    huart->Init.BaudRate = cfg->BaudRate;

    // Map DataBits
    switch (cfg->DataBits)
    {
    case ICS_UART_DATA_BITS_7:
        huart->Init.WordLength = UART_WORDLENGTH_7B;
        break;
    case ICS_UART_DATA_BITS_8:
        huart->Init.WordLength = UART_WORDLENGTH_8B;
        break;
    case ICS_UART_DATA_BITS_9:
        huart->Init.WordLength = UART_WORDLENGTH_9B;
        break;
    default:
        huart->Init.WordLength = UART_WORDLENGTH_8B;
        break;
    }

    // Map StopBits
    switch (cfg->StopBits)
    {
    case ICS_UART_STOP_BITS_1:
        huart->Init.StopBits = UART_STOPBITS_1;
        break;
    case ICS_UART_STOP_BITS_1_5:
        huart->Init.StopBits = UART_STOPBITS_1_5;
        break;
    case ICS_UART_STOP_BITS_2:
        huart->Init.StopBits = UART_STOPBITS_2;
        break;
    default:
        huart->Init.StopBits = UART_STOPBITS_1;
        break;
    }

    // Map Parity
    switch (cfg->Parity)
    {
    case ICS_UART_PARITY_NONE:
        huart->Init.Parity = UART_PARITY_NONE;
        break;
    case ICS_UART_PARITY_ODD:
        huart->Init.Parity = UART_PARITY_ODD;
        break;
    case ICS_UART_PARITY_EVEN:
        huart->Init.Parity = UART_PARITY_EVEN;
        break;
    default:
        huart->Init.Parity = UART_PARITY_NONE;
        break;
    }

    // Map FlowControl
    switch (cfg->FlowControl)
    {
    case ICS_UART_FLOW_CONTROL_NONE:
        huart->Init.HwFlowCtl = UART_HWCONTROL_NONE;
        break;
    case ICS_UART_FLOW_CONTROL_RTS_CTS:
        huart->Init.HwFlowCtl = UART_HWCONTROL_RTS_CTS;
        break;
    case ICS_UART_FLOW_CONTROL_XON_XOFF:
        // XON/XOFF not directly supported in init, would need advanced features
        huart->Init.HwFlowCtl = UART_HWCONTROL_NONE;
        break;
    default:
        huart->Init.HwFlowCtl = UART_HWCONTROL_NONE;
        break;
    }

    huart->Init.Mode = UART_MODE_TX_RX;
    huart->Init.OverSampling = UART_OVERSAMPLING_16;
    huart->Init.OneBitSampling = UART_ONE_BIT_SAMPLE_DISABLE;
    huart->Init.ClockPrescaler = UART_PRESCALER_DIV1;
    huart->AdvancedInit.AdvFeatureInit = UART_ADVFEATURE_NO_INIT;

    if (HAL_UART_Init(huart) != HAL_OK)
    {
        return false;
    }

    // Set FIFO thresholds
    if (HAL_UARTEx_SetTxFifoThreshold(huart, UART_TXFIFO_THRESHOLD_1_8) != HAL_OK)
    {
        return false;
    }
    if (HAL_UARTEx_SetRxFifoThreshold(huart, UART_RXFIFO_THRESHOLD_1_8) != HAL_OK)
    {
        return false;
    }
    if (HAL_UARTEx_DisableFifoMode(huart) != HAL_OK)
    {
        return false;
    }

    // Attach IRQ
    if (uartIndex == 0)
    {
        irq_attach(STM32_IRQ_FIRST + USART1_IRQn, Nuttx_Uart_IRQHandler, UartObject);
        up_enable_irq(STM32_IRQ_FIRST + USART1_IRQn);
    }
    else if (uartIndex == 1)
    {
        irq_attach(STM32_IRQ_FIRST + USART2_IRQn, Nuttx_Uart_IRQHandler, UartObject);
        up_enable_irq(STM32_IRQ_FIRST + USART2_IRQn);
    }
    else if (uartIndex == 2)
    {
        irq_attach(STM32_IRQ_FIRST + USART3_IRQn, Nuttx_Uart_IRQHandler, UartObject);
        up_enable_irq(STM32_IRQ_FIRST + USART3_IRQn);
    }

    // DMA reception will be started via Hal_Uart_StartReceive API
    UartObject->IsOpen = true;
    return true;
}

// C# managed function declarations
bool Hal_Uart_IsDeviceIndexValid(int32_t uartIndex)
{
    if (uartIndex < 0)
        return false;
    return uartIndex < UART_COUNT;
}

bool Hal_Uart_SetGlobalEventHandle(El_Queue_t eventHandle)
{
    if (eventHandle == NULL)
    {
        return false;
    }

    g_GlobalEventQueue = eventHandle;
    return true;
}

bool Hal_Uart_Open(int32_t uartIndex, UartConfigNative *config)
{
    if (!Hal_Uart_IsDeviceIndexValid(uartIndex) || config == NULL)
    {
        return false;
    }
    return UART_Init((uint8_t)uartIndex, config);
}

void Hal_Uart_Close(int32_t uartIndex)
{
    if (!Hal_Uart_IsDeviceIndexValid(uartIndex))
    {
        return;
    }

    struct UartObject *obj = &UartObjects[uartIndex];
    if (obj->HuartHandle && obj->HuartHandle->gState != HAL_UART_STATE_RESET)
    {
        // Disable IRQ
        if (uartIndex == 0)
        {
            up_disable_irq(STM32_IRQ_FIRST + USART1_IRQn);
            irq_detach(STM32_IRQ_FIRST + USART1_IRQn);
        }
        else if (uartIndex == 1)
        {
            up_disable_irq(STM32_IRQ_FIRST + USART2_IRQn);
            irq_detach(STM32_IRQ_FIRST + USART2_IRQn);
        }
        else if (uartIndex == 2)
        {
            up_disable_irq(STM32_IRQ_FIRST + USART3_IRQn);
            irq_detach(STM32_IRQ_FIRST + USART3_IRQn);
        }

        // Abort DMA operations
        HAL_DMA_Abort(obj->HuartHandle->hdmarx);
        HAL_DMA_Abort(obj->HuartHandle->hdmatx);

        // Deinit UART
        HAL_UART_DeInit(obj->HuartHandle);
        obj->IsOpen = false;
    }

    // Destroy semaphore
    if (obj->TxCompleteSem)
    {
        El_DeleteSemaphore(obj->TxCompleteSem);
        obj->TxCompleteSem = NULL;
    }
}

bool Hal_Uart_Send(int32_t uartIndex, const uint8_t *buffer, uint32_t length,
                    uint32_t timeoutMs)
{
    if (!Hal_Uart_IsDeviceIndexValid(uartIndex) || buffer == NULL || length == 0)
    {
        return false;
    }

    struct UartObject *obj = &UartObjects[uartIndex];
    if (!obj->IsOpen || !obj->HuartHandle)
    {
        return false;
    }
    // Reset semaphore state
    El_ResetSemaphore(obj->TxCompleteSem, 0);
    // Send data using DMA (all UARTs have DMA support)
    HAL_StatusTypeDef status;
    up_clean_dcache((uintptr_t)buffer, (uintptr_t)buffer + (uintptr_t)length);
    status = HAL_UART_Transmit_DMA(obj->HuartHandle, (uint8_t *)buffer, length);

    if (status != HAL_OK)
    {
        return false;
    }

    // Wait for transmission complete with timeout (all UARTs use DMA)
    QueueState qs=El_TakeSemaphore(obj->TxCompleteSem, timeoutMs, 0);
    return ( qs== QueueState_OK);
}

bool Hal_Uart_StartReceive(int32_t uartIndex)
{
    if (!Hal_Uart_IsDeviceIndexValid(uartIndex))
    {
        return false;
    }

    struct UartObject *obj = &UartObjects[uartIndex];
    if (!obj->IsOpen || !obj->HuartHandle || !obj->RxBuffer || obj->RxBufferSize == 0)
    {
        return false;
    }

    // For DMA RX, clean possible dirty lines before DMA writes this region.
    up_clean_dcache((uintptr_t)obj->RxBuffer,
                    (uintptr_t)obj->RxBuffer + (uintptr_t)obj->RxBufferSize);

    HAL_UARTEx_ReceiveToIdle_DMA(obj->HuartHandle, obj->RxBuffer, obj->RxBufferSize);
    __HAL_DMA_DISABLE_IT(obj->HuartHandle->hdmarx, DMA_IT_HT);
    return true;
}

// ============================================================================
// HAL Callbacks
// ============================================================================

void HAL_UART_TxCpltCallback(UART_HandleTypeDef *huart)
{
    struct UartObject *obj = GetUartObject(huart);
    if (obj && obj->TxCompleteSem)
    {
        El_ReleaseSemaphore(obj->TxCompleteSem, 1);
    }
}

void HAL_UARTEx_RxEventCallback(UART_HandleTypeDef *huart, uint16_t Size)
{
    struct UartObject *obj = GetUartObject(huart);
    if (obj && g_GlobalEventQueue && obj->RxBuffer && obj->RxBufferSize > 0)
    {
        if (Size > 0)
        {
            up_invalidate_dcache((uintptr_t)obj->RxBuffer,
                                 (uintptr_t)obj->RxBuffer + (uintptr_t)Size);
        }

        UartEventNative evt;
        memset(&evt, 0, sizeof(evt));
        evt.EventType = ICS_UART_EVENT_TYPE_RX_DATA;
        evt.UartIndex = obj->Index;
        evt.TimeStamp = 0; // TODO: get timestamp
        evt.RxData.Length = Size;

        El_SendQueue(g_GlobalEventQueue, (void *)&evt, sizeof(evt), 1); // is ISR:1
    }
}

void HAL_UART_ErrorCallback(UART_HandleTypeDef *huart)
{
    struct UartObject *obj = GetUartObject(huart);
    if (obj && g_GlobalEventQueue)
    {
        UartEventNative evt;
        memset(&evt, 0, sizeof(evt));
        evt.EventType = ICS_UART_EVENT_TYPE_ERROR;
        evt.UartIndex = obj->Index;
        evt.TimeStamp = 0; // TODO: get timestamp
        evt.ErrorEvent.ErrorCode = huart->ErrorCode;

        El_SendQueue(g_GlobalEventQueue, (void *)&evt, sizeof(evt), 1); // is ISR:1
    }

    // Clear error
    huart->ErrorCode = HAL_UART_ERROR_NONE;
}


void HAL_UART_MspInit(UART_HandleTypeDef* uartHandle)
{

  GPIO_InitTypeDef GPIO_InitStruct = {0};
  RCC_PeriphCLKInitTypeDef PeriphClkInitStruct = {0};
  if(uartHandle->Instance==USART1)
  {
  /* USER CODE BEGIN USART1_MspInit 0 */

  /* USER CODE END USART1_MspInit 0 */

  /** Initializes the peripherals clock
  */
    PeriphClkInitStruct.PeriphClockSelection = RCC_PERIPHCLK_USART1;
    PeriphClkInitStruct.Usart16ClockSelection = RCC_USART16910CLKSOURCE_D2PCLK2;
    if (HAL_RCCEx_PeriphCLKConfig(&PeriphClkInitStruct) != HAL_OK)
    {
      Error_Handler();
    }

    /* USART1 clock enable */
    __HAL_RCC_USART1_CLK_ENABLE();

    __HAL_RCC_GPIOA_CLK_ENABLE();
    /**USART1 GPIO Configuration
    PA9     ------> USART1_TX
    PA10     ------> USART1_RX
    */
    GPIO_InitStruct.Pin = GPIO_PIN_9|GPIO_PIN_10;
    GPIO_InitStruct.Mode = GPIO_MODE_AF_PP;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
    GPIO_InitStruct.Alternate = GPIO_AF7_USART1;
    HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

    /* USART1 DMA Init */
    /* USART1_TX Init */
    hdma_usart1_tx.Instance = UART1_TX_DMA_STREAM;
    hdma_usart1_tx.Init.Request = DMA_REQUEST_USART1_TX;
    hdma_usart1_tx.Init.Direction = DMA_MEMORY_TO_PERIPH;
    hdma_usart1_tx.Init.PeriphInc = DMA_PINC_DISABLE;
    hdma_usart1_tx.Init.MemInc = DMA_MINC_ENABLE;
    hdma_usart1_tx.Init.PeriphDataAlignment = DMA_PDATAALIGN_BYTE;
    hdma_usart1_tx.Init.MemDataAlignment = DMA_MDATAALIGN_BYTE;
    hdma_usart1_tx.Init.Mode = DMA_NORMAL;
    hdma_usart1_tx.Init.Priority = DMA_PRIORITY_LOW;
    hdma_usart1_tx.Init.FIFOMode = DMA_FIFOMODE_DISABLE;
    if (HAL_DMA_Init(&hdma_usart1_tx) != HAL_OK)
    {
      Error_Handler();
    }

    __HAL_LINKDMA(uartHandle,hdmatx,hdma_usart1_tx);

    /* USART1_RX Init */
    hdma_usart1_rx.Instance = UART1_RX_DMA_STREAM;
    hdma_usart1_rx.Init.Request = DMA_REQUEST_USART1_RX;
    hdma_usart1_rx.Init.Direction = DMA_PERIPH_TO_MEMORY;
    hdma_usart1_rx.Init.PeriphInc = DMA_PINC_DISABLE;
    hdma_usart1_rx.Init.MemInc = DMA_MINC_ENABLE;
    hdma_usart1_rx.Init.PeriphDataAlignment = DMA_PDATAALIGN_BYTE;
    hdma_usart1_rx.Init.MemDataAlignment = DMA_MDATAALIGN_BYTE;
    hdma_usart1_rx.Init.Mode = DMA_NORMAL;
    hdma_usart1_rx.Init.Priority = DMA_PRIORITY_LOW;
    hdma_usart1_rx.Init.FIFOMode = DMA_FIFOMODE_DISABLE;
    if (HAL_DMA_Init(&hdma_usart1_rx) != HAL_OK)
    {
      Error_Handler();
    }

    __HAL_LINKDMA(uartHandle,hdmarx,hdma_usart1_rx);

  /* USER CODE BEGIN USART1_MspInit 1 */

  /* USER CODE END USART1_MspInit 1 */
  }
  else if(uartHandle->Instance==USART2)
  {
  /* USER CODE BEGIN USART2_MspInit 0 */

  /* USER CODE END USART2_MspInit 0 */

  /** Initializes the peripherals clock
  */
    PeriphClkInitStruct.PeriphClockSelection = RCC_PERIPHCLK_USART2;
    PeriphClkInitStruct.Usart234578ClockSelection = RCC_USART234578CLKSOURCE_D2PCLK1;
    if (HAL_RCCEx_PeriphCLKConfig(&PeriphClkInitStruct) != HAL_OK)
    {
      Error_Handler();
    }

    /* USART2 clock enable */
    __HAL_RCC_USART2_CLK_ENABLE();

    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_GPIOD_CLK_ENABLE();
    /**USART2 GPIO Configuration
    PA3     ------> USART2_RX
    PD5     ------> USART2_TX
    */
    GPIO_InitStruct.Pin = GPIO_PIN_3;
    GPIO_InitStruct.Mode = GPIO_MODE_AF_PP;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
    GPIO_InitStruct.Alternate = GPIO_AF7_USART2;
    HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

    GPIO_InitStruct.Pin = GPIO_PIN_5;
    GPIO_InitStruct.Mode = GPIO_MODE_AF_PP;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
    GPIO_InitStruct.Alternate = GPIO_AF7_USART2;
    HAL_GPIO_Init(GPIOD, &GPIO_InitStruct);

    /* USART2 DMA Init */
    /* USART2_TX Init */
    hdma_usart2_tx.Instance = UART2_TX_DMA_STREAM;
    hdma_usart2_tx.Init.Request = DMA_REQUEST_USART2_TX;
    hdma_usart2_tx.Init.Direction = DMA_MEMORY_TO_PERIPH;
    hdma_usart2_tx.Init.PeriphInc = DMA_PINC_DISABLE;
    hdma_usart2_tx.Init.MemInc = DMA_MINC_ENABLE;
    hdma_usart2_tx.Init.PeriphDataAlignment = DMA_PDATAALIGN_BYTE;
    hdma_usart2_tx.Init.MemDataAlignment = DMA_MDATAALIGN_BYTE;
    hdma_usart2_tx.Init.Mode = DMA_NORMAL;
    hdma_usart2_tx.Init.Priority = DMA_PRIORITY_LOW;
    hdma_usart2_tx.Init.FIFOMode = DMA_FIFOMODE_DISABLE;
    if (HAL_DMA_Init(&hdma_usart2_tx) != HAL_OK)
    {
      Error_Handler();
    }

    __HAL_LINKDMA(uartHandle,hdmatx,hdma_usart2_tx);

    /* USART2_RX Init */
    hdma_usart2_rx.Instance = UART2_RX_DMA_STREAM;
    hdma_usart2_rx.Init.Request = DMA_REQUEST_USART2_RX;
    hdma_usart2_rx.Init.Direction = DMA_PERIPH_TO_MEMORY;
    hdma_usart2_rx.Init.PeriphInc = DMA_PINC_DISABLE;
    hdma_usart2_rx.Init.MemInc = DMA_MINC_ENABLE;
    hdma_usart2_rx.Init.PeriphDataAlignment = DMA_PDATAALIGN_BYTE;
    hdma_usart2_rx.Init.MemDataAlignment = DMA_MDATAALIGN_BYTE;
    hdma_usart2_rx.Init.Mode = DMA_NORMAL;
    hdma_usart2_rx.Init.Priority = DMA_PRIORITY_LOW;
    hdma_usart2_rx.Init.FIFOMode = DMA_FIFOMODE_DISABLE;
    if (HAL_DMA_Init(&hdma_usart2_rx) != HAL_OK)
    {
      Error_Handler();
    }

    __HAL_LINKDMA(uartHandle,hdmarx,hdma_usart2_rx);

  /* USER CODE BEGIN USART2_MspInit 1 */

  /* USER CODE END USART2_MspInit 1 */
  }
  else if(uartHandle->Instance==USART3)
  {
  /* USER CODE BEGIN USART3_MspInit 0 */

  /* USER CODE END USART3_MspInit 0 */

  /** Initializes the peripherals clock
  */
    PeriphClkInitStruct.PeriphClockSelection = RCC_PERIPHCLK_USART3;
    PeriphClkInitStruct.Usart234578ClockSelection = RCC_USART234578CLKSOURCE_D2PCLK1;
    if (HAL_RCCEx_PeriphCLKConfig(&PeriphClkInitStruct) != HAL_OK)
    {
      Error_Handler();
    }

    /* USART3 clock enable */
    __HAL_RCC_USART3_CLK_ENABLE();

    __HAL_RCC_GPIOB_CLK_ENABLE();
    __HAL_RCC_GPIOC_CLK_ENABLE();
    /**USART3 GPIO Configuration
    PB10     ------> USART3_TX
    PC11     ------> USART3_RX
    */
    GPIO_InitStruct.Pin = GPIO_PIN_10;
    GPIO_InitStruct.Mode = GPIO_MODE_AF_PP;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
    GPIO_InitStruct.Alternate = GPIO_AF7_USART3;
    HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);

    GPIO_InitStruct.Pin = GPIO_PIN_11;
    GPIO_InitStruct.Mode = GPIO_MODE_AF_PP;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
    GPIO_InitStruct.Alternate = GPIO_AF7_USART3;
    HAL_GPIO_Init(GPIOC, &GPIO_InitStruct);

    /* USART3 DMA Init */
    /* USART3_TX Init */
    hdma_usart3_tx.Instance = UART3_TX_DMA_STREAM;
    hdma_usart3_tx.Init.Request = DMA_REQUEST_USART3_TX;
    hdma_usart3_tx.Init.Direction = DMA_MEMORY_TO_PERIPH;
    hdma_usart3_tx.Init.PeriphInc = DMA_PINC_DISABLE;
    hdma_usart3_tx.Init.MemInc = DMA_MINC_ENABLE;
    hdma_usart3_tx.Init.PeriphDataAlignment = DMA_PDATAALIGN_BYTE;
    hdma_usart3_tx.Init.MemDataAlignment = DMA_MDATAALIGN_BYTE;
    hdma_usart3_tx.Init.Mode = DMA_NORMAL;
    hdma_usart3_tx.Init.Priority = DMA_PRIORITY_LOW;
    hdma_usart3_tx.Init.FIFOMode = DMA_FIFOMODE_DISABLE;
    if (HAL_DMA_Init(&hdma_usart3_tx) != HAL_OK)
    {
      Error_Handler();
    }

    __HAL_LINKDMA(uartHandle,hdmatx,hdma_usart3_tx);

    /* USART3_RX Init */
    hdma_usart3_rx.Instance = UART3_RX_DMA_STREAM;
    hdma_usart3_rx.Init.Request = DMA_REQUEST_USART3_RX;
    hdma_usart3_rx.Init.Direction = DMA_PERIPH_TO_MEMORY;
    hdma_usart3_rx.Init.PeriphInc = DMA_PINC_DISABLE;
    hdma_usart3_rx.Init.MemInc = DMA_MINC_ENABLE;
    hdma_usart3_rx.Init.PeriphDataAlignment = DMA_PDATAALIGN_BYTE;
    hdma_usart3_rx.Init.MemDataAlignment = DMA_MDATAALIGN_BYTE;
    hdma_usart3_rx.Init.Mode = DMA_NORMAL;
    hdma_usart3_rx.Init.Priority = DMA_PRIORITY_LOW;
    hdma_usart3_rx.Init.FIFOMode = DMA_FIFOMODE_DISABLE;
    if (HAL_DMA_Init(&hdma_usart3_rx) != HAL_OK)
    {
      Error_Handler();
    }

    __HAL_LINKDMA(uartHandle,hdmarx,hdma_usart3_rx);

  /* USER CODE BEGIN USART3_MspInit 1 */

  /* USER CODE END USART3_MspInit 1 */
  }
}

void HAL_UART_MspDeInit(UART_HandleTypeDef* uartHandle)
{

  if(uartHandle->Instance==USART1)
  {
  /* USER CODE BEGIN USART1_MspDeInit 0 */

  /* USER CODE END USART1_MspDeInit 0 */
    /* Peripheral clock disable */
    __HAL_RCC_USART1_CLK_DISABLE();

    /**USART1 GPIO Configuration
    PA9     ------> USART1_TX
    PA10     ------> USART1_RX
    */
    HAL_GPIO_DeInit(GPIOA, GPIO_PIN_9|GPIO_PIN_10);

  /* USER CODE BEGIN USART1_MspDeInit 1 */

  /* USER CODE END USART1_MspDeInit 1 */
  }
  else if(uartHandle->Instance==USART2)
  {
  /* USER CODE BEGIN USART2_MspDeInit 0 */

  /* USER CODE END USART2_MspDeInit 0 */
    /* Peripheral clock disable */
    __HAL_RCC_USART2_CLK_DISABLE();

    /**USART2 GPIO Configuration
    PA3     ------> USART2_RX
    PD5     ------> USART2_TX
    */
    HAL_GPIO_DeInit(GPIOA, GPIO_PIN_3);

    HAL_GPIO_DeInit(GPIOD, GPIO_PIN_5);

    /* USART2 DMA DeInit */
    HAL_DMA_DeInit(uartHandle->hdmatx);
    HAL_DMA_DeInit(uartHandle->hdmarx);
  /* USER CODE BEGIN USART2_MspDeInit 1 */

  /* USER CODE END USART2_MspDeInit 1 */
  }
  else if(uartHandle->Instance==USART3)
  {
  /* USER CODE BEGIN USART3_MspDeInit 0 */

  /* USER CODE END USART3_MspDeInit 0 */
    /* Peripheral clock disable */
    __HAL_RCC_USART3_CLK_DISABLE();

    /**USART3 GPIO Configuration
    PB10     ------> USART3_TX
    PC11     ------> USART3_RX
    */
    HAL_GPIO_DeInit(GPIOB, GPIO_PIN_10);

    HAL_GPIO_DeInit(GPIOC, GPIO_PIN_11);

    /* USART3 DMA DeInit */
    HAL_DMA_DeInit(uartHandle->hdmatx);
    HAL_DMA_DeInit(uartHandle->hdmarx);
  /* USER CODE BEGIN USART3_MspDeInit 1 */

  /* USER CODE END USART3_MspDeInit 1 */
  }
}

// ============================================================================
// Test Thread
// ============================================================================

static void* UartTestThread(void *arg)
{
    int uartIndex = (int)(intptr_t)arg;
    
    syslog(LOG_INFO, "UART Test Thread started for UART%d\n", uartIndex);
    
    // Open UART device with default config
    #define BUFFER_SIZE 256
    UartConfigNative config;
    config.BaudRate = 115200;
    config.DataBits = ICS_UART_DATA_BITS_8;
    config.StopBits = ICS_UART_STOP_BITS_1;
    config.Parity = ICS_UART_PARITY_NONE;
    config.FlowControl = ICS_UART_FLOW_CONTROL_NONE;
    config.RxBuffer = (uint8_t *)malloc(BUFFER_SIZE);
    config.RxBufferSize = BUFFER_SIZE;

    static uint8_t TxBuffer[BUFFER_SIZE];
    
    if (!config.RxBuffer)
    {
        syslog(LOG_ERR, "Failed to allocate RX buffer\n");
        return (void *)-1;
    }
    
    if (!Hal_Uart_Open(uartIndex, &config))
    {
        syslog(LOG_ERR, "Failed to open UART%d\n", uartIndex);
        free(config.RxBuffer);
        return (void *)-1;
    }
    
    // Start receiving
    if (!Hal_Uart_StartReceive(uartIndex))
    {
        syslog(LOG_ERR, "Failed to start receive on UART%d\n", uartIndex);
        Hal_Uart_Close(uartIndex);
        free(config.RxBuffer);
        return (void *)-1;
    }
    
    syslog(LOG_INFO, "UART%d opened and receiving\n", uartIndex);
    
    // Main loop - wait for events and echo back
    while (1)
    {
        UartEventNative evt;
        if (El_ReceiveQueue(g_GlobalEventQueue, (void *)&evt, sizeof(evt), 1000,0) == QueueState_OK)
        {
            if (evt.UartIndex == uartIndex)
            {
                if (evt.EventType == ICS_UART_EVENT_TYPE_RX_DATA)
                {
                    syslog(LOG_INFO, "UART%d received %d bytes\n", uartIndex, evt.RxData.Length);
                    
                    // Echo back the received data
                    memcpy(TxBuffer, config.RxBuffer, evt.RxData.Length);
                    if (Hal_Uart_Send(uartIndex, TxBuffer, evt.RxData.Length, 1000))
                    {
                        syslog(LOG_INFO, "UART%d echoed %d bytes\n", uartIndex, evt.RxData.Length);
                    }
                    else
                    {
                        syslog(LOG_ERR, "UART%d send failed\n", uartIndex);
                    }
                    // Restart reception for next data
                    Hal_Uart_StartReceive(uartIndex);
                }
                else if (evt.EventType == ICS_UART_EVENT_TYPE_ERROR)
                {
                    syslog(LOG_ERR, "UART%d error: 0x%x\n", uartIndex, evt.ErrorEvent.ErrorCode);
                }
            }
        }
    }
    
    // Cleanup (never reaches here in this test)
    Hal_Uart_Close(uartIndex);
    free(config.RxBuffer);
    return NULL;
}

int Hal_Uart_StartTest(int32_t uartIndex)
{
    if (!Hal_Uart_IsDeviceIndexValid(uartIndex))
    {
        syslog(LOG_ERR, "Invalid UART index: %d\n", uartIndex);
        return -1;
    }
    
    pthread_t thread;
    pthread_attr_t attr;
    
    // Initialize thread attributes
    pthread_attr_init(&attr);
    pthread_attr_setstacksize(&attr, 2048);
    
    // Create test thread
    int ret = pthread_create(&thread, &attr, UartTestThread, (void *)(intptr_t)uartIndex);
    pthread_attr_destroy(&attr);
    
    if (ret == 0)
    {
        syslog(LOG_INFO, "UART test thread created for UART%d\n", uartIndex);
        return 0;
    }
    else
    {
        syslog(LOG_ERR, "Failed to create UART test thread for UART%d (errno: %d)\n", uartIndex, ret);
        return -1;
    }
}
