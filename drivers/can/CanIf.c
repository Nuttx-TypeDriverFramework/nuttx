#include <nuttx/config.h>
#include <nuttx/can/canif.h>
#include <pthread.h>
#include <unistd.h>
#include <time.h>
#include <string.h>
#include <stdio.h>
#include <assert.h>
#include <nuttx/mutex.h>
#include <nuttx/semaphore.h>
#include <nuttx/EmbedLibrary.h>
#include <debug.h>
enum BusOffModeState
{
    NoBusOffMode,
    QuickRestoreMode,
    SlowRestoreMode,
};

struct CanIf_BusOffManager
{
    uint32_t RestoreCount;
    uint32_t StartTickOfCurrentMode;
    enum BusOffModeState Mode;
    timer_t BusOffTimerId;
};

struct CanIf_Object
{
    uint8_t Index;
    enum CanIf_State_Type State;
    struct CanIf_BusOffManager BusOffManager;
    struct CanIf_BusOffConfig BusOffConfig;
    //定义NUTTX递归锁
    El_Mutex_t CanIfLock;
    El_Queue_t TxConfirmQueue;
};
El_Queue_t RxIndicationQueue;
struct CanIf_Object CanIfObjects[CONFIG_ICS_CAN_MAX_CHANNEL];

struct CanIf_ProcessMessage_Type **CAN_RECEIVE_ARRAY=NULL;
int CAN_RECEIVE_ARRAY_LENGTH = 0;


int CanIf_RxIndicationFromIsr(struct CanIf_Packet *rxMsg)
{
    QueueState queueSendResult = El_SendQueue(RxIndicationQueue,rxMsg,sizeof(struct CanIf_Packet),0);
    int re = -1;
    if (queueSendResult == QueueState_OK)
    {
        re = 0;
    }
    else
    {
        re = -1;
    }
    return re;
}

int CanIf_TxConfirmationFromIsr(int canChannelIndex, int32_t result)
{
    int re = 0;
    struct CanIf_Object *canobj = &CanIfObjects[canChannelIndex];
    //xQueueSendFromISR(TxCompleteQueues[canChannelIndex], &result, &xHigherPriorityTaskWoken);
    BaseType_t queueSendResult =  El_SendQueue(canobj->TxConfirmQueue, &result,sizeof(result),0);
    if (queueSendResult == pdPASS)
    {
        re = 0;
    }
    else
    {
        re = -1;
    }
    return re;
}
int CanIf_WaitTxConfirmation(int canChannelIndex, int *result, uint32_t timeout)
{
    int re = 0;
    int temp;
    struct CanIf_Object *canobj = &CanIfObjects[canChannelIndex];
    BaseType_t queueSendResult =  El_ReceiveQueue(canobj->TxConfirmQueue, &temp,sizeof(temp),timeout,0);
    if (queueSendResult == pdPASS)
    {
        if (result)
            *result = temp;
        re = 0;
    }
    else
    {
        re = -1;
    }
    return re;
}

struct CanIf_ProcessMessage_Type *CanIf_GetProcessMessageObject(uint32_t id, uint32_t flags, uint8_t channelIndex)
{

    //FOR_EACH(struct CanIf_ProcessMessage_Type,  CAN_RECEIVE_ARRAY, CAN_RECEIVE_ARRAY_LENGTH)
    for(int i=0;i<CAN_RECEIVE_ARRAY_LENGTH;i++)
    {
        struct CanIf_ProcessMessage_Type *iter = CAN_RECEIVE_ARRAY[i];
        if ((iter)->IsRegionalMode == false)
        {
            if (((iter)->IdentifierConfig.Identifier == id) && (((iter)->Flags & flags) == flags) && ((iter)->ChannelIndex == channelIndex))
            {
                return (iter);
            }
        }
        else
        {
            if (((iter)->IdentifierConfig.IdentifierRang.MinIdentifier <= id) && ((iter)->IdentifierConfig.IdentifierRang.MaxIdentifier >= id) && (((iter)->Flags & flags) == flags) && ((iter)->ChannelIndex == channelIndex))
            {
                return (iter);
            }
        }
        iter++;
    }
    return NULL;
}


void CanIf_ProcessMessageObject(struct CanIf_Packet *packet)
{
    struct CanIf_ProcessMessage_Type **iter = CAN_RECEIVE_ARRAY;

    for (int i = 0; i < CAN_RECEIVE_ARRAY_LENGTH; i++)
    {
        struct CanIf_ProcessMessage_Type *p = NULL;
        if (iter[i]->IsRegionalMode == false)
        {
            if ((iter[i]->IdentifierConfig.Identifier == packet->Identifier) && ((iter[i]->Flags & packet->Flags) == packet->Flags) && (iter[i]->ChannelIndex == packet->ChannelIndex))
            {
                p = iter[i];
            }
        }
        else
        {
            if ((iter[i]->IdentifierConfig.IdentifierRang.MinIdentifier <= packet->Identifier) && (iter[i]->IdentifierConfig.IdentifierRang.MaxIdentifier >= packet->Identifier) && ((iter[i]->Flags & packet->Flags) == packet->Flags) && (iter[i]->ChannelIndex == packet->ChannelIndex))
            {
                p = iter[i];
            }
        }
        if (p && p->ProcessCanMessage)
        {
            p->ProcessCanMessage(packet);
        }
    }
    return;
}

static void CanIfRxTask(void *arg)
{
    (void)arg;
    static struct CanIf_Packet bsp_rxmsg;
    for (;;)
    {
        //if (xQueueReceive(RxIndicationQueue, &bsp_rxmsg, portMAX_DELAY) != pdPASS)
        if (El_ReceiveQueue(RxIndicationQueue, &bsp_rxmsg,sizeof(bsp_rxmsg), -1,0) != QueueState_OK)
        {
            continue;
        }
        struct CanIf_ProcessMessage_Type *iter = CanIf_GetProcessMessageObject(bsp_rxmsg.Identifier, bsp_rxmsg.Flags, bsp_rxmsg.ChannelIndex);
        if (iter == NULL)
            continue;
        if (iter->ProcessCanMessage != NULL)
        {
            iter->ProcessCanMessage(&bsp_rxmsg);
        }
    }
}



// POSIX定时器回调
static void CanIfBusOffTimerCallBack(union sigval sv)
{
    struct CanIf_Object *canobj = (struct CanIf_Object *)sv.sival_ptr;
    canobj->BusOffManager.Mode = NoBusOffMode;
    canobj->State = CANIF_CS_STARTED;
    // Mcal_Can_DeInit(canobj->Index);
    // Mcal_Can_Init(canobj->Index);
}

int CanIf_Init(int processMessageArrayLength,struct CanIf_ProcessMessage_Type **processMessageArray, struct CanIf_BusOffConfig **busOffConfigs)
{
    CAN_RECEIVE_ARRAY = processMessageArray;
    CAN_RECEIVE_ARRAY_LENGTH = processMessageArrayLength;
    RxIndicationQueue = El_CreateQueue("CanIfRxIndicationQueue", sizeof(struct CanIf_Packet), CONFIG_ICS_CANIF_RX_INDICATION_QUEUE_LENGTH);
    if(RxIndicationQueue==NULL)
    {
        canerr("CanIf RxIndicationQueue create failed!\n");
        return -1;
    }
    
    for (int i = 0; i < CONFIG_ICS_CAN_MAX_CHANNEL; i++)
    {
        struct CanIf_Object *canobj = &CanIfObjects[i];
        canobj->Index = i;
        
        if(busOffConfigs!=NULL)
        {
            if(busOffConfigs[i]!=NULL)
            {
                canobj->BusOffConfig = *busOffConfigs[i];
            }
            else
            {
                canobj->BusOffConfig.QuickRestoreTimeSpan = 1;
                canobj->BusOffConfig.SlowRestoreTimeSpan = 5;
                canobj->BusOffConfig.MaxQuickRestoreTimes = 3;
            }
        }
        else
        {
            canobj->BusOffConfig.QuickRestoreTimeSpan = 1;
            canobj->BusOffConfig.SlowRestoreTimeSpan = 5;
            canobj->BusOffConfig.MaxQuickRestoreTimes = 3;
        }

        canobj->BusOffManager.Mode = NoBusOffMode;

        canobj->CanIfLock=El_CreateMutex("CanIfMutex");
        canobj->TxConfirmQueue = El_CreateQueue("CanIfTxConfirmQueue", sizeof(int), CONFIG_ICS_CANIF_TX_CONFIRM_QUEUE_LENGTH);
        if (canobj->TxConfirmQueue == NULL)
        {
            canerr("CanIf Tx Confirm Queue create failed!\n");
            return -1;
        }

        // 创建POSIX定时器
        struct sigevent sev;
        memset(&sev, 0, sizeof(sev));
        sev.sigev_notify = SIGEV_THREAD;
        sev.sigev_value.sival_ptr = canobj;
        sev.sigev_notify_function = CanIfBusOffTimerCallBack;
        int ret = timer_create(CLOCK_REALTIME, &sev, &canobj->BusOffManager.BusOffTimerId);
        DEBUGASSERT(ret == 0);
        //char interface_name[16];
        //sprintf(interface_name, "/dev/can%d", i);
        //canobj->charDeviceCan.openDevice(interface_name);
        //canobj->charDeviceCan.setRxCallback(_CanRxCallback);
        //canobj->charDeviceCan.startRxThread();
    }
    //创建接收处理任务
    El_Thread_t canif_rx_task = El_CreateThread("CanIfRxTask", CONFIG_ICS_CAN_IF_RX_TASK_PRIORITY, CanIfRxTask, NULL, CONFIG_ICS_CAN_IF_RX_TASK_STACKSIZE);
    if (canif_rx_task == 0)
    {
        canerr("CanIf Rx Task create failed!\n");
        return -1;
    }

    return 0;
}
int CanIf_DeInit(void)
{
    for (size_t i = 0; i < CONFIG_ICS_CAN_MAX_CHANNEL; i++)
    {
        struct CanIf_Object *canobj = &CanIfObjects[i];
        //canobj->charDeviceCan.stopRxThread();
        //canobj->charDeviceCan.closeDevice();
        timer_delete(canobj->BusOffManager.BusOffTimerId);
    }
    return 0;
}

void CanIf_EventNotify(uint8_t channelIndex, void *arg, enum CanIf_Event eve)
{
    struct CanIf_Object *canobj = &CanIfObjects[channelIndex];
    if (eve == BusOff)
    {
        canobj->State = CANIF_CS_STOPPED;
        if (canobj->BusOffManager.Mode == NoBusOffMode)
        {
            struct itimerspec its;
            memset(&its, 0, sizeof(its));
            if (canobj->BusOffManager.RestoreCount < canobj->BusOffConfig.MaxQuickRestoreTimes)
            {
                canobj->BusOffManager.Mode = QuickRestoreMode;
                canobj->BusOffManager.RestoreCount++;
                its.it_value.tv_sec = canobj->BusOffConfig.QuickRestoreTimeSpan;
            }
            else
            {
                canobj->BusOffManager.Mode = SlowRestoreMode;
                canobj->BusOffManager.RestoreCount = 0;
                its.it_value.tv_sec = canobj->BusOffConfig.SlowRestoreTimeSpan;
            }
            timer_settime(canobj->BusOffManager.BusOffTimerId, 0, &its, NULL);
        }
    }
}

__attribute__((weak))  int Bsp_Can_Write(uint8_t channelIndex, struct CanIf_Packet *tx)
{
    return ERROR;
}

int CanIf_Transmit(struct CanIf_Packet *tx, uint32_t timeout)
{
    ASSERT(tx != NULL);
    ASSERT(tx->ChannelIndex < CONFIG_ICS_CAN_MAX_CHANNEL);
    struct CanIf_Object *canobj = &CanIfObjects[tx->ChannelIndex];
    El_TakeMutex(canobj->CanIfLock, timeout,0);
    int r = Bsp_Can_Write(tx->ChannelIndex, tx);
    El_ReleaseMutex(canobj->CanIfLock,0);
    int32_t bsp_error_code=0;
    r=CanIf_WaitTxConfirmation(tx->ChannelIndex, &bsp_error_code, timeout);
    if(r!=0)
    {
        return -1;
    }
    
    return bsp_error_code;
}

enum CanIf_State_Type CanIf_GetState(uint8_t channelIndex)
{
    return CanIfObjects[channelIndex].State;
}

int CanIf_SetState(uint8_t channelIndex, enum CanIf_State_Type state)
{
    CanIfObjects[channelIndex].State = state;
    return 0;
}