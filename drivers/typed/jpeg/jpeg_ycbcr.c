#ifdef __NuttX__
#  include <nuttx/config.h>
#endif

#include <drivers/typed/jpeg/jpeg_internal.h>
#include <string.h>

/* =========================================================================
 * Compile-Time 3 KB Read-Only ITU-T T.871 BT.601 Decode LUTs
 *
 * Exact fixed-point Q16 coefficients:
 *   R = Y + 1.40200 * (Cr - 128)
 *   G = Y - 0.34414 * (Cb - 128) - 0.71414 * (Cr - 128)
 *   B = Y + 1.77200 * (Cb - 128)
 *
 * All right shifts operate strictly on non-negative uint32_t values
 * (ISO C11 6.5.7/5 compliant; zero negative signed right-shift UB).
 * =========================================================================
 */

#define JPEG_CR_TO_R(i) \
  ((int16_t)((int32_t)(((uint32_t)(91881 * ((i) - 128) + 32768 + (256 << 16))) >> 16) - 256))

#define JPEG_CB_TO_B(i) \
  ((int16_t)((int32_t)(((uint32_t)(116130 * ((i) - 128) + 32768 + (256 << 16))) >> 16) - 256))

#define JPEG_CB_TO_G_Q16(i) ((int32_t)(-22554 * ((i) - 128)))
#define JPEG_CR_TO_G_Q16(i) ((int32_t)(-46802 * ((i) - 128)))

#define JPEG_LUT_ROW16(fn, b) \
  fn((b) + 0),  fn((b) + 1),  fn((b) + 2),  fn((b) + 3), \
  fn((b) + 4),  fn((b) + 5),  fn((b) + 6),  fn((b) + 7), \
  fn((b) + 8),  fn((b) + 9),  fn((b) + 10), fn((b) + 11), \
  fn((b) + 12), fn((b) + 13), fn((b) + 14), fn((b) + 15)

#define JPEG_LUT_256(fn) \
  JPEG_LUT_ROW16(fn, 0),   JPEG_LUT_ROW16(fn, 16), \
  JPEG_LUT_ROW16(fn, 32),  JPEG_LUT_ROW16(fn, 48), \
  JPEG_LUT_ROW16(fn, 64),  JPEG_LUT_ROW16(fn, 80), \
  JPEG_LUT_ROW16(fn, 96),  JPEG_LUT_ROW16(fn, 112), \
  JPEG_LUT_ROW16(fn, 128), JPEG_LUT_ROW16(fn, 144), \
  JPEG_LUT_ROW16(fn, 160), JPEG_LUT_ROW16(fn, 176), \
  JPEG_LUT_ROW16(fn, 192), JPEG_LUT_ROW16(fn, 208), \
  JPEG_LUT_ROW16(fn, 224), JPEG_LUT_ROW16(fn, 240)

static const int16_t k_cr_to_r[256] =
{
  JPEG_LUT_256(JPEG_CR_TO_R)
};

static const int16_t k_cb_to_b[256] =
{
  JPEG_LUT_256(JPEG_CB_TO_B)
};

static const int32_t k_cb_to_g_q16[256] =
{
  JPEG_LUT_256(JPEG_CB_TO_G_Q16)
};

static const int32_t k_cr_to_g_q16[256] =
{
  JPEG_LUT_256(JPEG_CR_TO_G_Q16)
};

_Static_assert(sizeof(k_cr_to_r) + sizeof(k_cb_to_b) +
                 sizeof(k_cb_to_g_q16) + sizeof(k_cr_to_g_q16) == 3072u,
               "BT.601 decode LUT must be exactly 3 KB");

/* =========================================================================
 * Clamping, Color Conversion & Endian-Safe Pixel Store/Load Helpers
 * =========================================================================
 */

static inline uint8_t clamp_u8(int32_t v)
{
  return (v < 0) ? 0u : ((v > 255) ? 255u : (uint8_t)v);
}

static inline void ycbcr_to_rgb(uint8_t y, uint8_t cb, uint8_t cr,
                                uint8_t *out_r, uint8_t *out_g, uint8_t *out_b)
{
  int32_t y_i = (int32_t)y;
  uint32_t g_sum = (uint32_t)(k_cb_to_g_q16[cb] + k_cr_to_g_q16[cr] +
                              32768 + (256 << 16));

  *out_r = clamp_u8(y_i + (int32_t)k_cr_to_r[cr]);
  *out_g = clamp_u8(y_i + (int32_t)(g_sum >> 16) - 256);
  *out_b = clamp_u8(y_i + (int32_t)k_cb_to_b[cb]);
}

static inline uint8_t rgb_to_y(uint8_t r, uint8_t g, uint8_t b)
{
  uint32_t acc = 19595u * (uint32_t)r +
                 38470u * (uint32_t)g +
                 7471u * (uint32_t)b +
                 32768u;
  return clamp_u8((int32_t)(acc >> 16));
}

static inline void rgb_to_ycbcr(uint8_t r, uint8_t g, uint8_t b,
                                uint8_t *out_y, uint8_t *out_cb, uint8_t *out_cr)
{
  int32_t ri = (int32_t)r;
  int32_t gi = (int32_t)g;
  int32_t bi = (int32_t)b;
  uint32_t cb_sum = (uint32_t)(-11058 * ri - 21710 * gi + 32768 * bi + 8421376);
  uint32_t cr_sum = (uint32_t)( 32768 * ri - 27439 * gi -  5329 * bi + 8421376);

  *out_y = rgb_to_y(r, g, b);
  *out_cb = clamp_u8((int32_t)(cb_sum >> 16));
  *out_cr = clamp_u8((int32_t)(cr_sum >> 16));
}

/* Explicit memory byte order matching <nuttx/typed/surface.h> across LE & BE.
 * Alpha channels are unconditionally written opaque (0xFF / 1 / 0xF).
 */
static inline void store_pixel(uint8_t *p, os_pixel_format fmt,
                               uint8_t r, uint8_t g, uint8_t b)
{
  uint16_t v16;

  switch (fmt)
    {
      case OS_PIXEL_FMT_RGB565:
        v16 = (uint16_t)((((uint16_t)r & 0xF8u) << 8) |
                         (((uint16_t)g & 0xFCu) << 3) |
                         ((uint16_t)b >> 3));
        p[0] = (uint8_t)(v16 & 0xFFu);
        p[1] = (uint8_t)(v16 >> 8);
        break;

      case OS_PIXEL_FMT_RGB888:
        p[0] = b;
        p[1] = g;
        p[2] = r;
        break;

      case OS_PIXEL_FMT_BGR888:
        p[0] = r;
        p[1] = g;
        p[2] = b;
        break;

      case OS_PIXEL_FMT_XRGB8888:
      case OS_PIXEL_FMT_ARGB8888:
        p[0] = b;
        p[1] = g;
        p[2] = r;
        p[3] = 0xFFu;
        break;

      case OS_PIXEL_FMT_XBGR8888:
      case OS_PIXEL_FMT_ABGR8888:
        p[0] = r;
        p[1] = g;
        p[2] = b;
        p[3] = 0xFFu;
        break;

      case OS_PIXEL_FMT_ARGB1555:
        v16 = (uint16_t)(0x8000u |
                         (((uint16_t)r & 0xF8u) << 7) |
                         (((uint16_t)g & 0xF8u) << 2) |
                         ((uint16_t)b >> 3));
        p[0] = (uint8_t)(v16 & 0xFFu);
        p[1] = (uint8_t)(v16 >> 8);
        break;

      case OS_PIXEL_FMT_ARGB4444:
        v16 = (uint16_t)(0xF000u |
                         (((uint16_t)r & 0xF0u) << 4) |
                         ((uint16_t)g & 0xF0u) |
                         ((uint16_t)b >> 4));
        p[0] = (uint8_t)(v16 & 0xFFu);
        p[1] = (uint8_t)(v16 >> 8);
        break;

      default:
        break;
    }
}

static inline void load_pixel(const uint8_t *p, os_pixel_format fmt,
                              uint8_t *out_r, uint8_t *out_g, uint8_t *out_b)
{
  uint16_t v16;
  uint8_t r5;
  uint8_t g6;
  uint8_t g5;
  uint8_t b5;
  uint8_t r4;
  uint8_t g4;
  uint8_t b4;

  switch (fmt)
    {
      case OS_PIXEL_FMT_RGB565:
        v16 = (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
        r5 = (uint8_t)((v16 >> 11) & 0x1Fu);
        g6 = (uint8_t)((v16 >> 5) & 0x3Fu);
        b5 = (uint8_t)(v16 & 0x1Fu);
        *out_r = (uint8_t)((r5 << 3) | (r5 >> 2));
        *out_g = (uint8_t)((g6 << 2) | (g6 >> 4));
        *out_b = (uint8_t)((b5 << 3) | (b5 >> 2));
        break;

      case OS_PIXEL_FMT_RGB888:
      case OS_PIXEL_FMT_XRGB8888:
      case OS_PIXEL_FMT_ARGB8888:
        *out_b = p[0];
        *out_g = p[1];
        *out_r = p[2];
        break;

      case OS_PIXEL_FMT_BGR888:
      case OS_PIXEL_FMT_XBGR8888:
      case OS_PIXEL_FMT_ABGR8888:
        *out_r = p[0];
        *out_g = p[1];
        *out_b = p[2];
        break;

      case OS_PIXEL_FMT_ARGB1555:
        v16 = (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
        r5 = (uint8_t)((v16 >> 10) & 0x1Fu);
        g5 = (uint8_t)((v16 >> 5) & 0x1Fu);
        b5 = (uint8_t)(v16 & 0x1Fu);
        *out_r = (uint8_t)((r5 << 3) | (r5 >> 2));
        *out_g = (uint8_t)((g5 << 3) | (g5 >> 2));
        *out_b = (uint8_t)((b5 << 3) | (b5 >> 2));
        break;

      case OS_PIXEL_FMT_ARGB4444:
        v16 = (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
        r4 = (uint8_t)((v16 >> 8) & 0x0Fu);
        g4 = (uint8_t)((v16 >> 4) & 0x0Fu);
        b4 = (uint8_t)(v16 & 0x0Fu);
        *out_r = (uint8_t)((r4 << 4) | r4);
        *out_g = (uint8_t)((g4 << 4) | g4);
        *out_b = (uint8_t)((b4 << 4) | b4);
        break;

      default:
        *out_r = 0u;
        *out_g = 0u;
        *out_b = 0u;
        break;
    }
}

/* =========================================================================
 * Canonical MCU Geometry Helpers
 * =========================================================================
 */

uint32_t os_jpeg_chroma_mcu_bytes(os_jpeg_chroma chroma)
{
  switch (chroma)
    {
      case OS_JPEG_CHROMA_420:
        return 384u;
      case OS_JPEG_CHROMA_422:
        return 256u;
      case OS_JPEG_CHROMA_444:
        return 192u;
      case OS_JPEG_CHROMA_GRAY:
        return 64u;
      default:
        return 0u;
    }
}

void os_jpeg_chroma_mcu_dims(os_jpeg_chroma chroma,
                             uint32_t *out_w,
                             uint32_t *out_h)
{
  switch (chroma)
    {
      case OS_JPEG_CHROMA_420:
        *out_w = 16u;
        *out_h = 16u;
        break;
      case OS_JPEG_CHROMA_422:
        *out_w = 16u;
        *out_h = 8u;
        break;
      case OS_JPEG_CHROMA_444:
      case OS_JPEG_CHROMA_GRAY:
        *out_w = 8u;
        *out_h = 8u;
        break;
      default:
        *out_w = 0u;
        *out_h = 0u;
        break;
    }
}

/* =========================================================================
 * Decode: Canonical Planar YCbCr MCU -> Clipped RGB Surface
 * =========================================================================
 */

static void decode_one_mcu(const os_jpeg_mcu_decode_ctx *ctx,
                           const uint8_t *mcu,
                           uint32_t px_x,
                           uint32_t px_y,
                           uint32_t w,
                           uint32_t h)
{
  uint32_t bpp = os_pixel_format_bpp(ctx->dst_format);
  uint32_t ly;
  uint32_t lx;

  for (ly = 0u; ly < h; ly++)
    {
      size_t row_off = (size_t)((uint32_t)ctx->dst_y + px_y + ly) *
                       (size_t)ctx->dst_stride +
                       (size_t)((uint32_t)ctx->dst_x + px_x) * (size_t)bpp;
      uint8_t *dst_p = ctx->dst_base + row_off;

      if (ctx->chroma == OS_JPEG_CHROMA_GRAY)
        {
          const uint8_t *y_row = &mcu[ly * 8u];
          for (lx = 0u; lx < w; lx++)
            {
              uint8_t yv = y_row[lx];
              store_pixel(dst_p, ctx->dst_format, yv, yv, yv);
              dst_p += bpp;
            }
        }
      else if (ctx->chroma == OS_JPEG_CHROMA_444)
        {
          uint32_t row_idx = ly * 8u;
          for (lx = 0u; lx < w; lx++)
            {
              uint8_t r;
              uint8_t g;
              uint8_t b;
              ycbcr_to_rgb(mcu[row_idx + lx],
                           mcu[64u + row_idx + lx],
                           mcu[128u + row_idx + lx],
                           &r, &g, &b);
              store_pixel(dst_p, ctx->dst_format, r, g, b);
              dst_p += bpp;
            }
        }
      else if (ctx->chroma == OS_JPEG_CHROMA_422)
        {
          uint32_t c_row = ly * 8u;
          for (lx = 0u; lx < w; lx++)
            {
              uint32_t y_blk = (lx >= 8u) ? 64u : 0u;
              uint8_t yv = mcu[y_blk + ly * 8u + (lx & 7u)];
              uint8_t cb = mcu[128u + c_row + (lx >> 1)];
              uint8_t cr = mcu[192u + c_row + (lx >> 1)];
              uint8_t r;
              uint8_t g;
              uint8_t b;
              ycbcr_to_rgb(yv, cb, cr, &r, &g, &b);
              store_pixel(dst_p, ctx->dst_format, r, g, b);
              dst_p += bpp;
            }
        }
      else /* OS_JPEG_CHROMA_420 */
        {
          uint32_t y_row_blk = (ly >= 8u) ? 128u : 0u;
          uint32_t y_sub_row = (ly & 7u) * 8u;
          uint32_t c_row = (ly >> 1) * 8u;
          for (lx = 0u; lx < w; lx++)
            {
              uint32_t y_blk = y_row_blk + ((lx >= 8u) ? 64u : 0u);
              uint8_t yv = mcu[y_blk + y_sub_row + (lx & 7u)];
              uint8_t cb = mcu[256u + c_row + (lx >> 1)];
              uint8_t cr = mcu[320u + c_row + (lx >> 1)];
              uint8_t r;
              uint8_t g;
              uint8_t b;
              ycbcr_to_rgb(yv, cb, cr, &r, &g, &b);
              store_pixel(dst_p, ctx->dst_format, r, g, b);
              dst_p += bpp;
            }
        }
    }
}

static os_result mcu_decode_on_chunk(os_jpeg_mcu_consumer *self,
                                     const uint8_t *mcu_data,
                                     uint32_t mcu_bytes)
{
  os_jpeg_mcu_decode_ctx *ctx;
  uint32_t count;
  uint32_t i;

  if (self == NULL || (mcu_bytes > 0u && mcu_data == NULL))
    {
      return jpeg_err(OS_INVALID_ARGUMENT, OS_JPEG_ERR_HW_ERROR);
    }

  if (mcu_bytes == 0u)
    {
      return OS_RESULT_OK;
    }

  ctx = OS_CONTAINER_OF(self, os_jpeg_mcu_decode_ctx, base);
  if (ctx->mcu_bytes == 0u || (mcu_bytes % ctx->mcu_bytes) != 0u)
    {
      return jpeg_err(OS_IO_ERROR, OS_JPEG_ERR_HW_ERROR);
    }

  count = mcu_bytes / ctx->mcu_bytes;
  for (i = 0u; i < count; i++)
    {
      uint32_t px_x;
      uint32_t px_y;

      if (ctx->mcus_decoded >= ctx->total_mcus)
        {
          return jpeg_err(OS_IO_ERROR, OS_JPEG_ERR_HW_ERROR);
        }

      px_x = ctx->mcu_x * ctx->mcu_w;
      px_y = ctx->mcu_y * ctx->mcu_h;

      /* Guard strictly before subtraction to prevent unsigned underflow OOB
       * when clip_to_dst crops an image larger than the destination surface.
       */
      if (px_x < (uint32_t)ctx->copy_w && px_y < (uint32_t)ctx->copy_h)
        {
          uint32_t rem_w = (uint32_t)ctx->copy_w - px_x;
          uint32_t rem_h = (uint32_t)ctx->copy_h - px_y;
          uint32_t w = (rem_w < ctx->mcu_w) ? rem_w : ctx->mcu_w;
          uint32_t h = (rem_h < ctx->mcu_h) ? rem_h : ctx->mcu_h;

          decode_one_mcu(ctx, mcu_data + (size_t)i * (size_t)ctx->mcu_bytes,
                         px_x, px_y, w, h);
        }

      ctx->mcus_decoded++;
      ctx->mcu_x++;
      if (ctx->mcu_x >= ctx->img_mcu_cols)
        {
          ctx->mcu_x = 0u;
          ctx->mcu_y++;
        }
    }

  return OS_RESULT_OK;
}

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
                                 uint16_t copy_h)
{
  memset(ctx, 0, sizeof(*ctx));
  ctx->base.on_mcu_chunk = mcu_decode_on_chunk;
  ctx->dst_base = dst_base;
  ctx->dst_stride = dst_stride;
  ctx->dst_format = dst_format;
  ctx->chroma = chroma;
  ctx->mcu_bytes = os_jpeg_chroma_mcu_bytes(chroma);
  os_jpeg_chroma_mcu_dims(chroma, &ctx->mcu_w, &ctx->mcu_h);
  ctx->img_mcu_cols = ((uint32_t)img_w + ctx->mcu_w - 1u) / ctx->mcu_w;
  ctx->img_mcu_rows = ((uint32_t)img_h + ctx->mcu_h - 1u) / ctx->mcu_h;
  ctx->dst_x = dst_x;
  ctx->dst_y = dst_y;
  ctx->copy_w = copy_w;
  ctx->copy_h = copy_h;
  ctx->total_mcus = (uint64_t)ctx->img_mcu_cols * (uint64_t)ctx->img_mcu_rows;
}

/* =========================================================================
 * Encode: RGB Surface (with Nearest-Edge Replication) -> Canonical MCU
 * =========================================================================
 */

static inline const uint8_t *src_pixel_clamped(const os_jpeg_mcu_encode_ctx *ctx,
                                               uint32_t bpp,
                                               uint32_t img_x,
                                               uint32_t img_y)
{
  uint32_t cx = (img_x < (uint32_t)ctx->enc_w) ? img_x : ((uint32_t)ctx->enc_w - 1u);
  uint32_t cy = (img_y < (uint32_t)ctx->enc_h) ? img_y : ((uint32_t)ctx->enc_h - 1u);
  size_t off = (size_t)((uint32_t)ctx->src_y + cy) * (size_t)ctx->src_stride +
               (size_t)((uint32_t)ctx->src_x + cx) * (size_t)bpp;
  return ctx->src_base + off;
}

static void encode_one_mcu(const os_jpeg_mcu_encode_ctx *ctx,
                           uint8_t *mcu_out,
                           uint32_t px_x,
                           uint32_t px_y)
{
  uint32_t bpp = os_pixel_format_bpp(ctx->src_format);
  uint32_t ly;
  uint32_t lx;

  if (ctx->chroma == OS_JPEG_CHROMA_GRAY)
    {
      for (ly = 0u; ly < 8u; ly++)
        {
          for (lx = 0u; lx < 8u; lx++)
            {
              uint8_t r;
              uint8_t g;
              uint8_t b;
              load_pixel(src_pixel_clamped(ctx, bpp, px_x + lx, px_y + ly),
                         ctx->src_format, &r, &g, &b);
              mcu_out[ly * 8u + lx] = rgb_to_y(r, g, b);
            }
        }
    }
  else if (ctx->chroma == OS_JPEG_CHROMA_444)
    {
      for (ly = 0u; ly < 8u; ly++)
        {
          for (lx = 0u; lx < 8u; lx++)
            {
              uint8_t r;
              uint8_t g;
              uint8_t b;
              uint8_t yv;
              uint8_t cb;
              uint8_t cr;
              uint32_t idx = ly * 8u + lx;

              load_pixel(src_pixel_clamped(ctx, bpp, px_x + lx, px_y + ly),
                         ctx->src_format, &r, &g, &b);
              rgb_to_ycbcr(r, g, b, &yv, &cb, &cr);
              mcu_out[idx] = yv;
              mcu_out[64u + idx] = cb;
              mcu_out[128u + idx] = cr;
            }
        }
    }
  else if (ctx->chroma == OS_JPEG_CHROMA_422)
    {
      uint32_t cx;
      for (ly = 0u; ly < 8u; ly++)
        {
          for (cx = 0u; cx < 8u; cx++)
            {
              uint8_t r0;
              uint8_t g0;
              uint8_t b0;
              uint8_t y0;
              uint8_t cb0;
              uint8_t cr0;
              uint8_t r1;
              uint8_t g1;
              uint8_t b1;
              uint8_t y1;
              uint8_t cb1;
              uint8_t cr1;
              uint32_t x0 = cx * 2u;
              uint32_t y_blk = (cx >= 4u) ? 64u : 0u;
              uint32_t sub_x = x0 & 7u;

              load_pixel(src_pixel_clamped(ctx, bpp, px_x + x0, px_y + ly),
                         ctx->src_format, &r0, &g0, &b0);
              load_pixel(src_pixel_clamped(ctx, bpp, px_x + x0 + 1u, px_y + ly),
                         ctx->src_format, &r1, &g1, &b1);
              rgb_to_ycbcr(r0, g0, b0, &y0, &cb0, &cr0);
              rgb_to_ycbcr(r1, g1, b1, &y1, &cb1, &cr1);

              mcu_out[y_blk + ly * 8u + sub_x] = y0;
              mcu_out[y_blk + ly * 8u + sub_x + 1u] = y1;
              mcu_out[128u + ly * 8u + cx] = (uint8_t)(((uint32_t)cb0 + (uint32_t)cb1 + 1u) >> 1);
              mcu_out[192u + ly * 8u + cx] = (uint8_t)(((uint32_t)cr0 + (uint32_t)cr1 + 1u) >> 1);
            }
        }
    }
  else /* OS_JPEG_CHROMA_420 */
    {
      uint32_t cy;
      uint32_t cx;
      for (cy = 0u; cy < 8u; cy++)
        {
          uint32_t y0_px = cy * 2u;
          uint32_t y_row_blk = (cy >= 4u) ? 128u : 0u;
          uint32_t sub_y = y0_px & 7u;

          for (cx = 0u; cx < 8u; cx++)
            {
              uint32_t x0_px = cx * 2u;
              uint32_t y_blk = y_row_blk + ((cx >= 4u) ? 64u : 0u);
              uint32_t sub_x = x0_px & 7u;
              uint32_t cb_sum = 0u;
              uint32_t cr_sum = 0u;
              uint32_t dy;
              uint32_t dx;

              for (dy = 0u; dy < 2u; dy++)
                {
                  for (dx = 0u; dx < 2u; dx++)
                    {
                      uint8_t r;
                      uint8_t g;
                      uint8_t b;
                      uint8_t yv;
                      uint8_t cb;
                      uint8_t cr;

                      load_pixel(src_pixel_clamped(ctx, bpp,
                                                   px_x + x0_px + dx,
                                                   px_y + y0_px + dy),
                                 ctx->src_format, &r, &g, &b);
                      rgb_to_ycbcr(r, g, b, &yv, &cb, &cr);
                      mcu_out[y_blk + (sub_y + dy) * 8u + (sub_x + dx)] = yv;
                      cb_sum += (uint32_t)cb;
                      cr_sum += (uint32_t)cr;
                    }
                }

              mcu_out[256u + cy * 8u + cx] = (uint8_t)((cb_sum + 2u) >> 2);
              mcu_out[320u + cy * 8u + cx] = (uint8_t)((cr_sum + 2u) >> 2);
            }
        }
    }
}

static os_result mcu_encode_fill_chunk(os_jpeg_mcu_producer *self,
                                       uint8_t *mcu_buf,
                                       uint32_t cap_bytes,
                                       uint32_t *out_bytes)
{
  os_jpeg_mcu_encode_ctx *ctx;
  uint32_t max_mcus;
  uint64_t rem;
  uint32_t count;
  uint32_t i;

  if (out_bytes != NULL)
    {
      *out_bytes = 0u;
    }

  if (self == NULL || out_bytes == NULL ||
      (cap_bytes > 0u && mcu_buf == NULL))
    {
      return jpeg_err(OS_INVALID_ARGUMENT, OS_JPEG_ERR_HW_ERROR);
    }

  ctx = OS_CONTAINER_OF(self, os_jpeg_mcu_encode_ctx, base);
  if (ctx->mcus_encoded >= ctx->total_mcus)
    {
      *out_bytes = 0u;
      return OS_RESULT_OK;
    }

  if (ctx->mcu_bytes == 0u)
    {
      return jpeg_err(OS_INVALID_ARGUMENT, OS_JPEG_ERR_HW_ERROR);
    }

  max_mcus = cap_bytes / ctx->mcu_bytes;
  if (max_mcus == 0u)
    {
      return jpeg_err(OS_INVALID_ARGUMENT, OS_JPEG_ERR_HW_ERROR);
    }

  rem = ctx->total_mcus - ctx->mcus_encoded;
  count = (rem < (uint64_t)max_mcus) ? (uint32_t)rem : max_mcus;

  for (i = 0u; i < count; i++)
    {
      uint32_t px_x = ctx->mcu_x * ctx->mcu_w;
      uint32_t px_y = ctx->mcu_y * ctx->mcu_h;

      encode_one_mcu(ctx, mcu_buf + (size_t)i * (size_t)ctx->mcu_bytes,
                     px_x, px_y);

      ctx->mcus_encoded++;
      ctx->mcu_x++;
      if (ctx->mcu_x >= ctx->img_mcu_cols)
        {
          ctx->mcu_x = 0u;
          ctx->mcu_y++;
        }
    }

  *out_bytes = count * ctx->mcu_bytes;
  return OS_RESULT_OK;
}

void os_jpeg_mcu_encode_ctx_init(os_jpeg_mcu_encode_ctx *ctx,
                                 const uint8_t *src_base,
                                 uint32_t src_stride,
                                 os_pixel_format src_format,
                                 os_jpeg_chroma chroma,
                                 uint16_t src_x,
                                 uint16_t src_y,
                                 uint16_t enc_w,
                                 uint16_t enc_h)
{
  memset(ctx, 0, sizeof(*ctx));
  ctx->base.fill_mcu_chunk = mcu_encode_fill_chunk;
  ctx->src_base = src_base;
  ctx->src_stride = src_stride;
  ctx->src_format = src_format;
  ctx->chroma = chroma;
  ctx->mcu_bytes = os_jpeg_chroma_mcu_bytes(chroma);
  os_jpeg_chroma_mcu_dims(chroma, &ctx->mcu_w, &ctx->mcu_h);
  ctx->img_mcu_cols = ((uint32_t)enc_w + ctx->mcu_w - 1u) / ctx->mcu_w;
  ctx->img_mcu_rows = ((uint32_t)enc_h + ctx->mcu_h - 1u) / ctx->mcu_h;
  ctx->src_x = src_x;
  ctx->src_y = src_y;
  ctx->enc_w = enc_w;
  ctx->enc_h = enc_h;
  ctx->total_mcus = (uint64_t)ctx->img_mcu_cols * (uint64_t)ctx->img_mcu_rows;
}
