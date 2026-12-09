#ifdef __NuttX__
#  include <nuttx/config.h>
#endif

#include "sdmmc_internal.h"

#define SD_CMD8_CHECK_ARG      UINT32_C(0x000001AA)
#define SD_CMD8_CHECK_MASK     UINT32_C(0x00000FFF)
#define SD_OCR_VDD_27_36       UINT32_C(0x00FF8000)
#define SD_OCR_XPC             UINT32_C(0x10000000)
#define SD_OCR_HCS             UINT32_C(0x40000000)
#define SD_OCR_CCS             UINT32_C(0x40000000)
#define SD_R6_ERROR_MASK       UINT32_C(0x0000E000)
#define SD_CMD6_CHECK_HS       UINT32_C(0x00FFFFF1)
#define SD_CMD6_SWITCH_HS      UINT32_C(0x80FFFFF1)
#define SD_SDHC_MAX_SECTORS    UINT64_C(67108864) /* 32 GB in 512B sectors */

static os_result sd_parse_csd(os_sdmmc_slot *slot, const uint32_t csd[4],
                              bool ccs)
{
  uint32_t csd_structure = sdmmc_r2_bits(csd, 127u, 126u);

  sdmmc_record_csd_write_protect(slot, csd);

  if (csd_structure == 0u)
    {
      uint32_t erase_blk_en = sdmmc_r2_bits(csd, 46u, 46u);
      uint32_t sector_size = sdmmc_r2_bits(csd, 45u, 39u) + 1u;

      OS_TRY(sdmmc_parse_csd_v1_sectors(csd, &slot->info.sector_count));
      slot->high_capacity_lba = false;
      slot->info.media_kind = OS_BLOCK_MEDIA_SDSC;
      slot->info.optimal_io_sectors =
        sector_size > 128u ? 128u : (sector_size >= 8u ? sector_size : 8u);
      if (erase_blk_en != 0u)
        {
          slot->info.flags |= OS_BLOCK_FLAG_SUPPORTS_TRIM;
        }
      return OS_RESULT_OK;
    }

  if (csd_structure == 1u)
    {
      uint64_t sectors =
        ((uint64_t)sdmmc_r2_bits(csd, 69u, 48u) + UINT64_C(1)) *
        UINT64_C(1024);

      if (sectors == 0u)
        {
          return sdmmc_res(OS_IO_ERROR);
        }
      slot->info.sector_count = sectors;
      slot->high_capacity_lba = ccs;
      slot->info.media_kind = sectors > SD_SDHC_MAX_SECTORS
                                ? OS_BLOCK_MEDIA_SDXC : OS_BLOCK_MEDIA_SDHC;
      slot->info.optimal_io_sectors = 64u;
      slot->info.flags |= OS_BLOCK_FLAG_SUPPORTS_TRIM;
      return OS_RESULT_OK;
    }

  return sdmmc_res(OS_UNSUPPORTED);
}

static os_result sd_cmd6_hs(os_sdmmc_slot *slot, uint32_t arg,
                            os_deadline deadline, os_sdmmc_cmd *cmd)
{
  sdmmc_cmd_init(cmd, SDMMC_CMD_SWITCH, OS_SDMMC_RESP_R1,
                 OS_SDMMC_CMD_FLAG_DATA_XFER, arg);
  return sdmmc_ctrl_read(slot, cmd, 64u, 6u,
                         SDMMC_CTRL_DATA_TIMEOUT_MS, deadline);
}

static os_result sd_no_media(bool *out_no_response)
{
  if (out_no_response != NULL)
    {
      *out_no_response = true;
    }
  return sdmmc_res(OS_NO_MEDIA);
}

os_result sdmmc_init_sd(os_sdmmc_slot *slot, os_deadline deadline,
                        bool *out_no_response)
{
  const os_block_family_config_t *fcfg = sdmmc_slot_fcfg(slot);
  os_sdmmc_bus_config bcfg;
  os_sdmmc_cmd cmd;
  os_deadline ident_dl;
  uint32_t acmd41_arg;
  uint32_t ds_hz;
  uint32_t attempt;
  uint8_t sd_spec;
  bool sd_v2 = false;
  bool ccs = false;
  bool card_4bit;
  bool first_acmd41 = true;
  os_result res;

  if (out_no_response != NULL)
    {
      *out_no_response = false;
    }

  /* 1. CMD0 + CMD8 (0x1AA, R7); degrade cleanly if SD v1.x times out */
  OS_TRY(sdmmc_cmd_go_idle(slot, deadline));
  sdmmc_cmd_init(&cmd, SDMMC_CMD_SEND_IF_EXT, OS_SDMMC_RESP_R7,
                 OS_SDMMC_CMD_FLAG_NONE, SD_CMD8_CHECK_ARG);
  res = sdmmc_exec_cmd(slot, &cmd, deadline);
  if (res.code == OS_OK)
    {
      if ((cmd.resp[0] & 0xFFu) != 0xAAu)
        {
          return sdmmc_res_detail(OS_IO_ERROR, cmd.resp[0]);
        }
      if ((cmd.resp[0] & SD_CMD8_CHECK_MASK) != SD_CMD8_CHECK_ARG)
        {
          return sdmmc_res_detail(OS_UNSUPPORTED, cmd.resp[0]);
        }
      sd_v2 = true;
    }
  else if (res.code == OS_TIMEOUT)
    {
      /* [EXP-10] Re-issue CMD0 to clear latched ILLEGAL_COMMAND on SD v1.x */
      OS_TRY(sdmmc_cmd_go_idle(slot, deadline));
    }
  else
    {
      return res;
    }

  /* 2. Loop CMD55 + ACMD41 (R3); S18R stays 0 (1.8V rejected at slot_init) */
  acmd41_arg = SD_OCR_VDD_27_36 | (sd_v2 ? (SD_OCR_HCS | SD_OCR_XPC) : 0u);
  ident_dl = sdmmc_clamp_deadline_ms(deadline, SDMMC_IDENT_TIMEOUT_MS);
  for (;;)
    {
      uint32_t cmd55_r1 = 0u;

      OS_TRY(sdmmc_check_deadline(slot, ident_dl));
      res = sdmmc_send_app_cmd_prefix(slot, 0u, ident_dl, &cmd55_r1);
      if (res.code != OS_OK)
        {
          if ((cmd55_r1 & SDMMC_R1_ILLEGAL_COMMAND) != 0u ||
              (first_acmd41 && res.code == OS_TIMEOUT))
            {
              return sd_no_media(out_no_response);
            }
          return res;
        }

      sdmmc_cmd_init(&cmd, SDMMC_ACMD_SD_SEND_OP_COND, OS_SDMMC_RESP_R3,
                     OS_SDMMC_CMD_FLAG_NONE, acmd41_arg);
      res = sdmmc_exec_cmd(slot, &cmd, ident_dl);
      if (res.code != OS_OK)
        {
          return (first_acmd41 && res.code == OS_TIMEOUT)
                   ? sd_no_media(out_no_response) : res;
        }

      first_acmd41 = false;
      if ((cmd.resp[0] & SDMMC_OCR_BUSY) != 0u)
        {
          ccs = sd_v2 && ((cmd.resp[0] & SD_OCR_CCS) != 0u);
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
  sdmmc_extract_ascii_pnm(cmd.resp, 103u, 5u, slot->info.product_name);

  /* 4. CMD3: SEND_RELATIVE_ADDR (R6) — retry once if RCA == 0 */
  slot->rca = 0u;
  for (attempt = 0u; attempt < 2u && slot->rca == 0u; attempt++)
    {
      sdmmc_cmd_init(&cmd, SDMMC_CMD_SEND_RELATIVE_ADDR, OS_SDMMC_RESP_R6,
                     OS_SDMMC_CMD_FLAG_NONE, 0u);
      OS_TRY(sdmmc_exec_cmd(slot, &cmd, deadline));
      if ((cmd.resp[0] & SD_R6_ERROR_MASK) != 0u)
        {
          return sdmmc_res_detail(OS_IO_ERROR, cmd.resp[0]);
        }
      slot->rca = (cmd.resp[0] >> 16u) & 0xFFFFu;
    }
  if (slot->rca == 0u)
    {
      return sdmmc_res(OS_IO_ERROR);
    }

  /* 5. CMD9 (CSD) + CMD7 (select) + 25 MHz DS + CMD16 (512B block len) */
  sdmmc_cmd_init(&cmd, SDMMC_CMD_SEND_CSD, OS_SDMMC_RESP_R2,
                 OS_SDMMC_CMD_FLAG_NONE, slot->rca << 16u);
  OS_TRY(sdmmc_exec_cmd(slot, &cmd, deadline));
  OS_TRY(sd_parse_csd(slot, cmd.resp, ccs));
  OS_TRY(sdmmc_cmd_select_card(slot, deadline));

  ds_hz = fcfg->max_hz < SDMMC_SD_DS_HZ ? fcfg->max_hz : SDMMC_SD_DS_HZ;
  OS_TRY(sdmmc_apply_bus(slot, &bcfg, ds_hz, OS_SDMMC_BUS_WIDTH_1B,
                         OS_SDMMC_TIMING_DS, false));
  OS_TRY(sdmmc_exec_cmd_r1(slot, SDMMC_CMD_SET_BLOCKLEN, OS_SDMMC_RESP_R1,
                           OS_SDMMC_SECTOR_BYTES, false, deadline));

  /* 6. ACMD51: SEND_SCR (8B data RX) */
  OS_TRY(sdmmc_send_app_cmd_prefix(slot, slot->rca, deadline, NULL));
  sdmmc_cmd_init(&cmd, SDMMC_ACMD_SEND_SCR, OS_SDMMC_RESP_R1,
                 OS_SDMMC_CMD_FLAG_DATA_XFER, 0u);
  OS_TRY(sdmmc_ctrl_read(slot, &cmd, 8u, 3u,
                         SDMMC_CTRL_DATA_TIMEOUT_MS, deadline));

  sd_spec = slot->ctrl_scratch[0] & 0x0Fu;
  card_4bit = (slot->ctrl_scratch[1] & 0x04u) != 0u;
  slot->supports_cmd23 = (slot->ctrl_scratch[3] & 0x02u) != 0u;

  /* 7. Wide-bus 4-bit switch: ACMD42(0) + ACMD6(2) + set_bus(4B) */
  if (slot->caps.max_bus_width >= OS_SDMMC_BUS_WIDTH_4B && card_4bit)
    {
      OS_TRY(sdmmc_exec_acmd_r1(slot, slot->rca,
                                SDMMC_ACMD_SET_CLR_CARD_DETECT, 0u, deadline));
      OS_TRY(sdmmc_exec_acmd_r1(slot, slot->rca,
                                SDMMC_ACMD_SET_BUS_WIDTH, 2u, deadline));
      OS_TRY(sdmmc_apply_bus(slot, &bcfg, bcfg.target_hz,
                             OS_SDMMC_BUS_WIDTH_4B, bcfg.timing, false));
    }

  /* 8. High-Speed switch (> 25 MHz): CMD6 Mode 0 Check + Mode 1 Switch */
  if (fcfg->max_hz > SDMMC_SD_DS_HZ && sd_spec >= 1u)
    {
      res = sd_cmd6_hs(slot, SD_CMD6_CHECK_HS, deadline, &cmd);
      if (res.code == OS_OK &&
          (slot->ctrl_scratch[0] != 0u || slot->ctrl_scratch[1] != 0u) &&
          (slot->ctrl_scratch[13] & 0x02u) != 0u &&
          (slot->ctrl_scratch[16] & 0x0Fu) == 0x01u)
        {
          uint32_t hs_hz = fcfg->max_hz < SDMMC_SD_HS_HZ
                             ? fcfg->max_hz : SDMMC_SD_HS_HZ;

          OS_TRY(sd_cmd6_hs(slot, SD_CMD6_SWITCH_HS, deadline, &cmd));
          if ((slot->ctrl_scratch[0] == 0u && slot->ctrl_scratch[1] == 0u) ||
              (slot->ctrl_scratch[16] & 0x0Fu) != 0x01u)
            {
              return sdmmc_res(OS_IO_ERROR);
            }
          OS_TRY(sdmmc_wait_busy(slot, deadline));

          /* [EXP-02] SD Spec §4.3.10.4: >= 8 continuous clocks post-CMD6. */
          OS_TRY(sdmmc_check_deadline(slot, deadline));
          sdmmc_sleep_bounded_us(deadline, 5u);
          OS_TRY(sdmmc_check_deadline(slot, deadline));
          OS_TRY(sdmmc_apply_bus(slot, &bcfg, hs_hz, bcfg.width,
                                 OS_SDMMC_TIMING_HS, false));
        }
      else if (res.code != OS_OK &&
               (cmd.resp[0] & SDMMC_R1_ILLEGAL_COMMAND) == 0u)
        {
          return res;
        }
    }

  return OS_RESULT_OK;
}
