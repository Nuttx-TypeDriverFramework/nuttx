#ifndef __DRIVERS_TYPED_SDMMC_SD_BLOCK_H
#define __DRIVERS_TYPED_SDMMC_SD_BLOCK_H

#include <nuttx/typed/sdmmc.h>

os_result sd_block_register_instance(os_descriptor_id block,
                                     os_descriptor_id host,
                                     const os_sd_card_info *card);

#endif
