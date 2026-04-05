#include "EmbedLibrary.h"
#include "Firmware.Interface.h"
#include "Firmware.Port.h"
#include "SoftCrc32.h"

extern "C" {

__attribute__((optimize("O0"))) void BootLoaderTask(void)
{
    bool checkApp = false;
    ReadAllRomMetaFirmwareInfos();
    if (IsReadAppFirmwareSuccess)
    {
        checkApp = CheckFirmware(&AppFirmware, CheckFirmware_AlgorithmType_Crc, 0);

        if (checkApp)
        {
            JmpToLocalFirmware(&AppFirmware, AppImagePackedStartAddress);
        }
    }
    while (1)
        ;
}

}
