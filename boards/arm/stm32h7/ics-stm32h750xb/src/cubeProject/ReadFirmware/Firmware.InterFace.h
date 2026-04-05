#ifndef Firmware_Interface_H
#define Firmware_Interface_H

#define Firmware_Magic_Number  0x5D5D5D5D

#include"firmwareV12.h"
#include "mbedtls/aes.h"
#ifdef  __cplusplus
extern "C" {
#endif

#define NeedUpdateFirmware_Word  0xA5A5A5A5
#define PackTableLength			0x800

#define CheckFirmware_AlgorithmType_Crc    0x1
#define CheckFirmware_AlgorithmType_Cmac   0x2
#define CheckFirmware_AlgorithmType_Hash   0x3
#define CheckFirmware_AlgorithmType_Signature    0x4



typedef struct DecryptFirmwareEngine
{
    RomMetaFirmwareInfo_t Table;
    mbedtls_aes_context AesObject;
    uint32_t IvLength;
    uint8_t Iv[32];
}DecryptFirmwareEngine_t;


extern void DisablePFLashEccTrap(void);
extern void EnablePFLashEccTrap(void);
#define ReadPFlashBeforeHook() DisablePFLashEccTrap();
#define ReadPFlashAfterHook() EnablePFLashEccTrap();

bool CheckFirmwareHeader(RomMetaFirmwareInfo_t *fw);
bool GetRomMetaFirmwareInfo(RomMetaFirmwareInfo_t *fw, uint32_t startAddressOfFirmware);
bool ReadAllRomMetaFirmwareInfos(void);
bool CheckFirmware(RomMetaFirmwareInfo_t *fw, uint32_t algorithmType,uint32_t offset);
void JmpToLocalFirmware(RomMetaFirmwareInfo_t *localFirmware,uint32_t imagePackedBaseAddress);
uint32_t GetFirmwareUpdateFlag(const char *firmwareName);
void SetFirmwareUpdateFlag(const char *firmwareName,uint32_t updateFlag);
bool IsEnableHsm(void);

int DecryptFirmwareEngineInit(DecryptFirmwareEngine_t *engine,uint32_t startAddressOfFirmware);
int DecryptFirmwareEngineUpdate(DecryptFirmwareEngine_t *engine,uint32_t length,uint8_t *cipherText,uint8_t *plainText);
int DecryptFirmwareEngineFinish(DecryptFirmwareEngine_t *engine);

extern RomMetaFirmwareInfo_t BootManagerFirmware;
extern RomMetaFirmwareInfo_t BootFirmware;
extern RomMetaFirmwareInfo_t AppFirmware;
extern bool IsReadBootManagerFirmwareSuccess ;
extern bool IsReadBootFirmwareSuccess ;
extern bool IsReadAppFirmwareSuccess ;

#ifdef  __cplusplus
}
#endif

#endif
