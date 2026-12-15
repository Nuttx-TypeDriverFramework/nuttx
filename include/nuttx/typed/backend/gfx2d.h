#ifndef __INCLUDE_NUTTX_TYPED_BACKEND_GFX2D_H
#define __INCLUDE_NUTTX_TYPED_BACKEND_GFX2D_H

#include <nuttx/typed/gfx2d.h>
#include <nuttx/typed/platform.h>
#include <nuttx/typed/types.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct os_gfx2d_dev os_gfx2d_dev;
typedef struct os_gfx2d_backend os_gfx2d_backend;

typedef struct os_gfx2d_family_config_t
{
  uint32_t flags; /* Reserved (0); satisfies ISO C11 non-empty struct */
} os_gfx2d_family_config_t;

/* Pre-validated, pre-resolved single 2D hardware operation (40 B on 32-bit,
 * 56 B on 64-bit targets). Carries full row strides in bytes and native-width
 * uintptr_t bus addresses so 32-bit and 64-bit backends consume them directly.
 */
typedef struct os_gfx2d_hw_op
{
  uintptr_t dst_addr;         /* Pixel-offset bus address for dst(dx, dy) */
  uintptr_t fg_addr;          /* Pixel-offset bus address for src/fg/mask or 0 */
  uintptr_t bg_addr;          /* Pixel-offset bus address for bg or 0 */
  uint32_t  color_argb8888;   /* Fill / fixed FG / fixed BG / A8 mask tint */
  uint32_t  dst_stride_bytes; /* Full row stride in bytes */
  uint32_t  fg_stride_bytes;  /* Full row stride in bytes (0 if unused) */
  uint32_t  bg_stride_bytes;  /* Full row stride in bytes (0 if unused) */
  uint16_t  width;            /* 1..info.max_width */
  uint16_t  height;           /* 1..info.max_height */
  uint8_t   op;               /* os_gfx2d_op */
  uint8_t   dst_format;       /* os_pixel_format */
  uint8_t   fg_format;        /* os_pixel_format (0 if unused) */
  uint8_t   bg_format;        /* os_pixel_format (0 if unused) */
  uint8_t   fg_alpha_mode;    /* os_gfx2d_alpha_mode */
  uint8_t   fg_alpha;         /* 0..255 */
} os_gfx2d_hw_op;

_Static_assert(sizeof(uintptr_t) != 4u || sizeof(os_gfx2d_hw_op) == 40u,
               "os_gfx2d_hw_op size mismatch on 32-bit targets");
_Static_assert(sizeof(uintptr_t) != 8u || sizeof(os_gfx2d_hw_op) == 56u,
               "os_gfx2d_hw_op size mismatch on 64-bit targets");

typedef struct os_gfx2d_backend_ops
{
  /* Thread context, serialized under lifecycle_lock (open_count 0->1 / 1->0).
   * Optional (may be NULL for backends with no session clock/power state).
   * SMP Backend IRQ-Quiesce Contract (see platform.h): session_close() MUST
   * mask affected hardware IRQ source(s) and invoke
   * os_device_irq_synchronize_all(dev) before returning.
   */
  os_result (*session_open)(os_gfx2d_backend *backend);
  void      (*session_close)(os_gfx2d_backend *backend);

  /* Required, non-blocking & ISR-safe (invoked under family priv->lock):
   * - Return OS_PENDING: async hardware started; backend MUST later call
   *   os_gfx2d_backend_on_done() exactly once (unless cancelled via abort_hw).
   * - Return OS_OK: completed synchronously in-place (e.g. software backend);
   *   backend MUST NOT call os_gfx2d_backend_on_done().
   * - Return error code: failed to launch; backend MUST NOT call on_done().
   *
   * Inter-op memory / texture-cache visibility contract:
   * On OS_OK return or os_gfx2d_backend_on_done(OS_RESULT_OK), all memory
   * writes performed by op i MUST already be visible to op i+1's start() on
   * the same backend instance. Backends with private read/texture caches or
   * posted write buffers MUST flush/invalidate them internally before
   * reporting completion or launching op i+1.
   */
  os_result (*start)(os_gfx2d_backend *backend, const os_gfx2d_hw_op *op);

  /* Required, thread context ONLY, NO spinlock held, IRQs enabled:
   * stop any in-flight hardware op, quiesce completion callbacks, and clear
   * hardware status flags. Per SMP Backend IRQ-Quiesce Contract (platform.h),
   * MUST mask affected hardware IRQ source(s) and invoke
   * os_device_irq_synchronize_all(dev) before returning. Return OS_TIMEOUT if
   * the engine fails to stop.
   */
  os_result (*abort_hw)(os_gfx2d_backend *backend);
} os_gfx2d_backend_ops;

struct os_gfx2d_backend
{
  const os_gfx2d_backend_ops *ops;
  os_gfx2d_info               info;          /* Immutable backend capabilities (core never mutates) */
  uint8_t                     dma_master_id; /* Driver-private bus master ID (0..63) */
  struct os_gfx2d_dev        *owner;         /* Bound by os_gfx2d_register_device() */
};

os_result os_gfx2d_register_device(const os_device_desc *dev,
                                   os_gfx2d_backend *backend);
void      os_gfx2d_family_reset(void);

/* Zero-blocking ISR completion callback (backend MUST release its own lock
 * before calling to preserve family priv->lock < backend lock ordering).
 */
void      os_gfx2d_backend_on_done(os_gfx2d_backend *backend, os_result status);

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_BACKEND_GFX2D_H */
