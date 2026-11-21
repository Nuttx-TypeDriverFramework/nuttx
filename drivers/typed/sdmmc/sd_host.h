#ifndef __DRIVERS_TYPED_SDMMC_SD_HOST_H
#define __DRIVERS_TYPED_SDMMC_SD_HOST_H

#include <nuttx/typed/backend/block.h>
#include <nuttx/typed/sdmmc.h>
#include <stdbool.h>

/* Card-detect ISR ingress; true is present after board debounce. */
os_result sd_host_backend_report_media(os_descriptor_id host, bool present);
/* Selected compiled factory supplies its exact BLOCK binding and paths. */
os_result sd_host_bind_dynamic_template(os_descriptor_id host,
                                         uint32_t block_binding_id,
                                         const char *card_path,
                                         const char *block_path);

os_result sd_host_card_snapshot(os_descriptor_id host, os_sd_card_info *out);
os_result sd_host_sector_start(os_descriptor_id host,
                               const os_block_backend_plan *plan,
                               os_descriptor_id block_descriptor);
os_result sd_host_sector_stop(os_descriptor_id host, os_request_id marker);

#endif
