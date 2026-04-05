#include "stdint.h"
#include "Firmware.Interface.h"
#include "Firmware.Port.h"
#include "main.h"

const unsigned char Force[ForceLen] = {0xAA, 0xEE, 0x2E, 0x9B, 0xAA, 0xD1, 0xB5, 0x72, 0xF1, 0x29, 0xEC, 0xDF, 0x12, 0xA0, 0x65, 0xA8};
const unsigned char DefaultIv[ForceLen] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
const unsigned char DefaultKey[ForceLen] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
const unsigned char Firmware_PublicKey_N[] =
    {
};

const unsigned char Firmware_PublicKey_E[Firmware_PublicKey_E_Len] =
    {
};
void DisablePFLashEccTrap()
{
}
void EnablePFLashEccTrap()
{
}

bool IsEnableHsm(void)
{
  return false;
}

uint32_t UpdateFlag;
uint32_t GetFirmwareUpdateFlag(const char *firmwareName)
{
  (void)firmwareName;
  uint32_t *ptr=(uint32_t *)&__BootAppComSramStart__;
  return *ptr;
}

void SetFirmwareUpdateFlag(const char *firmwareName, uint32_t updateFlag)
{
  (void)firmwareName;
  uint32_t *ptr=(uint32_t *)&__BootAppComSramStart__;
  *ptr=updateFlag;
}
typedef void (*jmpAddr_t)(void);
void JmpToLocalFirmware(RomMetaFirmwareInfo_t *localFirmware, uint32_t imagePackedBaseAddress)
{
  static jmpAddr_t jmpFun = 0; // 必须是静态变量，因为等下需要更换到MSP
  static uint32_t addr = 0;    // 必须是静态变量，因为等下需要更换到MSP
  addr = localFirmware->EntryPointOffset + imagePackedBaseAddress + PackTableLength;
  jmpFun = (jmpAddr_t)(*((uint32_t *)(addr + 4)));

  __set_PRIMASK(1);

  SysTick->CTRL = 0;
  SysTick->LOAD = 0;
  SysTick->VAL = 0;

  for (uint32_t i = 0; i < 8; i++)
  {
    NVIC->ICER[i] = 0xFFFFFFFF;
    NVIC->ICPR[i] = 0xFFFFFFFF;
  }
  // 对于BootManager没有初始化任何外设(包括时钟/SVC等 都没有用),所以啥也不需要关闭
  // 对于Boot初始化了SysTick/SVC/PendSVC 关闭这三个即可
  // 对于APP哪也不跳转,就是复位而已,所以啥也不用管
  NVIC_DisableIRQ(SysTick_IRQn);
  NVIC_DisableIRQ(SVCall_IRQn);
  NVIC_DisableIRQ(PendSV_IRQn);

  __set_PRIMASK(0);
  __set_PSP(*((uint32_t *)(addr)));
  __set_CONTROL(0);
  __set_MSP(*((uint32_t *)(addr)));
  jmpFun();
}
