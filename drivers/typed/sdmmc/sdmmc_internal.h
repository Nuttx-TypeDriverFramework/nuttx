#ifndef __DRIVERS_TYPED_SDMMC_SDMMC_INTERNAL_H
#define __DRIVERS_TYPED_SDMMC_SDMMC_INTERNAL_H

#include <drivers/typed/core/internal.h>
#include <nuttx/typed/backend/sdmmc.h>

/* Bus speed & timeout constants */
#define SDMMC_IDENT_HZ                 400000u
#define SDMMC_SD_DS_HZ                 25000000u
#define SDMMC_SD_HS_HZ                 50000000u
#define SDMMC_EMMC_DS_HZ               26000000u
#define SDMMC_EMMC_HS_HZ               52000000u

#define SDMMC_IDENT_TIMEOUT_MS         1000u
#define SDMMC_CTRL_DATA_TIMEOUT_MS     250u
#define SDMMC_READ_DATA_TIMEOUT_MS     500u
#define SDMMC_WRITE_DATA_TIMEOUT_MS    1000u
#define SDMMC_RECOVERY_TIMEOUT_MS      50u
#define SDMMC_MAX_BATCH_SECTORS        32768u

/* Standard SD / JEDEC eMMC command indices (SSOT) */
#define SDMMC_CMD_GO_IDLE_STATE        0u
#define SDMMC_CMD_SEND_OP_COND         1u
#define SDMMC_CMD_ALL_SEND_CID         2u
#define SDMMC_CMD_SEND_RELATIVE_ADDR   3u
#define SDMMC_CMD_SWITCH               6u
#define SDMMC_CMD_SELECT_CARD          7u
#define SDMMC_CMD_SEND_IF_EXT          8u
#define SDMMC_CMD_SEND_CSD             9u
#define SDMMC_CMD_STOP_TRANSMISSION    12u
#define SDMMC_CMD_SEND_STATUS          13u
#define SDMMC_CMD_SET_BLOCKLEN         16u
#define SDMMC_CMD_READ_SINGLE_BLOCK    17u
#define SDMMC_CMD_READ_MULTIPLE_BLOCK  18u
#define SDMMC_CMD_SET_BLOCK_COUNT      23u
#define SDMMC_CMD_WRITE_SINGLE_BLOCK   24u
#define SDMMC_CMD_WRITE_MULTIPLE_BLOCK 25u
#define SDMMC_CMD_ERASE_WR_BLK_START   32u
#define SDMMC_CMD_ERASE_WR_BLK_END     33u
#define SDMMC_CMD_ERASE_GROUP_START    35u
#define SDMMC_CMD_ERASE_GROUP_END      36u
#define SDMMC_CMD_ERASE                38u
#define SDMMC_CMD_APP_CMD              55u

/* SD Application-Specific Commands (preceded by CMD55) */
#define SDMMC_ACMD_SET_BUS_WIDTH       6u
#define SDMMC_ACMD_SD_SEND_OP_COND     41u
#define SDMMC_ACMD_SET_CLR_CARD_DETECT 42u
#define SDMMC_ACMD_SEND_SCR            51u

/* Common OCR power-up completion bit (bit 31 in R3 for ACMD41 & CMD1) */
#define SDMMC_OCR_BUSY                 UINT32_C(0x80000000)

/* R1 Card Status bits & masks (SD Part 1 Table 4-42 / JEDEC JESD84-B51) */
#define SDMMC_R1_ADDR_OUT_OF_RANGE     UINT32_C(0x80000000)
#define SDMMC_R1_ADDRESS_MISALIGN      UINT32_C(0x40000000)
#define SDMMC_R1_BLOCK_LEN_ERR         UINT32_C(0x20000000)
#define SDMMC_R1_ERASE_SEQ_ERROR       UINT32_C(0x10000000)
#define SDMMC_R1_WP_VIOLATION          UINT32_C(0x04000000)
#define SDMMC_R1_ILLEGAL_COMMAND       UINT32_C(0x00400000)
#define SDMMC_R1_ERASE_RESET           UINT32_C(0x00002000)
#define SDMMC_R1_READY_FOR_DATA        UINT32_C(0x00000100)
#define SDMMC_R1_SWITCH_ERROR          UINT32_C(0x00000080)
#define SDMMC_R1_APP_CMD               UINT32_C(0x00000020)
#define SDMMC_R1_ERROR_MASK            UINT32_C(0xFDFFE008)

#define SDMMC_R1_STATE_TRAN            4u
#define SDMMC_R1_STATE_PRG             7u

typedef struct sdmmc_sync_priv
{
  spinlock_t      lock;
  sem_t           xfer_done_sem;
  os_sdmmc_slot  *next_slot;
  os_result       xfer_status;
  bool            bus_acquired;
  bool            opening;
  bool            csd_write_protect;
  bool            xfer_active;
  bool            xfer_launching;
  bool            xfer_done_pending;
  bool            media_abort_pending;
  bool            card_busy_pending;
  bool            erase_seq_pending;
} sdmmc_sync_priv;

_Static_assert(sizeof(sdmmc_sync_priv) <=
               sizeof(((struct os_sdmmc_slot *)0)->sync_storage),
               "os_sdmmc_slot.sync_storage too small for sdmmc_sync_priv");
_Static_assert(_Alignof(sdmmc_sync_priv) <= _Alignof(uintptr_t),
               "os_sdmmc_slot.sync_storage alignment mismatch");

static inline sdmmc_sync_priv *sdmmc_slot_priv(os_sdmmc_slot *slot)
{
  return (sdmmc_sync_priv *)(uintptr_t)slot->sync_storage;
}

static inline const os_block_family_config_t *
sdmmc_slot_fcfg(const os_sdmmc_slot *slot)
{
  return (const os_block_family_config_t *)(uintptr_t)slot->dev->family_config;
}

static inline os_result sdmmc_res(uint16_t code)
{
  return os_typed_res(code, OS_DOMAIN_STORAGE, 0u, 0u);
}

static inline os_result sdmmc_res_detail(uint16_t code, uint32_t detail)
{
  return os_typed_res(code, OS_DOMAIN_STORAGE, 0u, detail);
}

static inline os_result sdmmc_norm_res(os_result res)
{
  if (res.code != OS_OK && res.domain == 0u)
    {
      res.domain = OS_DOMAIN_STORAGE;
    }

  return res;
}

static inline uint32_t sdmmc_r1_current_state(uint32_t r1)
{
  return (r1 >> 9u) & 0x0Fu;
}

uint32_t sdmmc_r2_bits(const uint32_t resp[4], uint32_t msb, uint32_t lsb);
void sdmmc_extract_ascii_pnm(const uint32_t resp[4],
                             uint32_t msb,
                             uint32_t char_count,
                             char out_pnm[8]);
bool sdmmc_extract_csd_write_protect(const uint32_t csd[4]);
os_result sdmmc_parse_csd_v1_sectors(const uint32_t csd[4],
                                     uint64_t *out_sectors);

os_result sdmmc_abort_status(const os_sdmmc_slot *slot);
os_result sdmmc_check_deadline(const os_sdmmc_slot *slot, os_deadline deadline);
os_deadline sdmmc_clamp_deadline_ms(os_deadline outer, uint32_t cap_ms);
void sdmmc_sleep_bounded_us(os_deadline deadline, uint32_t max_us);

os_result sdmmc_decode_r1_error(uint32_t r1, bool check_switch_err);

os_result sdmmc_exec_cmd(os_sdmmc_slot *slot,
                         os_sdmmc_cmd *cmd,
                         os_deadline deadline);

os_result sdmmc_send_app_cmd_prefix(os_sdmmc_slot *slot,
                                    uint32_t rca,
                                    os_deadline deadline,
                                    uint32_t *out_r1);

os_result sdmmc_exec_acmd(os_sdmmc_slot *slot,
                          uint32_t rca,
                          os_sdmmc_cmd *acmd,
                          os_deadline deadline);

os_result sdmmc_cmd_go_idle(os_sdmmc_slot *slot, os_deadline deadline);
os_result sdmmc_cmd_select_card(os_sdmmc_slot *slot, os_deadline deadline);
os_result sdmmc_cmd_set_blocklen_512(os_sdmmc_slot *slot, os_deadline deadline);

os_result sdmmc_ctrl_read(os_sdmmc_slot *slot,
                          os_sdmmc_cmd *cmd,
                          uint32_t byte_len,
                          uint8_t block_size_log2,
                          uint32_t data_timeout_ms,
                          os_deadline deadline);

os_result sdmmc_wait_card_tran(os_sdmmc_slot *slot,
                               os_deadline deadline,
                               bool check_switch_err);

os_result sdmmc_init_sd(os_sdmmc_slot *slot,
                        os_deadline deadline,
                        bool *out_no_response);

os_result sdmmc_init_mmc(os_sdmmc_slot *slot,
                         os_deadline deadline,
                         bool *out_no_response);

#endif /* __DRIVERS_TYPED_SDMMC_SDMMC_INTERNAL_H */
