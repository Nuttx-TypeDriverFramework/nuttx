#ifndef __INCLUDE_NUTTX_TYPED_RNG_H
#define __INCLUDE_NUTTX_TYPED_RNG_H

#include <nuttx/typed/types.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

struct os_device_desc;

typedef struct os_rng
{
  uint32_t v; /* (generation << 16) | session_id */
} os_rng;

_Static_assert(sizeof(os_rng) == 4u, "os_rng handle must be 4 bytes");
#define OS_RNG_INVALID ((os_rng){ 0u })

typedef struct os_rng_alias
{
  const char *name;
  bool        optional;
} os_rng_alias;

typedef enum os_rng_caps
{
  OS_RNG_CAP_NONE             = 0u,
  OS_RNG_CAP_TRNG             = 1u << 0, /* True physical entropy noise source */
  OS_RNG_CAP_HEALTH_MONITOR   = 1u << 1, /* Continuous hardware seed/health monitoring */
  OS_RNG_CAP_CLOCK_MONITOR    = 1u << 2, /* Hardware kernel-clock ratio/fault detection */
  OS_RNG_CAP_FIPS_CONDITIONED = 1u << 3  /* Hardware NIST SP800-90B / FIPS conditioning */
} os_rng_caps;

typedef enum os_rng_error_detail
{
  OS_RNG_ERR_NONE         = 0u,
  OS_RNG_ERR_SEED_ERROR   = 1u, /* Entropy noise / health fault not recovered */
  OS_RNG_ERR_CLOCK_ERROR  = 2u, /* Kernel clock missing, stopped, or below monitor ratio */
  OS_RNG_ERR_HW_FAULT     = 3u, /* Startup/runtime repetition fault or peripheral hang */
  OS_RNG_ERR_RECOVER_FAIL = 4u  /* Hardware seed-error recovery sequence failed */
} os_rng_error_detail;

static inline os_rng_error_detail os_rng_result_detail(os_result res)
{
  return res.domain == OS_DOMAIN_RNG
           ? (os_rng_error_detail)res.detail
           : OS_RNG_ERR_NONE;
}

typedef struct os_rng_info
{
  uint32_t caps;        /* Bitmask of os_rng_caps */
  uint32_t clock_hz;    /* Hardware RNG kernel clock in Hz (0 if host mock / unknown) */
  uint32_t word_bytes;  /* Native hardware output word width in bytes (e.g. 4) */
  uint32_t slice_bytes; /* Max bytes extracted per preemption slice (4-byte multiple) */
} os_rng_info;

_Static_assert(sizeof(os_rng_info) == 16u, "os_rng_info must be 16 bytes");

typedef struct os_rng_state
{
  uint64_t total_bytes;       /* Cumulative random bytes committed on OS_OK */
  uint64_t op_count;          /* Cumulative successful non-empty fill operations */
  uint64_t slice_count;       /* Cumulative backend generate() slice invocations */
  uint32_t open_sessions;     /* Active open sessions */
  uint32_t seed_error_count;  /* Cumulative seed/health errors seen (incl. recovered) */
  uint32_t clock_error_count; /* Cumulative clock monitor errors seen */
  uint32_t error_count;       /* Cumulative failed operations (HW/seed/clock fault) */
  uint32_t cancel_count;      /* Cumulative OS_CANCELLED operations */
  uint32_t timeout_count;     /* Cumulative OS_TIMEOUT operations */
} os_rng_state;

_Static_assert(sizeof(os_rng_state) == 48u, "os_rng_state must be 48 bytes");

/* Shared multi-session lifecycle (thread-only except os_rng_abort).
 * On entry, open* sets *out = OS_RNG_INVALID (if non-NULL), and get_info /
 * get_state zero *out (if non-NULL) before returning any error.
 */
os_result os_rng_open(const os_rng_alias *alias, os_rng *out);
os_result os_rng_open_path(const char *path, os_rng *out);
os_result os_rng_open_device(const struct os_device_desc *dev, os_rng *out);
os_result os_rng_close(os_rng rng, os_deadline deadline);
os_result os_rng_abort(os_rng rng);
os_result os_rng_get_info(os_rng rng, os_rng_info *out);
os_result os_rng_get_state(os_rng rng, os_rng_state *out);

/* Preemption-sliced cryptographic entropy extraction (thread-only).
 * Context check runs FIRST: ISR calls return OS_INVALID_CONTEXT without
 * touching buf. For any subsequent non-OS_OK return when buf != NULL and
 * len > 0, the entire buf[0..len-1] is unconditionally securely zeroized
 * before returning.
 */
os_result os_rng_fill(os_rng rng,
                      uint8_t *buf,
                      size_t len,
                      os_deadline deadline);

/* Convenience word extraction (thread-only).
 * Sets *out = 0 on entry if non-NULL, checks thread context before validating
 * out != NULL, and always zeroizes internal stack temporaries before returning.
 */
os_result os_rng_read_u32(os_rng rng,
                          uint32_t *out,
                          os_deadline deadline);
os_result os_rng_read_u64(os_rng rng,
                          uint64_t *out,
                          os_deadline deadline);

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_RNG_H */
