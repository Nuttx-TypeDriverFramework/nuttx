#ifdef __NuttX__
#  include <nuttx/config.h>
#endif

#include "sdmmc_internal.h"

#define EMMC_OCR_SECTOR_MODE_ARG   UINT32_C(0x40FF8080)
#define EMMC_OCR_ACCESS_SHIFT      29u
#define EMMC_OCR_ACCESS_SECTOR     2u
#define EMMC_ASSIGNED_RCA          2u

#define EMMC_EXT_CSD_BUS_WIDTH     183u
#define EMMC_EXT_CSD_HS_TIMING     185u
#define EMMC_EXT_CSD_DEVICE_TYPE   196u
#define EMMC_EXT_CSD_SEC_COUNT     212u
#define EMMC_EXT_CSD_SEC_FEAT      231u

#define EMMC_DEV_TYPE_HS_52        0x02u
#define EMMC_SEC_FEAT_GB_CL_EN     0x10u

static inline uint32_t emmc_read_le32(const uint8_t *p)
{
  return (uint32_t)p[0] | ((uint32_t)p[1] << 8u) |
         ((uint32_t)p[2] << 16u) | ((uint32_t)p[3] << 24u);
}

static os_result emmc_switch_byte(os_sdmmc_slot *slot, uint8_t index,
                                  uint8_t value, os_deadline deadline)
{
  uint32_t arg = (UINT32_C(3) << 24u) | ((uint32_t)index << 16u) |
                 ((uint32_t)value << 8u);

  OS_TRY(sdmmc_exec_cmd_r1(slot, SDMMC_CMD_SWITCH, OS_SDMMC_RESP_R1B,
                           arg, true, deadline));
  return sdmmc_wait_card_tran(slot, deadline, true);
}

os_result sdmmc_init_mmc(os_sdmmc_slot *slot, os_deadline deadline,
                         bool *out_no_response)
{
  const os_block_family_config_t *fcfg = sdmmc_slot_fcfg(slot);
  os_sdmmc_bus_config bcfg;
  os_sdmmc_cmd cmd;
  os_deadline ident_dl;
  uint64_t legacy_sectors = 0u;
  uint32_t spec_vers;
  uint32_t ds_hz;
  bool first_cmd1 = true;

  if (out_no_response != NULL)
    {
      *out_no_response = false;
    }

  /* 1. CMD0 reset + open-drain CMD line for eMMC identification */
  OS_TRY(sdmmc_cmd_go_idle(slot, deadline));
  OS_TRY(sdmmc_apply_bus(slot, &bcfg, SDMMC_IDENT_HZ, OS_SDMMC_BUS_WIDTH_1B,
                         OS_SDMMC_TIMING_IDENT, true));

  /* 2. Loop CMD1 (0x40FF8080 Sector Mode, R3) */
  ident_dl = sdmmc_clamp_deadline_ms(deadline, SDMMC_IDENT_TIMEOUT_MS);
  for (;;)
    {
      os_result res;

      OS_TRY(sdmmc_check_deadline(slot, ident_dl));
      sdmmc_cmd_init(&cmd, SDMMC_CMD_SEND_OP_COND, OS_SDMMC_RESP_R3,
                     OS_SDMMC_CMD_FLAG_NONE, EMMC_OCR_SECTOR_MODE_ARG);
      res = sdmmc_exec_cmd(slot, &cmd, ident_dl);
      if (res.code != OS_OK)
        {
          if (first_cmd1 && res.code == OS_TIMEOUT)
            {
              if (out_no_response != NULL)
                {
                  *out_no_response = true;
                }
              return sdmmc_res(OS_NO_MEDIA);
            }
          return res;
        }

      first_cmd1 = false;
      if ((cmd.resp[0] & SDMMC_OCR_BUSY) != 0u)
        {
          uint32_t access = (cmd.resp[0] >> EMMC_OCR_ACCESS_SHIFT) & 0x03u;
          slot->high_capacity_lba = (access == EMMC_OCR_ACCESS_SECTOR);
          break;
        }

      OS_TRY(sdmmc_check_deadline(slot, ident_dl));
      sdmmc_sleep_bounded_us(ident_dl, 200u);
    }

  /* 3. CMD2: ALL_SEND_CID (R2) */
  sdmmc_cmd_init(&cmd, SDMMC_CMD_ALL_SEND_CID, OS_SDMMC_RESP_R2,
                 OS_SDMMC_CMD_FLAG_NONE, 0u);
  OS_TRY(sdmmc_exec_cmd(slot, &cmd, deadline));
  slot->info.manufacturer_id = (uint8_t)sdmmc_r2_bits(cmd.resp, 127u, 120u);
  sdmmc_extract_ascii_pnm(cmd.resp, 103u, 6u, slot->info.product_name);

  /* 4. CMD3: SET_RELATIVE_ADDR (Host assigns RCA = 2u) + push-pull CMD */
  slot->rca = EMMC_ASSIGNED_RCA;
  OS_TRY(sdmmc_exec_cmd_r1(slot, SDMMC_CMD_SEND_RELATIVE_ADDR, OS_SDMMC_RESP_R1,
                           slot->rca << 16u, false, deadline));
  OS_TRY(sdmmc_apply_bus(slot, &bcfg, SDMMC_IDENT_HZ, OS_SDMMC_BUS_WIDTH_1B,
                         OS_SDMMC_TIMING_IDENT, false));

  /* 5. CMD9: SEND_CSD (R2) + CMD7: SELECT_CARD */
  sdmmc_cmd_init(&cmd, SDMMC_CMD_SEND_CSD, OS_SDMMC_RESP_R2,
                 OS_SDMMC_CMD_FLAG_NONE, slot->rca << 16u);
  OS_TRY(sdmmc_exec_cmd(slot, &cmd, deadline));
  spec_vers = sdmmc_r2_bits(cmd.resp, 125u, 122u);
  sdmmc_record_csd_write_protect(slot, cmd.resp);
  if (sdmmc_parse_csd_v1_sectors(cmd.resp, &legacy_sectors).code == OS_OK)
    {
      slot->info.sector_count = legacy_sectors;
    }
  OS_TRY(sdmmc_cmd_select_card(slot, deadline));

  /* 6. Switch bus to 26 MHz Legacy/DS speed (1-bit, continuous clock) */
  ds_hz = fcfg->max_hz < SDMMC_EMMC_DS_HZ ? fcfg->max_hz : SDMMC_EMMC_DS_HZ;
  OS_TRY(sdmmc_apply_bus(slot, &bcfg, ds_hz, OS_SDMMC_BUS_WIDTH_1B,
                         OS_SDMMC_TIMING_DS, false));
  slot->info.media_kind = OS_BLOCK_MEDIA_EMMC;
  slot->info.optimal_io_sectors = 64u;
  slot->supports_cmd23 = true;

  if (!slot->high_capacity_lba)
    {
      OS_TRY(sdmmc_exec_cmd_r1(slot, SDMMC_CMD_SET_BLOCKLEN, OS_SDMMC_RESP_R1,
                               OS_SDMMC_SECTOR_BYTES, false, deadline));
    }

  /* 7. CMD8: SEND_EXT_CSD (512B) + HS_TIMING + BUS_WIDTH switches */
  if (spec_vers >= 4u)
    {
      uint32_t sec_count;
      uint8_t dev_type;

      sdmmc_cmd_init(&cmd, SDMMC_CMD_SEND_IF_EXT, OS_SDMMC_RESP_R1,
                     OS_SDMMC_CMD_FLAG_DATA_XFER, 0u);
      OS_TRY(sdmmc_ctrl_read(slot, &cmd, OS_SDMMC_SECTOR_BYTES, 9u,
                             SDMMC_CTRL_DATA_TIMEOUT_MS, deadline));

      sec_count = emmc_read_le32(&slot->ctrl_scratch[EMMC_EXT_CSD_SEC_COUNT]);
      if (sec_count > 0u)
        {
          slot->info.sector_count = (uint64_t)sec_count;
        }

      dev_type = slot->ctrl_scratch[EMMC_EXT_CSD_DEVICE_TYPE];
      slot->emmc_supports_trim =
        (slot->ctrl_scratch[EMMC_EXT_CSD_SEC_FEAT] &
         EMMC_SEC_FEAT_GB_CL_EN) != 0u;
      if (slot->emmc_supports_trim)
        {
          slot->info.flags |= OS_BLOCK_FLAG_SUPPORTS_TRIM;
        }

      if (fcfg->max_hz > SDMMC_EMMC_DS_HZ &&
          (dev_type & EMMC_DEV_TYPE_HS_52) != 0u)
        {
          uint32_t hs_hz = fcfg->max_hz < SDMMC_EMMC_HS_HZ
                             ? fcfg->max_hz : SDMMC_EMMC_HS_HZ;

          OS_TRY(emmc_switch_byte(slot, EMMC_EXT_CSD_HS_TIMING, 1u, deadline));
          OS_TRY(sdmmc_apply_bus(slot, &bcfg, hs_hz, bcfg.width,
                                 OS_SDMMC_TIMING_HS, false));
        }

      if (slot->caps.max_bus_width >= OS_SDMMC_BUS_WIDTH_4B)
        {
          os_sdmmc_bus_width w =
            slot->caps.max_bus_width >= OS_SDMMC_BUS_WIDTH_8B
              ? OS_SDMMC_BUS_WIDTH_8B : OS_SDMMC_BUS_WIDTH_4B;

          OS_TRY(emmc_switch_byte(slot, EMMC_EXT_CSD_BUS_WIDTH,
                                  w == OS_SDMMC_BUS_WIDTH_8B ? 2u : 1u,
                                  deadline));
          OS_TRY(sdmmc_apply_bus(slot, &bcfg, bcfg.target_hz, w,
                                 bcfg.timing, false));
        }
    }

  return slot->info.sector_count == 0u ? sdmmc_res(OS_IO_ERROR) : OS_RESULT_OK;
}
