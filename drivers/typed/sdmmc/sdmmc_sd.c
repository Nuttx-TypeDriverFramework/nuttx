#ifdef __NuttX__
#  include <nuttx/config.h>
#endif

#include <drivers/typed/sdmmc/sdmmc_internal.h>
#include <string.h>

#define SD_CMD8_CHECK_ARG      UINT32_C(0x000001AA)
#define SD_CMD8_CHECK_MASK     UINT32_C(0x00000FFF)

#define SD_OCR_VDD_27_36       UINT32_C(0x00FF8000)
#define SD_OCR_S18R            UINT32_C(0x01000000)
#define SD_OCR_XPC             UINT32_C(0x10000000)
#define SD_OCR_HCS             UINT32_C(0x40000000)
#define SD_OCR_CCS             UINT32_C(0x40000000)

#define SD_R6_ERROR_MASK       UINT32_C(0x0000E000)

#define SD_CMD6_CHECK_HS       UINT32_C(0x00FFFFF1)
#define SD_CMD6_SWITCH_HS      UINT32_C(0x80FFFFF1)

/* SDHC capacity boundary: 32 GB = 67,108,864 * 512B sectors */
#define SD_SDHC_MAX_SECTORS    UINT64_C(67108864)

static os_result sd_parse_csd(os_sdmmc_slot *slot,
                              const uint32_t csd[4],
                              bool ccs)
{
  sdmmc_sync_priv *priv = sdmmc_slot_priv(slot);
  uint32_t csd_structure = sdmmc_r2_bits(csd, 127u, 126u);

  priv->csd_write_protect = sdmmc_extract_csd_write_protect(csd);

  if (csd_structure == 0u)
    {
      /* CSD Version 1.0 (SDSC <= 2 GB, byte-addressed) */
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
      /* CSD Version 2.0 (SDHC 2..32 GB / SDXC 32 GB..2 TB, sector-addressed) */
      uint32_t c_size = sdmmc_r2_bits(csd, 69u, 48u);
      uint64_t sectors = ((uint64_t)c_size + UINT64_C(1)) * UINT64_C(1024);

      if (sectors == 0u)
        {
          return sdmmc_res(OS_IO_ERROR);
        }

      slot->info.sector_count = sectors;
      slot->high_capacity_lba = ccs;
      slot->info.media_kind = (sectors > SD_SDHC_MAX_SECTORS)
                                ? OS_BLOCK_MEDIA_SDXC
                                : OS_BLOCK_MEDIA_SDHC;
      slot->info.optimal_io_sectors = 64u;
      slot->info.flags |= OS_BLOCK_FLAG_SUPPORTS_TRIM;
      return OS_RESULT_OK;
    }

  return sdmmc_res(OS_UNSUPPORTED);
}

os_result sdmmc_init_sd(os_sdmmc_slot *slot,
                        os_deadline deadline,
                        bool *out_no_response)
{
  const os_block_family_config_t *fcfg = sdmmc_slot_fcfg(slot);
  os_sdmmc_bus_config bcfg;
  os_sdmmc_cmd cmd;
  os_deadline ident_dl;
  uint32_t acmd41_arg;
  uint32_t actual_hz = 0u;
  uint32_t ds_hz;
  uint8_t sd_spec = 0u;
  bool sd_v2 = false;
  bool ccs = false;
  bool card_4bit = false;
  bool first_acmd41 = true;
  os_result res;

  if (out_no_response != NULL)
    {
      *out_no_response = false;
    }

  /* 1. CMD0: GO_IDLE_STATE */
  OS_TRY(sdmmc_cmd_go_idle(slot, deadline));

  /* 2. CMD8: SEND_IF_COND (0x1AA, R7) — degrade cleanly if SD v1.x times out */
  memset(&cmd, 0, sizeof(cmd));
  cmd.cmd_index = SDMMC_CMD_SEND_IF_EXT;
  cmd.resp_kind = OS_SDMMC_RESP_R7;
  cmd.flags = OS_SDMMC_CMD_FLAG_NONE;
  cmd.arg = SD_CMD8_CHECK_ARG;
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
      /* [EXP-10] Real SD v1.x silicon sets latched ILLEGAL_COMMAND on CMD8;
       * re-issue CMD0 so the subsequent CMD55 sees clean R1 without bit 22.
       */
      OS_TRY(sdmmc_cmd_go_idle(slot, deadline));
      sd_v2 = false;
    }
  else
    {
      return res;
    }

  /* 3. Loop CMD55 + ACMD41 (R3): HCS=1 for SD v2+, force S18R=0 without 1.8V */
  acmd41_arg = SD_OCR_VDD_27_36;
  if (sd_v2)
    {
      acmd41_arg |= SD_OCR_HCS | SD_OCR_XPC;
    }
  if (!slot->caps.supports_1v8_signaling)
    {
      acmd41_arg &= ~SD_OCR_S18R;
    }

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
              if (out_no_response != NULL)
                {
                  *out_no_response = true;
                }
              return sdmmc_res(OS_NO_MEDIA);
            }
          return res;
        }

      memset(&cmd, 0, sizeof(cmd));
      cmd.cmd_index = SDMMC_ACMD_SD_SEND_OP_COND;
      cmd.resp_kind = OS_SDMMC_RESP_R3;
      cmd.flags = OS_SDMMC_CMD_FLAG_NONE;
      cmd.arg = acmd41_arg;

      res = sdmmc_exec_cmd(slot, &cmd, ident_dl);
      if (res.code != OS_OK)
        {
          if (first_acmd41 && res.code == OS_TIMEOUT)
            {
              if (out_no_response != NULL)
                {
                  *out_no_response = true;
                }
              return sdmmc_res(OS_NO_MEDIA);
            }
          return res;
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

  /* 4. CMD2: ALL_SEND_CID (R2) */
  memset(&cmd, 0, sizeof(cmd));
  cmd.cmd_index = SDMMC_CMD_ALL_SEND_CID;
  cmd.resp_kind = OS_SDMMC_RESP_R2;
  cmd.flags = OS_SDMMC_CMD_FLAG_NONE;
  cmd.arg = 0u;
  OS_TRY(sdmmc_exec_cmd(slot, &cmd, deadline));

  slot->info.manufacturer_id = (uint8_t)sdmmc_r2_bits(cmd.resp, 127u, 120u);
  sdmmc_extract_ascii_pnm(cmd.resp, 103u, 5u, slot->info.product_name);

  /* 5. CMD3: SEND_RELATIVE_ADDR (R6) */
  memset(&cmd, 0, sizeof(cmd));
  cmd.cmd_index = SDMMC_CMD_SEND_RELATIVE_ADDR;
  cmd.resp_kind = OS_SDMMC_RESP_R6;
  cmd.flags = OS_SDMMC_CMD_FLAG_NONE;
  cmd.arg = 0u;
  OS_TRY(sdmmc_exec_cmd(slot, &cmd, deadline));
  if ((cmd.resp[0] & SD_R6_ERROR_MASK) != 0u)
    {
      return sdmmc_res_detail(OS_IO_ERROR, cmd.resp[0]);
    }
  slot->rca = (cmd.resp[0] >> 16u) & 0xFFFFu;
  if (slot->rca == 0u)
    {
      OS_TRY(sdmmc_exec_cmd(slot, &cmd, deadline));
      if ((cmd.resp[0] & SD_R6_ERROR_MASK) != 0u)
        {
          return sdmmc_res_detail(OS_IO_ERROR, cmd.resp[0]);
        }
      slot->rca = (cmd.resp[0] >> 16u) & 0xFFFFu;
      if (slot->rca == 0u)
        {
          return sdmmc_res(OS_IO_ERROR);
        }
    }

  /* 6. CMD9: SEND_CSD (R2) */
  memset(&cmd, 0, sizeof(cmd));
  cmd.cmd_index = SDMMC_CMD_SEND_CSD;
  cmd.resp_kind = OS_SDMMC_RESP_R2;
  cmd.flags = OS_SDMMC_CMD_FLAG_NONE;
  cmd.arg = slot->rca << 16u;
  OS_TRY(sdmmc_exec_cmd(slot, &cmd, deadline));
  OS_TRY(sd_parse_csd(slot, cmd.resp, ccs));

  /* 7. CMD7: SELECT_CARD (R1b) + wait_busy */
  OS_TRY(sdmmc_cmd_select_card(slot, deadline));

  /* 8. Switch bus to 25 MHz Default Speed (1-bit, power_save=false so
   *    SDMMC_CK runs continuously for post-CMD6 8-clock & DAT0 busy release;
   *    idle power gating is handled by release_bus_hw on session close).
   */
  ds_hz = fcfg->max_hz < SDMMC_SD_DS_HZ ? fcfg->max_hz : SDMMC_SD_DS_HZ;
  memset(&bcfg, 0, sizeof(bcfg));
  bcfg.target_hz = ds_hz;
  bcfg.width = OS_SDMMC_BUS_WIDTH_1B;
  bcfg.timing = OS_SDMMC_TIMING_DS;
  bcfg.power_save = false;
  bcfg.open_drain_cmd = false;
  OS_TRY(slot->hc->ops->set_bus(slot->hc, &bcfg, &actual_hz));
  slot->info.bus_hz = actual_hz != 0u ? actual_hz : ds_hz;
  slot->info.bus_width = 1u;

  /* 9. CMD16: SET_BLOCKLEN (512B, ensures 512B framing on SDSC) */
  OS_TRY(sdmmc_cmd_set_blocklen_512(slot, deadline));

  /* 10. ACMD51: SEND_SCR (8B data RX) */
  OS_TRY(sdmmc_send_app_cmd_prefix(slot, slot->rca, deadline, NULL));

  memset(&cmd, 0, sizeof(cmd));
  cmd.cmd_index = SDMMC_ACMD_SEND_SCR;
  cmd.resp_kind = OS_SDMMC_RESP_R1;
  cmd.flags = OS_SDMMC_CMD_FLAG_DATA_XFER;
  cmd.arg = 0u;
  OS_TRY(sdmmc_ctrl_read(slot,
                         &cmd,
                         8u,
                         3u,
                         SDMMC_CTRL_DATA_TIMEOUT_MS,
                         deadline));

  sd_spec = slot->ctrl_scratch[0] & 0x0Fu;
  card_4bit = (slot->ctrl_scratch[1] & 0x04u) != 0u;
  slot->supports_cmd23 = (slot->ctrl_scratch[3] & 0x02u) != 0u;

  /* 11. Wide-bus 4-bit switch: ACMD42(0) + ACMD6(2) + set_bus(4B) */
  if (slot->caps.max_bus_width >= OS_SDMMC_BUS_WIDTH_4B && card_4bit)
    {
      memset(&cmd, 0, sizeof(cmd));
      cmd.cmd_index = SDMMC_ACMD_SET_CLR_CARD_DETECT;
      cmd.resp_kind = OS_SDMMC_RESP_R1;
      cmd.flags = OS_SDMMC_CMD_FLAG_NONE;
      cmd.arg = 0u;
      OS_TRY(sdmmc_exec_acmd(slot, slot->rca, &cmd, deadline));
      OS_TRY(sdmmc_decode_r1_error(cmd.resp[0], false));

      memset(&cmd, 0, sizeof(cmd));
      cmd.cmd_index = SDMMC_ACMD_SET_BUS_WIDTH;
      cmd.resp_kind = OS_SDMMC_RESP_R1;
      cmd.flags = OS_SDMMC_CMD_FLAG_NONE;
      cmd.arg = 2u;
      OS_TRY(sdmmc_exec_acmd(slot, slot->rca, &cmd, deadline));
      OS_TRY(sdmmc_decode_r1_error(cmd.resp[0], false));

      bcfg.width = OS_SDMMC_BUS_WIDTH_4B;
      OS_TRY(slot->hc->ops->set_bus(slot->hc, &bcfg, &actual_hz));
      slot->info.bus_hz = actual_hz != 0u ? actual_hz : bcfg.target_hz;
      slot->info.bus_width = 4u;
    }

  /* 12. High-Speed switch (> 25 MHz): CMD6 Mode 0 Check + Mode 1 Switch (64B) */
  if (fcfg->max_hz > SDMMC_SD_DS_HZ && sd_spec >= 1u)
    {
      memset(&cmd, 0, sizeof(cmd));
      cmd.cmd_index = SDMMC_CMD_SWITCH;
      cmd.resp_kind = OS_SDMMC_RESP_R1;
      cmd.flags = OS_SDMMC_CMD_FLAG_DATA_XFER;
      cmd.arg = SD_CMD6_CHECK_HS;
      res = sdmmc_ctrl_read(slot,
                            &cmd,
                            64u,
                            6u,
                            SDMMC_CTRL_DATA_TIMEOUT_MS,
                            deadline);
      if (res.code == OS_OK &&
          (slot->ctrl_scratch[0] != 0u || slot->ctrl_scratch[1] != 0u) &&
          (slot->ctrl_scratch[13] & 0x02u) != 0u &&
          (slot->ctrl_scratch[16] & 0x0Fu) == 0x01u)
        {
          uint32_t hs_hz = fcfg->max_hz < SDMMC_SD_HS_HZ
                             ? fcfg->max_hz
                             : SDMMC_SD_HS_HZ;

          memset(&cmd, 0, sizeof(cmd));
          cmd.cmd_index = SDMMC_CMD_SWITCH;
          cmd.resp_kind = OS_SDMMC_RESP_R1;
          cmd.flags = OS_SDMMC_CMD_FLAG_DATA_XFER;
          cmd.arg = SD_CMD6_SWITCH_HS;
          OS_TRY(sdmmc_ctrl_read(slot,
                                 &cmd,
                                 64u,
                                 6u,
                                 SDMMC_CTRL_DATA_TIMEOUT_MS,
                                 deadline));
          if ((slot->ctrl_scratch[0] == 0u && slot->ctrl_scratch[1] == 0u) ||
              (slot->ctrl_scratch[16] & 0x0Fu) != 0x01u)
            {
              return sdmmc_res(OS_IO_ERROR);
            }

          res = slot->hc->ops->wait_busy(slot->hc,
                                         deadline,
                                         &slot->abort_requested);
          if (res.code != OS_OK)
            {
              return slot->abort_requested
                       ? sdmmc_abort_status(slot)
                       : sdmmc_norm_res(res);
            }

          /* [EXP-02] SD Physical Spec §4.3.10.4 requires >= 8 continuous clocks
           * (320 ns at 25 MHz) after the CMD6 status block / busy end before
           * switching host clock frequency. With power_save=false, sleeping
           * >= 5 us guarantees >= 125 clocks at 25 MHz on fast Cortex-M7 cores.
           */
          OS_TRY(sdmmc_check_deadline(slot, deadline));
          sdmmc_sleep_bounded_us(deadline, 5u);
          OS_TRY(sdmmc_check_deadline(slot, deadline));

          bcfg.target_hz = hs_hz;
          bcfg.timing = OS_SDMMC_TIMING_HS;
          OS_TRY(slot->hc->ops->set_bus(slot->hc, &bcfg, &actual_hz));
          slot->info.bus_hz = actual_hz != 0u ? actual_hz : hs_hz;
        }
      else if (res.code != OS_OK &&
               (cmd.resp[0] & SDMMC_R1_ILLEGAL_COMMAND) == 0u)
        {
          return res;
        }
    }

  return OS_RESULT_OK;
}
