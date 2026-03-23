#include "stm32h7xx_hal.h"
#include <fdcan.h>
#include <ics/EmbedLibrary.h>
#include <ics/can.h>
#include <nuttx/arch.h>
#include <nuttx/kmalloc.h>
#include <nuttx/mqueue.h>
#include <nuttx/wqueue.h>
#include <syslog.h>
#include <time.h>

#define FD_CAN_COUNT 2
QueueHandle_t g_can_event_queue = NULL;
struct FdCanObject
{
    int Index;
    FDCAN_HandleTypeDef *Hfdcan;
    CanXConfigNative Config;
    uint64_t CurrentSentKey;
    uint32_t Psr;//psr register cache
};
struct FdCanObject FdCanObjects[FD_CAN_COUNT];
struct FdCanObject* GetFdCanObject(FDCAN_HandleTypeDef *hfdcan)
{
  for (size_t i = 0; i < FD_CAN_COUNT; i++)
  {
    if(FdCanObjects[i].Hfdcan==hfdcan)
    {
      return &FdCanObjects[i];
    }
  }
  return NULL;
} 

static int FDCAN_IRQHandler(int irq, void *context, void *arg)
{
  struct FdCanObject *obj=(struct FdCanObject *)arg;
  obj->Psr= obj->Hfdcan->Instance->PSR;
  HAL_FDCAN_IRQHandler(obj->Hfdcan);
  return OK;
}
static bool FDCAN_Init(uint8_t canIndex, CanXConfigNative *cfg)
{
    FDCAN_HandleTypeDef *canbase = NULL;
    struct FdCanObject *CanObject = &FdCanObjects[canIndex];
    CanObject->Index = canIndex;
    CanObject->Config = *cfg;
    char queue_name[16];
    snprintf(queue_name, sizeof(queue_name), "/CanFdEvt%d", canIndex);

    if (canIndex == 0)
    {
        hfdcan1.Instance = FDCAN1;
        canbase = &hfdcan1;
        CanObject->Hfdcan = canbase;
        canbase->Init.MessageRAMOffset = 0;
        canbase->Init.RxFifo0ElmtsNbr = 62;
        canbase->Init.RxFifo1ElmtsNbr = 0;
    }
    else if (canIndex == 1)
    {
        hfdcan2.Instance = FDCAN2;
        canbase = &hfdcan2;
        CanObject->Hfdcan = canbase;
        canbase->Init.MessageRAMOffset = 1280;
        canbase->Init.RxFifo0ElmtsNbr = 0;
        canbase->Init.RxFifo1ElmtsNbr = 62;
    }

    if ((CanObject[canIndex].Config.IsEnableChannel == 0) && (canbase->State != HAL_FDCAN_STATE_RESET)) // 要求关闭
    {
        HAL_FDCAN_DeInit(canbase);
        return true;
    }
    if (canbase->State != HAL_FDCAN_STATE_RESET) // 已经被打开了!
    {
        HAL_FDCAN_DeInit(canbase);
        // HAL_FDCAN_DeInit(canbase);
        // HAL_CAN_DeInit(canbase);
    }

    if (cfg->FrameFormat == CANX_FRAME_FORMAT_CLASSIC)
    {
        canbase->Init.FrameFormat = FDCAN_FRAME_CLASSIC;
        canbase->Init.RxFifo0ElmtSize = FDCAN_DATA_BYTES_8;
        canbase->Init.RxFifo1ElmtSize = FDCAN_DATA_BYTES_8;
        canbase->Init.TxElmtSize = FDCAN_DATA_BYTES_8;
    }
    else if (cfg->FrameFormat == CANX_FRAME_FORMAT_FD_NO_BRS)
    {
        canbase->Init.FrameFormat = FDCAN_FRAME_FD_NO_BRS;

        canbase->Init.DataPrescaler = cfg->DataRateConfig.Prescaler;
        canbase->Init.DataSyncJumpWidth = cfg->DataRateConfig.Sjw;
        canbase->Init.DataTimeSeg1 = cfg->DataRateConfig.Ts1;
        canbase->Init.DataTimeSeg2 = cfg->DataRateConfig.Ts2;
        canbase->Init.RxFifo0ElmtSize = FDCAN_DATA_BYTES_64;
        canbase->Init.RxFifo1ElmtSize = FDCAN_DATA_BYTES_64;
        canbase->Init.TxElmtSize = FDCAN_DATA_BYTES_64;
    }
    else if (cfg->FrameFormat == CANX_FRAME_FORMAT_FD_BRS)
    {
        canbase->Init.FrameFormat = FDCAN_FRAME_FD_BRS;

        canbase->Init.DataPrescaler = cfg->DataRateConfig.Prescaler;
        canbase->Init.DataSyncJumpWidth = cfg->DataRateConfig.Sjw;
        canbase->Init.DataTimeSeg1 = cfg->DataRateConfig.Ts1;
        canbase->Init.DataTimeSeg2 = cfg->DataRateConfig.Ts2;
        canbase->Init.RxFifo0ElmtSize = FDCAN_DATA_BYTES_64;
        canbase->Init.RxFifo1ElmtSize = FDCAN_DATA_BYTES_64;
        canbase->Init.TxElmtSize = FDCAN_DATA_BYTES_64;

        uint32_t tdcOffset = cfg->DataRateConfig.Prescaler * cfg->DataRateConfig.Ts1;
        tdcOffset = tdcOffset > 0x7f ? 0x7f : tdcOffset;
        HAL_FDCAN_ConfigTxDelayCompensation(canbase, tdcOffset, 0);
        HAL_FDCAN_EnableTxDelayCompensation(canbase);
    }
    if (cfg->RunMode == CANX_RUN_MODE_NORMAL)
    {
        canbase->Init.Mode = FDCAN_MODE_NORMAL;
    }
    else if (cfg->RunMode == CANX_RUN_MODE_LOOPBACK)
    {
        canbase->Init.Mode =FDCAN_MODE_INTERNAL_LOOPBACK  ;
    }
    else if (cfg->RunMode == CANX_RUN_MODE_SILENT)
    {
        canbase->Init.Mode = FDCAN_MODE_BUS_MONITORING;
    }
    else if (cfg->RunMode == CANX_RUN_MODE_SILENT_LOOPBACK)
    {
        canbase->Init.Mode = FDCAN_MODE_EXTERNAL_LOOPBACK;
    }

    canbase->Init.AutoRetransmission = ENABLE;
    canbase->Init.TransmitPause = ENABLE;
    canbase->Init.ProtocolException = ENABLE;

    canbase->Init.NominalPrescaler = cfg->BaudRateConfig.Prescaler;
    canbase->Init.NominalSyncJumpWidth = cfg->BaudRateConfig.Sjw;
    canbase->Init.NominalTimeSeg1 = cfg->BaudRateConfig.Ts1;
    canbase->Init.NominalTimeSeg2 = cfg->BaudRateConfig.Ts2;

    // canbase->Init.MessageRAMOffset = 0;
    canbase->Init.StdFiltersNbr = 0; // 不使用用标准帧过滤器
    canbase->Init.ExtFiltersNbr = 0; // 不使用扩展帧过滤器
    // canbase->Init.RxFifo0ElmtsNbr = 62;
    // canbase->Init.RxFifo0ElmtSize = FDCAN_DATA_BYTES_8;
    // canbase->Init.RxFifo1ElmtsNbr = 62;
    // canbase->Init.RxFifo1ElmtSize = FDCAN_DATA_BYTES_8;
    canbase->Init.RxBuffersNbr = 0;
    canbase->Init.RxBufferSize = FDCAN_DATA_BYTES_8;
    canbase->Init.TxEventsNbr = 0;
    canbase->Init.TxBuffersNbr = 0; // 最大8个字
    canbase->Init.TxFifoQueueElmtsNbr = 8;
    canbase->Init.TxFifoQueueMode = FDCAN_TX_FIFO_OPERATION;
    // canbase->Init.TxElmtSize = FDCAN_DATA_BYTES_8;
    if (HAL_FDCAN_Init(canbase) != HAL_OK)
    {
        return false;
    }
    if (canIndex == 0)
    {
        HAL_FDCAN_ConfigGlobalFilter(canbase, FDCAN_ACCEPT_IN_RX_FIFO0, FDCAN_ACCEPT_IN_RX_FIFO0, DISABLE, DISABLE);
        HAL_FDCAN_ActivateNotification(canbase, FDCAN_IT_RX_FIFO0_NEW_MESSAGE, 0);                                                                                                                                 // 使能新消息接收中断
        HAL_FDCAN_ActivateNotification(canbase, FDCAN_IT_TX_COMPLETE | FDCAN_IT_TX_EVT_FIFO_ELT_LOST | FDCAN_IT_ARB_PROTOCOL_ERROR | FDCAN_IT_DATA_PROTOCOL_ERROR | FDCAN_IT_RESERVED_ADDRESS_ACCESS, 0xffffffff); // 使能消息发送中断，0xffffffff表示所有的发送buffer都触发中断
        irq_attach(STM32_IRQ_FIRST+FDCAN1_IT0_IRQn, FDCAN_IRQHandler, CanObject);
        irq_attach(STM32_IRQ_FIRST+FDCAN1_IT1_IRQn, FDCAN_IRQHandler, CanObject);
        up_enable_irq(STM32_IRQ_FIRST+FDCAN1_IT0_IRQn);
        up_enable_irq(STM32_IRQ_FIRST+FDCAN1_IT1_IRQn);
    }
    else if (canIndex == 1)
    {
        HAL_FDCAN_ConfigGlobalFilter(canbase, FDCAN_ACCEPT_IN_RX_FIFO1, FDCAN_ACCEPT_IN_RX_FIFO1, DISABLE, DISABLE);
        HAL_FDCAN_ActivateNotification(canbase, FDCAN_IT_RX_FIFO1_NEW_MESSAGE, 0);                                                                                                                                 // 使能新消息接收中断
        HAL_FDCAN_ActivateNotification(canbase, FDCAN_IT_TX_COMPLETE | FDCAN_IT_TX_EVT_FIFO_ELT_LOST | FDCAN_IT_ARB_PROTOCOL_ERROR | FDCAN_IT_DATA_PROTOCOL_ERROR | FDCAN_IT_RESERVED_ADDRESS_ACCESS, 0xffffffff); // 使能消息发送中断，0xffffffff表示所有的发送buffer都触发中断
        irq_attach(STM32_IRQ_FIRST+FDCAN2_IT0_IRQn, FDCAN_IRQHandler, CanObject);
        irq_attach(STM32_IRQ_FIRST+FDCAN2_IT1_IRQn, FDCAN_IRQHandler, CanObject);
        up_enable_irq(STM32_IRQ_FIRST+FDCAN2_IT0_IRQn);
        up_enable_irq(STM32_IRQ_FIRST+FDCAN2_IT1_IRQn);

    }
    HAL_FDCAN_Start(canbase);
    return true;
}

// C# managed function declarations
bool Hal_CanX_IsDeviceIndexValid(int32_t deviceIndex)
{
    if(deviceIndex<0)
        return false;
    return deviceIndex< FD_CAN_COUNT;
}
bool Hal_CanX_SetGlobalEventHandle(QueueHandle_t eventHandle,int itemSize)
{
    if(eventHandle==NULL || itemSize!=sizeof(CanXEventNative))
    {
        return false;
    }
    g_can_event_queue = eventHandle;
    return true;
}
bool Hal_CanX_Open(int32_t deviceIndex, CanXConfigNative* config)
{
    if(!Hal_CanX_IsDeviceIndexValid(deviceIndex) || config==NULL)
    {
        return false;
    }
    return FDCAN_Init((uint8_t)deviceIndex, config);
}

void Hal_CanX_Close(int32_t deviceIndex)
{
    if(!Hal_CanX_IsDeviceIndexValid(deviceIndex))
    {
        return;
    }
    struct FdCanObject *obj=&FdCanObjects[deviceIndex];
    if(obj->Hfdcan->State != HAL_FDCAN_STATE_RESET)
    {
        if(deviceIndex==0)
        {
            up_disable_irq(STM32_IRQ_FIRST+FDCAN1_IT0_IRQn);
            up_disable_irq(STM32_IRQ_FIRST+FDCAN1_IT1_IRQn);
            irq_detach(STM32_IRQ_FIRST+FDCAN1_IT0_IRQn);
            irq_detach(STM32_IRQ_FIRST+FDCAN1_IT1_IRQn);
        }
        else if(deviceIndex==1)
        {
            up_disable_irq(STM32_IRQ_FIRST+FDCAN2_IT0_IRQn);
            up_disable_irq(STM32_IRQ_FIRST+FDCAN2_IT1_IRQn);
            irq_detach(STM32_IRQ_FIRST+FDCAN2_IT0_IRQn);
            irq_detach(STM32_IRQ_FIRST+FDCAN2_IT1_IRQn);
        }
        HAL_FDCAN_DeInit(obj->Hfdcan);
    }
}
static uint32_t CANX_DataLen2Dlc(uint8_t dataLen)
{
    if (dataLen<=8)
    {
       return dataLen;
    }
    else if(dataLen<=12)
    {
        return FDCAN_DLC_BYTES_12;
    }
    else if(dataLen<=16)
    {
        return FDCAN_DLC_BYTES_16;
    }
    else if(dataLen<=20)
    {
        return FDCAN_DLC_BYTES_20;
    }
    else if(dataLen<=24)
    {
        return FDCAN_DLC_BYTES_24;
    }
    else if(dataLen<=32)
    {
        return FDCAN_DLC_BYTES_32;
    }
    else if(dataLen<48)
    {
        return FDCAN_DLC_BYTES_48;
    }
    else if(dataLen<=64)
    {
        return FDCAN_DLC_BYTES_64;
    }
    else
    {
        return FDCAN_DLC_BYTES_8;
    }
}
static uint8_t Dlc2DataLen(uint32_t dlc)
{
    switch (dlc)
    {
    case FDCAN_DLC_BYTES_0:
        return 0;
    case FDCAN_DLC_BYTES_1:
        return 1;
    case FDCAN_DLC_BYTES_2:
        return 2;
    case FDCAN_DLC_BYTES_3:
        return 3;
    case FDCAN_DLC_BYTES_4:
        return 4;
    case FDCAN_DLC_BYTES_5:
        return 5;
    case FDCAN_DLC_BYTES_6:
        return 6;
    case FDCAN_DLC_BYTES_7:
        return 7;
    case FDCAN_DLC_BYTES_8:
        return 8;
    case FDCAN_DLC_BYTES_12:
        return 12;
    case FDCAN_DLC_BYTES_16:
        return 16;
    case FDCAN_DLC_BYTES_20:
        return 20;
    case FDCAN_DLC_BYTES_24:
        return 24;
    case FDCAN_DLC_BYTES_32:
        return 32;
    case FDCAN_DLC_BYTES_48:
        return 48;
    case FDCAN_DLC_BYTES_64:
        return 64;
    default:
        return 8;
    }
}

void Hal_CanX_SendPacket(int32_t deviceIndex, CanXPacketNative* packet)
{
    struct FdCanObject *obj=&FdCanObjects[deviceIndex];
    FDCAN_TxHeaderTypeDef txHeader;
    txHeader.Identifier = packet->Identifier;
    txHeader.IdType = packet->Flags& CANX_PACKET_FLAGS_STANDARD ? FDCAN_STANDARD_ID : FDCAN_EXTENDED_ID;
    txHeader.TxFrameType = packet->Flags& CANX_PACKET_FLAGS_DATA ? FDCAN_DATA_FRAME : FDCAN_REMOTE_FRAME;
    txHeader.DataLength = CANX_DataLen2Dlc(packet->DataLen);
    txHeader.ErrorStateIndicator = FDCAN_ESI_ACTIVE;
    txHeader.BitRateSwitch = packet->Flags& CANX_PACKET_FLAGS_BRS ? FDCAN_BRS_ON : FDCAN_BRS_OFF;
    txHeader.FDFormat = packet->Flags& CANX_PACKET_FLAGS_CAN_FD ? FDCAN_FD_CAN : FDCAN_CLASSIC_CAN;
    txHeader.TxEventFifoControl = FDCAN_NO_TX_EVENTS;
    txHeader.MessageMarker = 0;
    obj->CurrentSentKey=packet->Key;
    if (HAL_FDCAN_AddMessageToTxFifoQ(obj->Hfdcan, &txHeader, packet->Data) != HAL_OK)
    {
        CanXEventNative evt;
        evt.EventType = CANX_EVENT_TYPE_SENT_RESULT;
        evt.TimeStamp = 0;//TODO: get timestamp
        evt.ChannelIndex = obj->Index;
        evt.CanXSentResult.ErrorCode=CAN_ERROR_TX_BUSY;
        evt.CanXSentResult.Key=obj->CurrentSentKey;
        El_SendQueue(g_can_event_queue, (void *)&evt, sizeof(evt), 0);//is ISR:0
    }

}





void HAL_FDCAN_TxBufferCompleteCallback(FDCAN_HandleTypeDef *hfdcan, uint32_t BufferIndexes)
{
  struct FdCanObject *obj=GetFdCanObject(hfdcan);
  if (obj && g_can_event_queue)
  {
      CanXEventNative evt;
      evt.EventType = CANX_EVENT_TYPE_SENT_RESULT;
      evt.TimeStamp = 0;//TODO: get timestamp
      evt.ChannelIndex = obj->Index;
      evt.CanXSentResult.ErrorCode=0;
      evt.CanXSentResult.Key=obj->CurrentSentKey;
      //_MQ_SEND(obj->CanFdEventQueue, (const char *)&evt, sizeof(evt), 0);
      El_SendQueue(g_can_event_queue, (void *)&evt, sizeof(evt), 1);//is ISR:1
  }
}
static uint32_t ProcessErrorCode(uint32_t ec)
{
    uint32_t myec = 0;
    // configASSERT((ec == 0) || (ec == 7));
    switch (ec)
    {
    case 1:
        myec = CAN_ERROR_STF;
        break;
    case 2:
        myec = CAN_ERROR_FOR;
        break;
    case 3:
        myec = CAN_ERROR_ACK;
        break;
    case 4:
        myec = CAN_ERROR_BR;
        break;
    case 5:
        myec = CAN_ERROR_BD;
        break;
    case 6:
        myec = CAN_ERROR_CRC;
        break;
    }
    return myec;
}
void HAL_FDCAN_ErrorCallback(FDCAN_HandleTypeDef *hfdcan)
{
	struct FdCanObject *obj=GetFdCanObject(hfdcan);
	//todo 区分是发送错误还是接收错误
	uint32_t psr = obj->Psr;
	uint8_t act=psr>>3&3;
	uint8_t lec=psr&7;
	uint8_t dlec=(psr>>8)&7;
	uint32_t my_error_code = 7;
	if (obj && g_can_event_queue)
	{
		CanXEventNative evt;
		bool is_send_queue=false;
		if(act==0 || act==3)
		{
			if (((hfdcan->ErrorCode & HAL_FDCAN_ERROR_PROTOCOL_ARBT) != 0) || ((hfdcan->ErrorCode & HAL_FDCAN_ERROR_PROTOCOL_DATA) != 0))
			{
				if ((lec != 0) && (lec != 7)) // 如果lec不为7 说明是No BRS 或者经典CAN
				{
					my_error_code = ProcessErrorCode(lec);
				}
				else if ((dlec != 0) && (dlec != 7))
				{ // 说明是CANFD+BRS
					my_error_code = ProcessErrorCode(dlec);
				}
				evt.EventType = CANX_EVENT_TYPE_SENT_RESULT;
				evt.CanXSentResult.ErrorCode = my_error_code;
				evt.CanXSentResult.Key = obj->CurrentSentKey;
				is_send_queue=true;
			}
			is_send_queue=false;
		}
		else
		{
			if ((lec != 0) && (lec != 7))
			{
				my_error_code = ProcessErrorCode(lec);
				evt.CanXRxErrorEvent.Flags=0;
			}
			else if ((dlec != 0) && (dlec != 7))
			{
				my_error_code = ProcessErrorCode(dlec);
				evt.CanXRxErrorEvent.Flags=CANX_PACKET_FLAGS_CAN_FD;
			}
			evt.CanXRxErrorEvent.ErrorCode = my_error_code;
			evt.EventType = CANX_EVENT_TYPE_RX_ERROR_EVENT;
			is_send_queue=true;
		}
		evt.TimeStamp = 0;//TODO: get timestamp
		evt.ChannelIndex = obj->Index;
		hfdcan->ErrorCode = HAL_FDCAN_ERROR_NONE;
		if(is_send_queue)
		{
			El_SendQueue(g_can_event_queue, (void *)&evt, sizeof(evt), 1);//is ISR:1
		}      
	}
	FDCAN_ProtocolStatusTypeDef ps;
	HAL_FDCAN_GetProtocolStatus(hfdcan, &ps);
	if (ps.BusOff)
	{
		hfdcan->Instance->CCCR &= ~FDCAN_CCCR_INIT; /* Clear CCCR.INIT bit to exit from Bus-off state*/	
		while ((hfdcan->Instance->CCCR & FDCAN_CCCR_INIT) != 0); // wait for synchronization
	}
}

static void RxCallBack(FDCAN_HandleTypeDef *hfdcan, uint32_t RxFifoITs)
{
    FDCAN_RxHeaderTypeDef header;
    uint8_t rxData[64];
    uint32_t itflag = 0;
    if ((RxFifoITs & FDCAN_IT_RX_FIFO0_NEW_MESSAGE) != RESET)
    {
        itflag = FDCAN_IT_RX_FIFO0_NEW_MESSAGE;
        if (HAL_FDCAN_GetRxMessage(hfdcan, FDCAN_RX_FIFO0, &header, rxData) != HAL_OK)
        {
            Error_Handler();
        }
    }
    else if ((RxFifoITs & FDCAN_IT_RX_FIFO1_NEW_MESSAGE) != RESET)
    {
        itflag = FDCAN_IT_RX_FIFO1_NEW_MESSAGE;
        if (HAL_FDCAN_GetRxMessage(hfdcan, FDCAN_RX_FIFO1, &header, rxData) != HAL_OK)
        {
            Error_Handler();
        }
    }
    else
    {
        Error_Handler();
    }
    struct FdCanObject *obj=GetFdCanObject(hfdcan);
    if (obj && g_can_event_queue)
    {
        CanXEventNative evt;
        memset(&evt, 0, sizeof(evt));
        evt.EventType = CANX_EVENT_TYPE_RX_PACKET;
        evt.ChannelIndex = obj->Index;
        evt.TimeStamp = 0;//TODO: get timestamp
        evt.CanXRxPacket.Identifier = header.Identifier;
        if(header.RxFrameType==FDCAN_DATA_FRAME)
        {
            evt.CanXRxPacket.Flags|=CANX_PACKET_FLAGS_DATA;
        }
        if(header.IdType==FDCAN_STANDARD_ID)
        {
            evt.CanXRxPacket.Flags|=CANX_PACKET_FLAGS_STANDARD;
        }
        if(header.FDFormat==FDCAN_FD_CAN)
        {
            evt.CanXRxPacket.Flags|=CANX_PACKET_FLAGS_CAN_FD;
        }
        if(header.BitRateSwitch==FDCAN_BRS_ON)
        {
            evt.CanXRxPacket.Flags|=CANX_PACKET_FLAGS_BRS;
        }
        if(header.ErrorStateIndicator==FDCAN_ESI_PASSIVE)
        {
            evt.CanXRxPacket.Flags|=CANX_PACKET_FLAGS_ESI;
        }
        evt.CanXRxPacket.DataLen = Dlc2DataLen(header.DataLength);
        memcpy(evt.CanXRxPacket.Data, rxData, evt.CanXRxPacket.DataLen);
        El_SendQueue(g_can_event_queue, (void *)&evt, sizeof(evt), 1);//is ISR:1
    }
}
void HAL_FDCAN_RxFifo0Callback(FDCAN_HandleTypeDef *hfdcan, uint32_t RxFifo0ITs)
{
    RxCallBack(hfdcan, RxFifo0ITs);
}
void HAL_FDCAN_RxFifo1Callback(FDCAN_HandleTypeDef *hfdcan, uint32_t RxFifo1ITs)
{
    RxCallBack(hfdcan, RxFifo1ITs);
}

