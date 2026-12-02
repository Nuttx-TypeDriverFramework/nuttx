#ifdef __NuttX__
#  include <nuttx/config.h>
#endif

#include <drivers/typed/sdmmc/sdmmc_internal.h>
#include <string.h>

#define EMMC_OCR_SECTOR_MODE_ARG   UINT32_C(0x40FF8080)
#define EMMC_OCR_ACCESS_SHIFT      29u
#define EMMC_OCR_ACCESS_SECTOR     2u
#define EMMC_ASSIGNED_RCA          2u

#define EMMC_EXT_CSD_BUS_WIDTH     183u
#define EMMC_EXT_CSD_HS_TIMING     185u
#define EMMC_EXT_CSD_DEVICE_TYPE   196u
#define EMMC_EXT_CSD_SEC_COUNT     212u
#define EMMC_EXT_CSD_SEC_FEAT      231u

#define EMMC_DEV_TYPE_HS_26        0x01u
#define EMMC_DEV_TYPE_HS_52        0x02u
#define EMMC_SEC_FEAT_GB_CL_EN     0x10u

static inline uint32_t emmc_switch_write_byte_arg(uint8_t index, uint8_t value)
{
  return (UINT32_C(3) << 24u) |
         ((uint32_t)index << 16u) |
         ((uint32_t)value << 8u);
}

static inline uint32_t emmc_read_le32(const uint8_t *p)
{
  return (uint32_t)p[0] |
         ((uint32_t)p[1] << 8u) |
         ((uint32_t)p[2] << 16u) |
         ((uint32_t)p[3] << 24u);
}

os_result sdmmc_init_mmc(os_sdmmc_slot *slot,
                         os_deadline deadline,
                         bool *out_no_response)
{
  const os_block_family_config_t *fcfg = sdmmc_slot_fcfg(slot);
  sdmmc_sync_priv *priv = sdmmc_slot_priv(slot);
  os_sdmmc_bus_config bcfg;
  os_sdmmc_cmd cmd;
  os_deadline ident_dl;
  uint64_t legacy_sectors = 0u;
  uint32_t actual_hz = 0u;
  uint32_t spec_vers;
  uint32_t ds_hz;
  uint8_t dev_type = 0u;
  bool first_cmd1 = true;
  os_result res;

  if (out_no_response != NULL)
    {
      *out_no_response = false;
    }

  /* 1. CMD0 reset + set_bus(open_drain_cmd = true) */
  OS_TRY(sdmmc_cmd_go_idle(slot, deadline));

  memset(&bcfg, 0, sizeof(bcfg));
  bcfg.target_hz = SDMMC_IDENT_HZ;
  bcfg.width = OS_SDMMC_BUS_WIDTH_1B;
  bcfg.timing = OS_SDMMC_TIMING_IDENT;
  bcfg.power_save = false;
  bcfg.open_drain_cmd = true;
  OS_TRY(slot->hc->ops->set_bus(slot->hc, &bcfg, &actual_hz));
  slot->info.bus_hz = actual_hz != 0u ? actual_hz : SDMMC_IDENT_HZ;
  slot->info.bus_width = 1u;

  /* 2. Loop CMD1 (0x40FF8080 Sector Mode, R3) */
  ident_dl = sdmmc_clamp_deadline_ms(deadline, SDMMC_IDENT_TIMEOUT_MS);
  for (;;)
    {
      OS_TRY(sdmmc_check_deadline(slot, ident_dl));

      memset(&cmd, 0, sizeof(cmd));
      cmd.cmd_index = SDMMC_CMD_SEND_OP_COND;
      cmd.resp_kind = OS_SDMMC_RESP_R3;
      cmd.flags = OS_SDMMC_CMD_FLAG_NONE;
      cmd.arg = EMMC_OCR_SECTOR_MODE_ARG;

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
  memset(&cmd, 0, sizeof(cmd));
  cmd.cmd_index = SDMMC_CMD_ALL_SEND_CID;
  cmd.resp_kind = OS_SDMMC_RESP_R2;
  cmd.flags = OS_SDMMC_CMD_FLAG_NONE;
  cmd.arg = 0u;
  OS_TRY(sdmmc_exec_cmd(slot, &cmd, deadline));

  slot->info.manufacturer_id = (uint8_t)sdmmc_r2_bits(cmd.resp, 127u, 120u);
  sdmmc_extract_ascii_pnm(cmd.resp, 103u, 6u, slot->info.product_name);

  /* 4. CMD3: SET_RELATIVE_ADDR (Host assigns RCA = 2u, R1) */
  slot->rca = EMMC_ASSIGNED_RCA;
  memset(&cmd, 0, sizeof(cmd));
  cmd.cmd_index = SDMMC_CMD_SEND_RELATIVE_ADDR;
  cmd.resp_kind = OS_SDMMC_RESP_R1;
  cmd.flags = OS_SDMMC_CMD_FLAG_NONE;
  cmd.arg = slot->rca << 16u;
  OS_TRY(sdmmc_exec_cmd(slot, &cmd, deadline));
  OS_TRY(sdmmc_decode_r1_error(cmd.resp[0], false));

  /* 5. Switch CMD line from Open-Drain to Push-Pull */
  bcfg.open_drain_cmd = false;
  OS_TRY(slot->hc->ops->set_bus(slot->hc, &bcfg, &actual_hz));

  /* 6. CMD9: SEND_CSD (R2) */
  memset(&cmd, 0, sizeof(cmd));
  cmd.cmd_index = SDMMC_CMD_SEND_CSD;
  cmd.resp_kind = OS_SDMMC_RESP_R2;
  cmd.flags = OS_SDMMC_CMD_FLAG_NONE;
  cmd.arg = slot->rca << 16u;
  OS_TRY(sdmmc_exec_cmd(slot, &cmd, deadline));

  spec_vers = sdmmc_r2_bits(cmd.resp, 125u, 122u);
  priv->csd_write_protect = sdmmc_extract_csd_write_protect(cmd.resp);
  if (sdmmc_parse_csd_v1_sectors(cmd.resp, &legacy_sectors).code == OS_OK)
    {
      slot->info.sector_count = legacy_sectors;
    }

  /* 7. CMD7: SELECT_CARD (R1b) + wait_busy */
  OS_TRY(sdmmc_cmd_select_card(slot, deadline));

  /* 8. Switch bus to 26 MHz Legacy/DS speed (1-bit, power_save=true) */
  ds_hz = fcfg->max_hz < SDMMC_EMMC_DS_HZ ? fcfg->max_hz : SDMMC_EMMC_DS_HZ;
  bcfg.target_hz = ds_hz;
  bcfg.width = OS_SDMMC_BUS_WIDTH_1B;
  bcfg.timing = OS_SDMMC_TIMING_DS;
  bcfg.power_save = true;
  bcfg.open_drain_cmd = false;
  OS_TRY(slot->hc->ops->set_bus(slot->hc, &bcfg, &actual_hz));
  slot->info.bus_hz = actual_hz != 0u ? actual_hz : ds_hz;
  slot->info.bus_width = 1u;
  slot->info.media_kind = OS_BLOCK_MEDIA_EMMC;
  slot->info.optimal_io_sectors = 64u;
  slot->supports_cmd23 = true;

  if (!slot->high_capacity_lba)
    {
      OS_TRY(sdmmc_cmd_set_blocklen_512(slot, deadline));
    }

  /* 9. CMD8: SEND_EXT_CSD (512B) + HS_TIMING + BUS_WIDTH switches */
  if (spec_vers >= 4u)
    {
      uint32_t sec_count;

      memset(&cmd, 0, sizeof(cmd));
      cmd.cmd_index = SDMMC_CMD_SEND_IF_EXT;
      cmd.resp_kind = OS_SDMMC_RESP_R1;
      cmd.flags = OS_SDMMC_CMD_FLAG_DATA_XFER;
      cmd.arg = 0u;
      OS_TRY(sdmmc_ctrl_read(slot,
                             &cmd,
                             OS_SDMMC_SECTOR_BYTES,
                             9u,
                             SDMMC_CTRL_DATA_TIMEOUT_MS,
                             deadline));

      sec_count = emmc_read_le32(&slot->ctrl_scratch[EMMC_EXT_CSD_SEC_COUNT]);
      if (sec_count > 0u)
        {
          slot->info.sector_count = (uint64_t)sec_count;
        }

      dev_type = slot->ctrl_scratch[EMMC_EXT_CSD_DEVICE_TYPE];
      slot->emmc_supports_trim =
        (slot->ctrl_scratch[EMMC_EXT_CSD_SEC_FEAT] & EMMC_SEC_FEAT_GB_CL_EN) != 0u;
      if (slot->emmc_supports_trim)
        {
          slot->info.flags |= OS_BLOCK_FLAG_SUPPORTS_TRIM;
        }

      /* 10. Switch to High-Speed: CMD6 write EXT_CSD[185] = 1 + wait_busy + CMD13 */
      if (fcfg->max_hz >= SDMMC_SD_HS_HZ &&
          (dev_type & (EMMC_DEV_TYPE_HS_26 | EMMC_DEV_TYPE_HS_52)) != 0u)
        {
          uint32_t max_card_hz = (dev_type & EMMC_DEV_TYPE_HS_52) != 0u
                                   ? SDMMC_EMMC_HS_HZ
                                   : SDMMC_EMMC_DS_HZ;
          uint32_t hs_hz = fcfg->max_hz < max_card_hz
                             ? fcfg->max_hz
                             : max_card_hz;

          memset(&cmd, 0, sizeof(cmd));
          cmd.cmd_index = SDMMC_CMD_SWITCH;
          cmd.resp_kind = OS_SDMMC_RESP_R1B;
          cmd.flags = OS_SDMMC_CMD_FLAG_NONE;
          cmd.arg = emmc_switch_write_byte_arg(EMMC_EXT_CSD_HS_TIMING, 1u);
          OS_TRY(sdmmc_exec_cmd(slot, &cmd, deadline));
          OS_TRY(sdmmc_decode_r1_error(cmd.resp[0], true));
          OS_TRY(sdmmc_wait_card_tran(slot, deadline, true));

          bcfg.target_hz = hs_hz;
          bcfg.timing = OS_SDMMC_TIMING_HS;
          OS_TRY(slot->hc->ops->set_bus(slot->hc, &bcfg, &actual_hz));
          slot->info.bus_hz = actual_hz != 0u ? actual_hz : hs_hz;
        }

      /* 11. Switch Bus Width: CMD6 write EXT_CSD[183] (8B->2 / 4B->1) */
      if (slot->caps.max_bus_width >= OS_SDMMC_BUS_WIDTH_4B)
        {
          os_sdmmc_bus_width target_width =
            (slot->caps.max_bus_width >= OS_SDMMC_BUS_WIDTH_8B)
              ? OS_SDMMC_BUS_WIDTH_8B
              : OS_SDMMC_BUS_WIDTH_4B;
          uint8_t bw_val = (target_width == OS_SDMMC_BUS_WIDTH_8B) ? 2u : 1u;

          memset(&cmd, 0, sizeof(cmd));
          cmd.cmd_index = SDMMC_CMD_SWITCH;
          cmd.resp_kind = OS_SDMMC_RESP_R1B;
          cmd.flags = OS_SDMMC_CMD_FLAG_NONE;
          cmd.arg = emmc_switch_write_byte_arg(EMMC_EXT_CSD_BUS_WIDTH, bw_val);
          OS_TRY(sdmmc_exec_cmd(slot, &cmd, deadline));
          OS_TRY(sdmmc_decode_r1_error(cmd.resp[0], true));
          OS_TRY(sdmmc_wait_card_tran(slot, deadline, true));

          bcfg.width = target_width;
          OS_TRY(slot->hc->ops->set_bus(slot->hc, &bcfg, &actual_hz));
          slot->info.bus_hz = actual_hz != 0u ? actual_hz : bcfg.target_hz;
          slot->info.bus_width = (uint8_t)target_width;
        }
    }

  if (slot->info.sector_count == 0u)
    {
      return sdmmc_res(OS_IO_ERROR);
    }

  return OS_RESULT_OK;
}
