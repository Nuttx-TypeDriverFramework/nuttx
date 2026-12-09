#ifndef __DRIVERS_TYPED_JPEG_INTERNAL_H
#define __DRIVERS_TYPED_JPEG_INTERNAL_H

#include <drivers/typed/core/internal.h>
#include <nuttx/typed/backend/jpeg.h>
#include <nuttx/typed/jpeg.h>
#include <nuttx/typed/surface.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define JPEG_COLOR_FMT_MASK \
  (OS_PIXEL_FMT_BIT(OS_PIXEL_FMT_RGB565) | \
   OS_PIXEL_FMT_BIT(OS_PIXEL_FMT_RGB888) | \
   OS_PIXEL_FMT_BIT(OS_PIXEL_FMT_XRGB8888) | \
   OS_PIXEL_FMT_BIT(OS_PIXEL_FMT_ARGB8888) | \
   OS_PIXEL_FMT_BIT(OS_PIXEL_FMT_ARGB1555) | \
   OS_PIXEL_FMT_BIT(OS_PIXEL_FMT_ARGB4444) | \
   OS_PIXEL_FMT_BIT(OS_PIXEL_FMT_BGR888) | \
   OS_PIXEL_FMT_BIT(OS_PIXEL_FMT_XBGR8888) | \
   OS_PIXEL_FMT_BIT(OS_PIXEL_FMT_ABGR8888))

#define JPEG_KNOWN_CAPS_MASK \
  ((uint32_t)OS_JPEG_CAP_DECODE | \
   (uint32_t)OS_JPEG_CAP_ENCODE | \
   (uint32_t)OS_JPEG_CAP_CHROMA_420 | \
   (uint32_t)OS_JPEG_CAP_CHROMA_422 | \
   (uint32_t)OS_JPEG_CAP_CHROMA_444 | \
   (uint32_t)OS_JPEG_CAP_CHROMA_GRAY | \
   (uint32_t)OS_JPEG_CAP_PROGRESSIVE_DEC | \
   (uint32_t)OS_JPEG_CAP_MJPEG_AUTO_DHT | \
   (uint32_t)OS_JPEG_CAP_RESTART_MARKERS | \
   (uint32_t)OS_JPEG_CAP_DIRECT_RGB_DMA | \
   (uint32_t)OS_JPEG_CAP_SUBRECT_CLIP)

static inline os_result jpeg_res(uint16_t code)
{
  return os_typed_res(code, OS_DOMAIN_JPEG, 0u, 0u);
}

static inline os_result jpeg_err(uint16_t code, os_jpeg_error_detail detail)
{
  return os_typed_res(code, OS_DOMAIN_JPEG, 0u, (uint32_t)detail);
}

typedef struct os_jpeg_parsed_header
{
  os_jpeg_image_info info;
  size_t             sos_offset;
  bool               single_scan_baseline_ok;
  bool               has_16bit_dqt;
  bool               adobe_rgb_or_cmyk;
  bool               rgb_component_ids;
} os_jpeg_parsed_header;

/* Pure-C, zero-heap, ISR-safe JPEG header parser (< 128 B stack). */
os_result os_jpeg_parse_header(const uint8_t *src,
                               size_t src_len,
                               const os_jpeg_info *dev_info,
                               os_jpeg_parsed_header *out);

/* Canonical planar YCbCr MCU geometry & chroma capability helpers. */
bool     os_jpeg_chroma_supported_by_caps(os_jpeg_chroma chroma,
                                          uint32_t caps);
uint32_t os_jpeg_chroma_mcu_bytes(os_jpeg_chroma chroma);
void     os_jpeg_chroma_mcu_dims(os_jpeg_chroma chroma,
                                 uint32_t *out_w,
                                 uint32_t *out_h);

/* Intrusive MCU-to-RGB decode consumer (zero void*, stack-lightweight). */
typedef struct os_jpeg_mcu_decode_ctx
{
  os_jpeg_mcu_consumer base;
  uint8_t             *dst_base;
  uint32_t             dst_stride;
  os_pixel_format      dst_format;
  os_jpeg_chroma       chroma;
  uint32_t             mcu_w;
  uint32_t             mcu_h;
  uint32_t             mcu_bytes;
  uint32_t             img_mcu_cols;
  uint32_t             img_mcu_rows;
  uint32_t             mcu_x;
  uint32_t             mcu_y;
  uint16_t             dst_x;
  uint16_t             dst_y;
  uint16_t             copy_w;
  uint16_t             copy_h;
  uint64_t             total_mcus;
  uint64_t             mcus_decoded;
} os_jpeg_mcu_decode_ctx;

void os_jpeg_mcu_decode_ctx_init(os_jpeg_mcu_decode_ctx *ctx,
                                 uint8_t *dst_base,
                                 uint32_t dst_stride,
                                 os_pixel_format dst_format,
                                 os_jpeg_chroma chroma,
                                 uint16_t img_w,
                                 uint16_t img_h,
                                 uint16_t dst_x,
                                 uint16_t dst_y,
                                 uint16_t copy_w,
                                 uint16_t copy_h);

/* Intrusive RGB-to-MCU encode producer (zero void*, stack-lightweight). */
typedef struct os_jpeg_mcu_encode_ctx
{
  os_jpeg_mcu_producer base;
  const uint8_t       *src_base;
  uint32_t             src_stride;
  os_pixel_format      src_format;
  os_jpeg_chroma       chroma;
  uint32_t             mcu_w;
  uint32_t             mcu_h;
  uint32_t             mcu_bytes;
  uint32_t             img_mcu_cols;
  uint32_t             img_mcu_rows;
  uint32_t             mcu_x;
  uint32_t             mcu_y;
  uint16_t             src_x;
  uint16_t             src_y;
  uint16_t             enc_w;
  uint16_t             enc_h;
  uint64_t             total_mcus;
  uint64_t             mcus_encoded;
} os_jpeg_mcu_encode_ctx;

void os_jpeg_mcu_encode_ctx_init(os_jpeg_mcu_encode_ctx *ctx,
                                 const uint8_t *src_base,
                                 uint32_t src_stride,
                                 os_pixel_format src_format,
                                 os_jpeg_chroma chroma,
                                 uint16_t src_x,
                                 uint16_t src_y,
                                 uint16_t enc_w,
                                 uint16_t enc_h);

#endif /* __DRIVERS_TYPED_JPEG_INTERNAL_H */
