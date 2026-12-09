#ifndef __INCLUDE_NUTTX_TYPED_CAN_H
#define __INCLUDE_NUTTX_TYPED_CAN_H

#include <nuttx/typed/types.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

struct os_device_desc;

#define OS_CAN_MAX_DATA_LEN     64u
#define OS_CAN_CLASSIC_MAX_LEN   8u
#define OS_CAN_STD_ID_MAX       UINT32_C(0x7FF)
#define OS_CAN_EXT_ID_MAX       UINT32_C(0x1FFFFFFF)
#define OS_CAN_FILTER_IDX_NONE  UINT8_C(0xFF)

typedef struct os_can
{
  uint32_t v;
} os_can;

_Static_assert(sizeof(os_can) == 4u, "os_can handle must be 4 bytes");
#define OS_CAN_INVALID ((os_can){ 0u })

typedef struct os_can_alias
{
  const char *name;
  bool        optional;
} os_can_alias;

typedef enum os_can_frame_flags
{
  OS_CAN_FRAME_NONE = 0u,
  OS_CAN_FRAME_EXT  = 1u << 0, /* 29-bit extended ID */
  OS_CAN_FRAME_RTR  = 1u << 1, /* Remote frame (Classic CAN only) */
  OS_CAN_FRAME_FD   = 1u << 2, /* CAN-FD frame */
  OS_CAN_FRAME_BRS  = 1u << 3, /* CAN-FD bit-rate switch (requires FD) */
  OS_CAN_FRAME_ESI  = 1u << 4  /* Error state indicator */
} os_can_frame_flags;

typedef struct os_can_frame
{
  uint64_t timestamp_ns;
  uint32_t id;
  uint32_t flags;        /* os_can_frame_flags */
  uint16_t hw_timestamp;
  uint8_t  len;          /* Classic 0..8; FD {0..8,12,16,20,24,32,48,64} */
  uint8_t  filter_idx;   /* Matched HW filter index, or 0xFF if global */
  _Alignas(4) uint8_t data[OS_CAN_MAX_DATA_LEN];
  uint8_t  reserved[4];
} os_can_frame;

_Static_assert(sizeof(os_can_frame) == 88u, "os_can_frame layout mismatch");

static inline uint8_t os_can_dlc_to_len(uint8_t dlc, bool is_fd)
{
  static const uint8_t k_fd_dlc_len[16] =
  {
    0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 12u, 16u, 20u, 24u, 32u, 48u, 64u
  };

  if (!is_fd)
    {
      return (dlc > OS_CAN_CLASSIC_MAX_LEN) ? OS_CAN_CLASSIC_MAX_LEN : dlc;
    }

  return (dlc <= 15u) ? k_fd_dlc_len[dlc] : OS_CAN_MAX_DATA_LEN;
}

static inline bool os_can_len_to_dlc(uint8_t len, bool is_fd, uint8_t *out_dlc)
{
  if (out_dlc == NULL)
    {
      return false;
    }

  if (len <= OS_CAN_CLASSIC_MAX_LEN)
    {
      *out_dlc = len;
      return true;
    }

  if (!is_fd)
    {
      return false;
    }

  switch (len)
    {
      case 12u: *out_dlc = 9u;  return true;
      case 16u: *out_dlc = 10u; return true;
      case 20u: *out_dlc = 11u; return true;
      case 24u: *out_dlc = 12u; return true;
      case 32u: *out_dlc = 13u; return true;
      case 48u: *out_dlc = 14u; return true;
      case 64u: *out_dlc = 15u; return true;
      default:  return false;
    }
}

typedef enum os_can_mode
{
  OS_CAN_MODE_NORMAL            = 0u,
  OS_CAN_MODE_LISTEN_ONLY       = 1u,
  OS_CAN_MODE_INTERNAL_LOOPBACK = 2u,
  OS_CAN_MODE_EXTERNAL_LOOPBACK = 3u
} os_can_mode;

typedef enum os_can_id_type
{
  OS_CAN_ID_STD = 0u,
  OS_CAN_ID_EXT = 1u
} os_can_id_type;

typedef enum os_can_filter_kind
{
  OS_CAN_FILTER_MASK  = 0u,
  OS_CAN_FILTER_RANGE = 1u,
  OS_CAN_FILTER_DUAL  = 2u
} os_can_filter_kind;

typedef enum os_can_filter_action
{
  OS_CAN_FILTER_ACCEPT = 0u,
  OS_CAN_FILTER_REJECT = 1u
} os_can_filter_action;

typedef struct os_can_filter
{
  os_can_id_type       id_type;
  os_can_filter_kind   kind;
  os_can_filter_action action;
  uint32_t             id1;
  uint32_t             id2;
} os_can_filter;

typedef enum os_can_non_match_policy
{
  OS_CAN_NON_MATCH_REJECT = 0u,
  OS_CAN_NON_MATCH_ACCEPT = 1u
} os_can_non_match_policy;

typedef struct os_can_global_filter
{
  os_can_non_match_policy non_matching_std;
  os_can_non_match_policy non_matching_ext;
  bool                    reject_remote_std;
  bool                    reject_remote_ext;
} os_can_global_filter;

typedef enum os_can_bus_state
{
  OS_CAN_STATE_STOPPED       = 0u,
  OS_CAN_STATE_ERROR_ACTIVE  = 1u,
  OS_CAN_STATE_ERROR_WARNING = 2u,
  OS_CAN_STATE_ERROR_PASSIVE = 3u,
  OS_CAN_STATE_BUS_OFF       = 4u
} os_can_bus_state;

typedef enum os_can_lec
{
  OS_CAN_LEC_NONE  = 0u,
  OS_CAN_LEC_STUFF = 1u,
  OS_CAN_LEC_FORM  = 2u,
  OS_CAN_LEC_ACK   = 3u,
  OS_CAN_LEC_BIT1  = 4u,
  OS_CAN_LEC_BIT0  = 5u,
  OS_CAN_LEC_CRC   = 6u
} os_can_lec;

typedef enum os_can_error_detail
{
  OS_CAN_ERR_NONE            = 0u,
  OS_CAN_ERR_BUS_OFF         = 1u,
  OS_CAN_ERR_LISTEN_ONLY     = 2u,
  OS_CAN_ERR_FD_UNSUPPORTED  = 3u,
  OS_CAN_ERR_INVALID_DLC     = 4u,
  OS_CAN_ERR_FILTER_CAPACITY = 5u,
  OS_CAN_ERR_PROTOCOL        = 6u,
  OS_CAN_ERR_RX_OVERRUN      = 7u
} os_can_error_detail;

static inline os_can_error_detail os_can_result_detail(os_result res)
{
  return res.domain == OS_DOMAIN_CAN
             ? (os_can_error_detail)res.detail
             : OS_CAN_ERR_NONE;
}

/* Static capability and configuration snapshot */
typedef struct os_can_info
{
  uint32_t nominal_bps;
  uint32_t data_bps;
  uint16_t std_filter_capacity;
  uint16_t ext_filter_capacity;
  uint8_t  max_payload_bytes;
  bool     fd_enabled;
  bool     brs_enabled;
} os_can_info;

/* Dynamic runtime state, error counters and frame statistics */
typedef struct os_can_state
{
  os_can_bus_state bus_state;
  os_can_mode      mode;
  uint8_t          tec;
  uint8_t          rec;
  uint8_t          tdc_value;
  os_can_lec       last_error_code;
  os_can_lec       data_last_error;
  uint32_t         rx_queued_frames;
  uint64_t         rx_frames;
  uint64_t         tx_frames;
  uint32_t         rx_hw_overrun_count;
  uint32_t         rx_sw_drop_count;
  uint32_t         tx_abort_count;
  uint32_t         error_warning_count;
  uint32_t         error_passive_count;
  uint32_t         bus_off_count;
} os_can_state;

_Static_assert(sizeof(os_can_state) == 64u,
               "os_can_state must remain 64 bytes");

typedef enum os_can_event_mask
{
  OS_CAN_EV_RX_READY      = 1u << 0,
  OS_CAN_EV_TX_COMPLETE   = 1u << 1,
  OS_CAN_EV_ERROR_WARNING = 1u << 2,
  OS_CAN_EV_ERROR_PASSIVE = 1u << 3,
  OS_CAN_EV_BUS_OFF       = 1u << 4,
  OS_CAN_EV_RX_OVERRUN    = 1u << 5
} os_can_event_mask;

#define OS_CAN_EV_ALL \
  (OS_CAN_EV_RX_READY | OS_CAN_EV_TX_COMPLETE | \
   OS_CAN_EV_ERROR_WARNING | OS_CAN_EV_ERROR_PASSIVE | \
   OS_CAN_EV_BUS_OFF | OS_CAN_EV_RX_OVERRUN)

typedef struct os_can_listener
{
  void (*on_event)(struct os_can_listener *self, uint32_t events);
} os_can_listener;

/* Lifecycle */
os_result os_can_open(const os_can_alias *alias, os_can *out);
os_result os_can_open_path(const char *path, os_can *out);
os_result os_can_open_device(const struct os_device_desc *dev, os_can *out);
os_result os_can_close(os_can can, os_deadline deadline);

/* Transmit, drain, receive and abort */
os_result os_can_send(os_can can, const os_can_frame *frame, os_deadline deadline);
os_result os_can_drain(os_can can, os_deadline deadline);
os_result os_can_read(os_can can, os_can_frame *out_frame, os_deadline deadline);
os_result os_can_read_batch(os_can can, os_can_frame *out_frames, uint32_t max_frames,
                            os_deadline deadline, uint32_t *out_count);
os_result os_can_abort(os_can can);

/* Listener, filters, diagnostic mode, Bus-Off recovery and inspection */
os_result os_can_set_listener(os_can can, os_can_listener *listener, uint32_t event_mask);
os_result os_can_set_filters(os_can can, const os_can_filter *filters, uint32_t count,
                             const os_can_global_filter *global_policy);
os_result os_can_set_mode(os_can can, os_can_mode mode);
os_result os_can_recover_bus_off(os_can can, os_deadline deadline);
os_result os_can_get_info(os_can can, os_can_info *out);
os_result os_can_get_state(os_can can, os_can_state *out);

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_CAN_H */
