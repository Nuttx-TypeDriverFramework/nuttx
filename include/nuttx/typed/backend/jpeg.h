#ifndef __INCLUDE_NUTTX_TYPED_BACKEND_JPEG_H
#define __INCLUDE_NUTTX_TYPED_BACKEND_JPEG_H

#include <nuttx/typed/jpeg.h>
#include <nuttx/typed/platform.h>
#include <nuttx/typed/types.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct os_jpeg_dev os_jpeg_dev;
typedef struct os_jpeg_backend os_jpeg_backend;

typedef struct os_jpeg_family_config_t
{
  uint32_t flags; /* Reserved (0); ISO C11 non-empty struct */
} os_jpeg_family_config_t;

typedef enum os_jpeg_backend_mode
{
  OS_JPEG_BACKEND_MCU_YCBCR  = 1u, /* Streams canonical planar YCbCr MCU blocks */
  OS_JPEG_BACKEND_DIRECT_RGB = 2u  /* DMAs directly to/from raster RGB os_surface */
} os_jpeg_backend_mode;

/* Intrusive typed MCU strip consumer (decode) & producer (encode).
 * Canonical MCU byte layout (unsigned uint8_t [0..255] planar 8x8 blocks):
 *   - 4:2:0 (384 B/MCU): [Y0(TL), Y1(TR), Y2(BL), Y3(BR), Cb, Cr] (6 x 64 B)
 *   - 4:2:2 (256 B/MCU): [Y0(L),  Y1(R),  Cb,     Cr]             (4 x 64 B)
 *   - 4:4:4 (192 B/MCU): [Y,      Cb,     Cr]                     (3 x 64 B)
 *   - GRAY  ( 64 B/MCU): [Y]                                      (1 x 64 B)
 */
typedef struct os_jpeg_mcu_consumer
{
  /* Invoked in caller thread context (no spinlock held, IRQs enabled) with
   * cache-coherent YCbCr MCU blocks (exact multiple of MCU size).
   */
  os_result (*on_mcu_chunk)(struct os_jpeg_mcu_consumer *self,
                            const uint8_t *mcu_data,
                            uint32_t mcu_bytes);
} os_jpeg_mcu_consumer;

typedef struct os_jpeg_mcu_producer
{
  /* Invoked in caller thread context (no spinlock held, IRQs enabled) to fill
   * up to cap_bytes (exact multiple of 768 B) of YCbCr MCU blocks. Stores 0
   * into *out_bytes once all image MCUs have been produced.
   */
  os_result (*fill_mcu_chunk)(struct os_jpeg_mcu_producer *self,
                              uint8_t *mcu_buf,
                              uint32_t cap_bytes,
                              uint32_t *out_bytes);
} os_jpeg_mcu_producer;

typedef struct os_jpeg_decode_mcu_req
{
  const uint8_t *src;        /* Caller JPEG bitstream (any CPU-readable memory) */
  size_t         src_len;    /* Total JPEG bitstream length in bytes */
  size_t         sos_offset; /* Byte offset of 0xFF 0xDA SOS marker (LP64 safe) */
  os_jpeg_chroma chroma;     /* Validated from os_jpeg_probe() */
  uint16_t       width;
  uint16_t       height;
  bool           inject_dht; /* true when !info.has_dht && CAP_MJPEG_AUTO_DHT */
} os_jpeg_decode_mcu_req;

typedef struct os_jpeg_encode_mcu_req
{
  uint8_t       *dst;        /* Caller output buffer (any CPU-writable memory) */
  size_t         dst_cap;    /* Capacity of dst in bytes */
  os_jpeg_chroma chroma;     /* Resolved 4:2:0 / 4:2:2 / 4:4:4 / GRAY */
  uint16_t       width;      /* Encoded image width (1..info.max_width) */
  uint16_t       height;     /* Encoded image height (1..info.max_height) */
  uint8_t        quality;    /* 1..100 */
} os_jpeg_encode_mcu_req;

/* Pre-resolved raster requests for DIRECT_RGB hardware codecs */
typedef struct os_jpeg_decode_rgb_req
{
  const uint8_t  *src;
  size_t          src_len;
  size_t          sos_offset;
  uintptr_t       dst_bus_addr;
  uint32_t        dst_stride_bytes;
  os_pixel_format dst_format;
  os_jpeg_chroma  chroma;
  uint16_t        img_width;
  uint16_t        img_height;
  uint16_t        copy_width;
  uint16_t        copy_height;
  bool            inject_dht;
} os_jpeg_decode_rgb_req;

typedef struct os_jpeg_encode_rgb_req
{
  uintptr_t       src_bus_addr;
  uint32_t        src_stride_bytes;
  os_pixel_format src_format;
  uint8_t        *dst;
  size_t          dst_cap;
  os_jpeg_chroma  chroma;
  uint16_t        width;
  uint16_t        height;
  uint8_t         quality;
} os_jpeg_encode_rgb_req;

typedef struct os_jpeg_backend_ops
{
  /* Optional lifecycle hooks under lifecycle_lock (open_count 0->1 / 1->0).
   * SMP Backend IRQ-Quiesce Contract (see platform.h): session_close() MUST
   * mask affected hardware IRQ source(s) and invoke
   * os_device_irq_synchronize_all(dev) before returning.
   */
  os_result (*session_open)(os_jpeg_backend *backend);
  void      (*session_close)(os_jpeg_backend *backend);

  /* Mode-specific synchronous-with-deadline job executors (thread context,
   * serialized by family hw_owner FIFO queue; no spinlock held).
   * Backends poll os_jpeg_backend_is_cancelled(backend) for abort requests.
   * On OS_OK, encode_mcu()/encode_rgb() MUST produce a JPEG bitstream ending
   * cleanly with the 0xFF 0xD9 EOI marker and no trailing padding bytes (the
   * core defensively strips trailing 0x00/0xFF alignment pad bytes back to
   * 0xFF 0xD9 and rejects output lacking EOI with OS_IO_ERROR).
   */
  os_result (*decode_mcu)(os_jpeg_backend *backend,
                          const os_jpeg_decode_mcu_req *req,
                          os_jpeg_mcu_consumer *consumer,
                          os_deadline deadline);
  os_result (*encode_mcu)(os_jpeg_backend *backend,
                          const os_jpeg_encode_mcu_req *req,
                          os_jpeg_mcu_producer *producer,
                          size_t *out_len,
                          os_deadline deadline);
  os_result (*decode_rgb)(os_jpeg_backend *backend,
                          const os_jpeg_decode_rgb_req *req,
                          os_deadline deadline);
  os_result (*encode_rgb)(os_jpeg_backend *backend,
                          const os_jpeg_encode_rgb_req *req,
                          size_t *out_len,
                          os_deadline deadline);

  /* Optional ISR-safe wakeup hook invoked unlocked (no family spinlock held,
   * device pinned by lifecycle_ref) after os_jpeg_abort() latches cancel state:
   * MUST NOT store sticky cancel state and MUST NOT invoke
   * os_device_irq_synchronize_all(dev); strictly non-blocking (< 5 us latency,
   * waking blocked backend semaphore only; cross-CPU IRQ quiesce is handled by
   * thread-context abort_hw() and session_close()).
   */
  void      (*signal_abort)(os_jpeg_backend *backend);

  /* Required, idempotent, thread context ONLY, NO spinlock held, IRQs enabled:
   * unconditionally invoked by jpeg.c after any non-OS_OK job exit (cancel,
   * timeout, consumer error, HW/DMA error) or active reset. Per SMP Backend
   * IRQ-Quiesce Contract (platform.h), MUST mask affected hardware IRQ
   * source(s), stop hardware/DMA activity, and invoke
   * os_device_irq_synchronize_all(dev) before jpeg.c unmaps os_surface or
   * releases hw_owner. Return OS_TIMEOUT (detail OS_JPEG_ERR_ABORT_TIMEOUT) if
   * engine fails to stop.
   */
  os_result (*abort_hw)(os_jpeg_backend *backend);
} os_jpeg_backend_ops;

struct os_jpeg_backend
{
  const os_jpeg_backend_ops *ops;
  os_jpeg_info               info;          /* Immutable backend capabilities (core never mutates) */
  os_jpeg_backend_mode       mode;
  uint8_t                    dma_master_id; /* Bus master ID for surface & DMA resolution */
  struct os_jpeg_dev        *owner;         /* Bound by os_jpeg_register_device() */
};

/* Registration invariants enforced by os_jpeg_register_device():
 *  - ops != NULL, ops->abort_hw != NULL, dma_master_id < 64u
 *  - info.max_width > 0 && info.max_height > 0
 *  - supported_pixel_formats != 0 && (supported_pixel_formats & OS_PIXEL_FMT_BIT(A8)) == 0
 *  - MCU_YCBCR: mcu_buf_bytes >= 768u && (mcu_buf_bytes % 768u) == 0u;
 *    (caps & CAP_DECODE) => ops->decode_mcu != NULL;
 *    (caps & CAP_ENCODE) => ops->encode_mcu != NULL;
 *    core forces CAP_SUBRECT_CLIP on and src_align_bytes = 1u.
 *  - DIRECT_RGB: (caps & CAP_DECODE) => ops->decode_rgb != NULL;
 *    (caps & CAP_ENCODE) => ops->encode_rgb != NULL;
 *    core forces CAP_DIRECT_RGB_DMA on; src_align_bytes >= 1u (power of two).
 *  - surface_align_bytes is clamped via os_surface_effective_align().
 */
os_result os_jpeg_register_device(const os_device_desc *dev,
                                  os_jpeg_backend *backend);
void      os_jpeg_family_reset(void);

/* Lock-free / ISR-safe cancellation predicate reading family cancel state */
bool      os_jpeg_backend_is_cancelled(const os_jpeg_backend *backend);

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_BACKEND_JPEG_H */
