#ifndef __INCLUDE_NUTTX_TYPED_CRC_H
#define __INCLUDE_NUTTX_TYPED_CRC_H

#include <nuttx/typed/types.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

struct os_device_desc;

typedef struct os_crc
{
  uint32_t v; /* (generation << 16) | session_id */
} os_crc;

_Static_assert(sizeof(os_crc) == 4u, "os_crc handle must be 4 bytes");
#define OS_CRC_INVALID ((os_crc){ 0u })

typedef struct os_crc_alias
{
  const char *name;
  bool        optional;
} os_crc_alias;

#define OS_CRC_WIDTH_BIT(bits) (UINT32_C(1) << ((uint32_t)(bits) - 1u))

typedef enum os_crc_caps
{
  OS_CRC_CAP_NONE        = 0u,
  OS_CRC_CAP_CUSTOM_POLY = 1u << 0, /* Programmable polynomial */
  OS_CRC_CAP_CUSTOM_INIT = 1u << 1, /* Programmable initial LFSR state */
  OS_CRC_CAP_REFLECT_IN  = 1u << 2  /* Byte-wise input bit reflection */
} os_crc_caps;

typedef enum os_crc_preset
{
  OS_CRC_PRESET_CRC32_IEEE        = 1u,
  OS_CRC_PRESET_CRC32C_CASTAGNOLI = 2u,
  OS_CRC_PRESET_CRC32_MPEG2       = 3u,
  OS_CRC_PRESET_CRC16_MODBUS      = 4u,
  OS_CRC_PRESET_CRC16_CCITT_FALSE = 5u,
  OS_CRC_PRESET_CRC16_XMODEM      = 6u,
  OS_CRC_PRESET_CRC8_SMBUS        = 7u,
  OS_CRC_PRESET_CRC7_MMC          = 8u
} os_crc_preset;

typedef enum os_crc_error_detail
{
  OS_CRC_ERR_NONE                 = 0u,
  OS_CRC_ERR_INVALID_PRESET       = 1u,
  OS_CRC_ERR_INVALID_WIDTH        = 2u,
  OS_CRC_ERR_EVEN_POLY            = 3u,
  OS_CRC_ERR_POLY_RANGE           = 4u,
  OS_CRC_ERR_VALUE_RANGE          = 5u,
  OS_CRC_ERR_UNINITIALIZED_STREAM = 6u,
  OS_CRC_ERR_UNSUPPORTED_FEATURE  = 7u,
  OS_CRC_ERR_HW_FAILURE           = 8u
} os_crc_error_detail;

static inline os_crc_error_detail os_crc_result_detail(os_result res)
{
  return res.domain == OS_DOMAIN_CRC
           ? (os_crc_error_detail)res.detail
           : OS_CRC_ERR_NONE;
}

/* Canonical 16-byte mathematical CRC specification (1-byte tail padding:
 * compare fields individually; do NOT compare os_crc_config via memcmp()).
 */
typedef struct os_crc_config
{
  uint32_t poly;        /* Normal (implicit x^W) polynomial; odd and <= (2^W - 1) */
  uint32_t init;        /* Un-reflected initial LFSR state; <= (2^W - 1) */
  uint32_t xor_out;     /* Final XOR mask applied after optional reflect_out; <= (2^W - 1) */
  uint8_t  width_bits;  /* Polynomial degree W in [1..32] (must match info.width_mask) */
  bool     reflect_in;  /* Reverse bit order of each input byte (LSB-first) */
  bool     reflect_out; /* Reverse bit order of final W-bit digest before xor_out */
} os_crc_config;

_Static_assert(sizeof(os_crc_config) == 16u, "os_crc_config must be 16 bytes");

/* Caller-owned 32-byte streaming context (zero heap, zero session pool cap).
 * Do not mutate fields directly; initialize with os_crc_stream_init().
 */
typedef struct os_crc_stream
{
  uint64_t      bytes; /* Cumulative bytes accumulated */
  os_crc_config cfg;   /* Immutable stream parameters */
  uint32_t      state; /* Canonical un-reflected W-bit LFSR state R */
  uint32_t      magic; /* Internal validity tag (managed by os_crc_stream_init) */
} os_crc_stream;

_Static_assert(sizeof(os_crc_stream) == 32u, "os_crc_stream must be 32 bytes");

typedef struct os_crc_info
{
  uint32_t width_mask;   /* Bitmask of OS_CRC_WIDTH_BIT(w) for w in 1..32 */
  uint32_t caps;         /* Bitmask of os_crc_caps */
  uint32_t default_poly; /* Hardware default polynomial */
  uint32_t default_init; /* Hardware default init value */
  uint32_t clock_hz;     /* Bus/engine clock in Hz (0 if host mock / unknown) */
  uint32_t slice_bytes;  /* Max bytes per hw_lock acquisition (CONFIG_OS_CRC_SLICE_BYTES) */
} os_crc_info;

_Static_assert(sizeof(os_crc_info) == 24u, "os_crc_info must be 24 bytes");

typedef struct os_crc_state
{
  uint64_t total_bytes;
  uint64_t op_count;
  uint64_t slice_count;
  uint32_t open_sessions;
  uint32_t error_count;
  uint32_t cancel_count;
  uint32_t timeout_count;
} os_crc_state;

_Static_assert(sizeof(os_crc_state) == 40u, "os_crc_state must be 40 bytes");

/* Shared multi-session lifecycle (thread-only except os_crc_abort) */
os_result os_crc_open(const os_crc_alias *alias, os_crc *out);
os_result os_crc_open_path(const char *path, os_crc *out);
os_result os_crc_open_device(const struct os_device_desc *dev, os_crc *out);
os_result os_crc_close(os_crc crc, os_deadline deadline);
os_result os_crc_abort(os_crc crc);
os_result os_crc_get_info(os_crc crc, os_crc_info *out);
os_result os_crc_get_state(os_crc crc, os_crc_state *out);

/* Preset lookup & pure lock-free stream init / finish (ISR-safe) */
os_result os_crc_config_from_preset(os_crc_preset preset,
                                    os_crc_config *out_cfg);
os_result os_crc_stream_init(os_crc_stream *stream,
                             const os_crc_config *cfg);
os_result os_crc_stream_finish(const os_crc_stream *stream,
                               uint32_t *out_crc);

/* Preemption-sliced hardware accumulation & one-shot convenience (thread-only) */
os_result os_crc_stream_update_timed(os_crc crc,
                                     os_crc_stream *stream,
                                     const uint8_t *data,
                                     size_t len,
                                     os_deadline deadline);
os_result os_crc_compute_timed(os_crc crc,
                               const os_crc_config *cfg,
                               const uint8_t *data,
                               size_t len,
                               uint32_t *out_crc,
                               os_deadline deadline);

static inline os_result os_crc_stream_update(os_crc crc,
                                             os_crc_stream *stream,
                                             const uint8_t *data,
                                             size_t len)
{
  return os_crc_stream_update_timed(crc, stream, data, len, OS_DEADLINE_INFINITE);
}

static inline os_result os_crc_compute(os_crc crc,
                                       const os_crc_config *cfg,
                                       const uint8_t *data,
                                       size_t len,
                                       uint32_t *out_crc)
{
  return os_crc_compute_timed(crc, cfg, data, len, out_crc, OS_DEADLINE_INFINITE);
}

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_CRC_H */
