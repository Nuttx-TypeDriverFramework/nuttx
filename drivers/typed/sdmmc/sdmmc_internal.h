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

/* Magic-tagged atomic slot lifecycle state (0 / garbage = uninitialized;
 * RESETTING preserves priv->lock across teardown and re-init).
 */
typedef enum sdmmc_slot_state
{
  SDMMC_SLOT_RESETTING = 0x53444D00u,
  SDMMC_SLOT_PARKED    = 0x53444D01u,
  SDMMC_SLOT_OPENING   = 0x53444D02u,
  SDMMC_SLOT_READY     = 0x53444D03u
} sdmmc_slot_state;

typedef enum sdmmc_xfer_state
{
  SDMMC_XFER_IDLE   = 0u,
  SDMMC_XFER_ACTIVE = 1u,
  SDMMC_XFER_DONE   = 2u
} sdmmc_xfer_state;

typedef enum sdmmc_abort_kind
{
  SDMMC_ABORT_NONE          = 0u,
  SDMMC_ABORT_USER          = 1u,
  SDMMC_ABORT_MEDIA_CHANGED = 2u
} sdmmc_abort_kind;

/* Sticky slot flags protected by priv->lock */
#define SDMMC_FLAG_BUS_ACQUIRED      (UINT8_C(1) << 0)
#define SDMMC_FLAG_CSD_WRITE_PROTECT (UINT8_C(1) << 1)
#define SDMMC_FLAG_CARD_BUSY_PENDING (UINT8_C(1) << 2)
#define SDMMC_FLAG_ERASE_SEQ_PENDING (UINT8_C(1) << 3)
#define SDMMC_FLAG_PENDING_CD_REM    (UINT8_C(1) << 4)
#define SDMMC_FLAG_PENDING_CD_INS    (UINT8_C(1) << 5)

/* Lock order (strict acyclic): g_sdmmc_registry.lock -> priv->lock.
 * state and abort_kind use __atomic_{load,store}_n exclusively.
 */
typedef struct sdmmc_sync_priv
{
  spinlock_t         lock;
  sem_t              xfer_done_sem;
  os_typed_reg_node  reg_node;
  os_typed_drain_ref notify_ref;
  os_result          xfer_status;
  uint32_t           state;      /* sdmmc_slot_state (atomic acq/rel) */
  uint8_t            xfer_state; /* sdmmc_xfer_state */
  uint8_t            abort_kind; /* sdmmc_abort_kind (atomic acq/rel) */
  uint8_t            flags;      /* SDMMC_FLAG_* bitmask */
  bool               cleaning;   /* true during rollback cleanup after unlink */
} sdmmc_sync_priv;

_Static_assert(sizeof(sdmmc_sync_priv) <=
               sizeof(((struct os_sdmmc_slot *)0)->sync_storage),
               "os_sdmmc_slot.sync_storage too small for sdmmc_sync_priv");
_Static_assert(_Alignof(sdmmc_sync_priv) <= _Alignof(uint64_t),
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
  return os_typed_norm_res(res, OS_DOMAIN_STORAGE);
}

static inline uint32_t sdmmc_r1_current_state(uint32_t r1)
{
  return (r1 >> 9u) & 0x0Fu;
}

static inline void sdmmc_cmd_init(os_sdmmc_cmd *cmd, uint8_t index,
                                  os_sdmmc_resp_kind resp_kind,
                                  uint16_t flags, uint32_t arg)
{
  cmd->cmd_index = index;
  cmd->resp_kind = resp_kind;
  cmd->flags = flags;
  cmd->arg = arg;
  cmd->resp[0] = 0u;
  cmd->resp[1] = 0u;
  cmd->resp[2] = 0u;
  cmd->resp[3] = 0u;
}

uint32_t sdmmc_r2_bits(const uint32_t resp[4], uint32_t msb, uint32_t lsb);
void sdmmc_extract_ascii_pnm(const uint32_t resp[4], uint32_t msb,
                             uint32_t char_count, char out_pnm[8]);
void sdmmc_record_csd_write_protect(os_sdmmc_slot *slot,
                                    const uint32_t csd[4]);
os_result sdmmc_parse_csd_v1_sectors(const uint32_t csd[4],
                                     uint64_t *out_sectors);

os_result sdmmc_check_deadline(const os_sdmmc_slot *slot,
                               os_deadline deadline);
os_deadline sdmmc_clamp_deadline_ms(os_deadline outer, uint32_t cap_ms);
void sdmmc_sleep_bounded_us(os_deadline deadline, uint32_t max_us);

os_result sdmmc_decode_r1_error(uint32_t r1, bool check_switch_err);
os_result sdmmc_wait_busy(os_sdmmc_slot *slot, os_deadline deadline);
os_result sdmmc_apply_bus(os_sdmmc_slot *slot, os_sdmmc_bus_config *bcfg,
                          uint32_t target_hz, os_sdmmc_bus_width width,
                          os_sdmmc_timing timing, bool open_drain_cmd);

os_result sdmmc_exec_cmd(os_sdmmc_slot *slot, os_sdmmc_cmd *cmd,
                         os_deadline deadline);
os_result sdmmc_exec_cmd_r1(os_sdmmc_slot *slot, uint8_t index,
                            os_sdmmc_resp_kind resp_kind, uint32_t arg,
                            bool check_switch_err, os_deadline deadline);
os_result sdmmc_send_app_cmd_prefix(os_sdmmc_slot *slot, uint32_t rca,
                                    os_deadline deadline, uint32_t *out_r1);
os_result sdmmc_exec_acmd_r1(os_sdmmc_slot *slot, uint32_t rca,
                             uint8_t index, uint32_t arg,
                             os_deadline deadline);
os_result sdmmc_cmd_go_idle(os_sdmmc_slot *slot, os_deadline deadline);
os_result sdmmc_cmd_select_card(os_sdmmc_slot *slot, os_deadline deadline);

os_result sdmmc_ctrl_read(os_sdmmc_slot *slot, os_sdmmc_cmd *cmd,
                          uint32_t byte_len, uint8_t block_size_log2,
                          uint32_t data_timeout_ms, os_deadline deadline);
os_result sdmmc_wait_card_tran(os_sdmmc_slot *slot, os_deadline deadline,
                               bool check_switch_err);

os_result sdmmc_init_sd(os_sdmmc_slot *slot, os_deadline deadline,
                        bool *out_no_response);
os_result sdmmc_init_mmc(os_sdmmc_slot *slot, os_deadline deadline,
                         bool *out_no_response);

#ifndef __NuttX__
typedef os_block_port *(*os_sdmmc_host_block_reg_fn)(
  const os_device_desc *dev, os_block_backend *hw, os_sdmmc_slot *slot);

void os_sdmmc_host_set_block_reg_hook(os_sdmmc_host_block_reg_fn fn);
#endif

#endif /* __DRIVERS_TYPED_SDMMC_SDMMC_INTERNAL_H */
