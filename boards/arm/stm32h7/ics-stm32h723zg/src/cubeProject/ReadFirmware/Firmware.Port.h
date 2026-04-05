#ifndef Firmware_Port_H
#define Firmware_Port_H

#include "stdbool.h"
#include "FirmwareV12.h"
#include "Firmware.Interface.h"
// 如果你找不到如果关闭FlashECC，请使用这个函数实现

#ifdef __cplusplus
extern "C"
{
#endif


	
extern int BOOT_IMAGE_START;
extern int APP_IMAGE_START;
extern int __BootAppComSramStart__;



#define BootManagerPackedImageStartAddress 0x08000000
#define AppImagePackedStartAddress (0x90000000)



#define ForceLen 16
    extern const unsigned char Force[ForceLen];
    extern const unsigned char DefaultIv[ForceLen];
    extern const unsigned char DefaultKey[ForceLen];

#define Firmware_PublicKey_N_Len 0
#define Firmware_PublicKey_E_Len 0
    extern const unsigned char Firmware_PublicKey_N[Firmware_PublicKey_N_Len];
    extern const unsigned char Firmware_PublicKey_E[Firmware_PublicKey_E_Len];

#ifdef __cplusplus
}
#endif

#endif
