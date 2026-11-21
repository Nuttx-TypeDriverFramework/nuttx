#ifndef __DRIVERS_TYPED_SDMMC_SD_PROTOCOL_H
#define __DRIVERS_TYPED_SDMMC_SD_PROTOCOL_H

#include <nuttx/typed/sdmmc.h>

/* One command at a time.  The host owns this state and the SCR workspace. */
struct sd_protocol_command
{
  uint32_t index;
  uint32_t argument;
  uint32_t response_kind;
  uint32_t metadata_bytes;
};

struct sd_protocol_state
{
  uint32_t stage;
  uint32_t allowed_width_mask;
  uint32_t signal_microvolt;
  uint32_t ocr;
  uint32_t rca;
  uint32_t ocr_polls;
  uint32_t cmd8_ok;
  uint32_t block_addressed;
  uint32_t selected_width;
  uint64_t block_count;
  uint32_t write_protected;
  uint8_t scr[8];
};

os_result sd_protocol_begin(struct sd_protocol_state *state,
                            uint32_t allowed_width_mask,
                            uint32_t signal_microvolt);
os_result sd_protocol_next(const struct sd_protocol_state *state,
                           struct sd_protocol_command *command);
os_result sd_protocol_accept(struct sd_protocol_state *state,
                             const os_sd_command_response *response);
os_result sd_protocol_card(const struct sd_protocol_state *state,
                           os_sd_card_info *card);

/* The backend reports the 128 CSD payload bits, MSB first in word 0. */
os_result sd_protocol_parse_csd(const os_sd_command_response *response,
                                uint64_t *block_count,
                                uint32_t *write_protected);
os_result sd_protocol_sector_argument(uint64_t lba, uint32_t block_addressed,
                                      uint32_t *argument);

#endif
