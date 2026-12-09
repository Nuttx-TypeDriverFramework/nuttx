#ifdef __NuttX__
#  include <nuttx/config.h>
#endif

#include <drivers/typed/jpeg/jpeg_internal.h>
#include <string.h>

static inline uint16_t read_be16(const uint8_t *p)
{
  return (uint16_t)(((uint16_t)p[0] << 8) | (uint16_t)p[1]);
}

static os_result parse_dqt(const uint8_t *seg,
                           uint16_t seg_len,
                           os_jpeg_parsed_header *out)
{
  size_t off = 2u;

  if (seg_len == 2u)
    {
      return jpeg_err(OS_INVALID_ARGUMENT, OS_JPEG_ERR_BAD_HEADER);
    }

  while (off < (size_t)seg_len)
    {
      uint8_t pq_tq = seg[off];
      uint8_t pq = (uint8_t)(pq_tq >> 4);
      uint8_t tq = (uint8_t)(pq_tq & 0x0Fu);
      size_t tbl_len = (pq == 0u) ? 65u : 129u;

      if (pq > 1u || tq > 3u || tbl_len > (size_t)seg_len - off)
        {
          return jpeg_err(OS_INVALID_ARGUMENT, OS_JPEG_ERR_BAD_HEADER);
        }

      if (pq != 0u)
        {
          out->has_16bit_dqt = true;
        }

      off += tbl_len;
    }

  out->info.has_dqt = true;
  return OS_RESULT_OK;
}

static os_result parse_dht(const uint8_t *seg,
                           uint16_t seg_len,
                           os_jpeg_parsed_header *out)
{
  size_t off = 2u;

  if (seg_len == 2u)
    {
      return jpeg_err(OS_INVALID_ARGUMENT, OS_JPEG_ERR_BAD_HEADER);
    }

  while (off < (size_t)seg_len)
    {
      uint8_t tc_th = seg[off];
      uint8_t tc = (uint8_t)(tc_th >> 4);
      uint8_t th = (uint8_t)(tc_th & 0x0Fu);
      uint32_t sym_sum = 0u;
      uint32_t k;

      if (tc > 1u || th > 3u || 17u > (size_t)seg_len - off)
        {
          return jpeg_err(OS_INVALID_ARGUMENT, OS_JPEG_ERR_BAD_HEADER);
        }

      for (k = 0u; k < 16u; k++)
        {
          sym_sum += (uint32_t)seg[off + 1u + k];
        }

      if (sym_sum > 256u || (17u + (size_t)sym_sum) > (size_t)seg_len - off)
        {
          return jpeg_err(OS_INVALID_ARGUMENT, OS_JPEG_ERR_BAD_HEADER);
        }

      off += 17u + (size_t)sym_sum;
    }

  out->info.has_dht = true;
  return OS_RESULT_OK;
}

static os_result parse_sof(uint8_t marker,
                           const uint8_t *seg,
                           uint16_t seg_len,
                           size_t seg_pos,
                           bool *seen_sof,
                           size_t *sof_comp_pos,
                           uint8_t *sof_comp_count,
                           os_jpeg_parsed_header *out)
{
  uint8_t prec;
  uint16_t height;
  uint16_t width;
  uint8_t nf;
  uint8_t hs[3] = { 0u, 0u, 0u };
  uint8_t vs[3] = { 0u, 0u, 0u };
  uint32_t i;
  uint32_t j;

  if (*seen_sof || seg_len < 8u)
    {
      return jpeg_err(OS_INVALID_ARGUMENT, OS_JPEG_ERR_BAD_HEADER);
    }

  prec = seg[2];
  height = read_be16(&seg[3]);
  width = read_be16(&seg[5]);
  nf = seg[7];

  if (nf == 0u || (uint32_t)seg_len != 8u + 3u * (uint32_t)nf)
    {
      return jpeg_err(OS_INVALID_ARGUMENT, OS_JPEG_ERR_BAD_HEADER);
    }

  if (width == 0u || height == 0u)
    {
      return jpeg_err(OS_INVALID_ARGUMENT,
                      (height == 0u && width > 0u)
                        ? OS_JPEG_ERR_UNSUPPORTED_SOF
                        : OS_JPEG_ERR_BAD_HEADER);
    }

  for (i = 0u; i < (uint32_t)nf; i++)
    {
      const uint8_t *comp = &seg[8u + 3u * i];
      uint8_t cid = comp[0];
      uint8_t hi = (uint8_t)(comp[1] >> 4);
      uint8_t vi = (uint8_t)(comp[1] & 0x0Fu);
      uint8_t tq = comp[2];

      if (hi < 1u || hi > 4u || vi < 1u || vi > 4u || tq > 3u)
        {
          return jpeg_err(OS_INVALID_ARGUMENT, OS_JPEG_ERR_BAD_HEADER);
        }

      for (j = 0u; j < i; j++)
        {
          if (seg[8u + 3u * j] == cid)
            {
              return jpeg_err(OS_INVALID_ARGUMENT, OS_JPEG_ERR_BAD_HEADER);
            }
        }

      if (i < 3u)
        {
          hs[i] = hi;
          vs[i] = vi;
        }
    }

  if (nf == 3u &&
      seg[8] == (uint8_t)'R' &&
      seg[11] == (uint8_t)'G' &&
      seg[14] == (uint8_t)'B')
    {
      out->rgb_component_ids = true;
    }

  out->info.precision_bits = prec;
  out->info.height = height;
  out->info.width = width;
  out->info.components = nf;
  out->info.sof_marker = marker;
  out->info.progressive = (marker == 0xC2u || marker == 0xC6u ||
                           marker == 0xCAu || marker == 0xCEu);

  if (nf == 1u && hs[0] == 1u && vs[0] == 1u)
    {
      out->info.chroma = OS_JPEG_CHROMA_GRAY;
    }
  else if (nf == 3u &&
           hs[1] == 1u && vs[1] == 1u &&
           hs[2] == 1u && vs[2] == 1u)
    {
      if (hs[0] == 2u && vs[0] == 2u)
        {
          out->info.chroma = OS_JPEG_CHROMA_420;
        }
      else if (hs[0] == 2u && vs[0] == 1u)
        {
          out->info.chroma = OS_JPEG_CHROMA_422;
        }
      else if (hs[0] == 1u && vs[0] == 1u)
        {
          out->info.chroma = OS_JPEG_CHROMA_444;
        }
      else
        {
          out->info.chroma = OS_JPEG_CHROMA_DEFAULT;
        }
    }
  else
    {
      out->info.chroma = OS_JPEG_CHROMA_DEFAULT;
    }

  *sof_comp_pos = seg_pos + 8u;
  *sof_comp_count = nf;
  *seen_sof = true;
  return OS_RESULT_OK;
}

static os_result parse_sos(const uint8_t *src,
                           size_t src_len,
                           size_t marker_pos,
                           size_t seg_pos,
                           uint16_t seg_len,
                           bool seen_sof,
                           size_t sof_comp_pos,
                           uint8_t sof_comp_count,
                           os_jpeg_parsed_header *out)
{
  const uint8_t *seg = &src[seg_pos];
  uint8_t ns;
  uint8_t ss;
  uint8_t se;
  uint8_t ah_al;
  uint8_t seen_cs[4] = { 0u, 0u, 0u, 0u };
  bool all_tables_baseline = true;
  uint32_t i;
  uint32_t j;

  if (!seen_sof || seg_len < 8u)
    {
      return jpeg_err(OS_INVALID_ARGUMENT, OS_JPEG_ERR_BAD_HEADER);
    }

  ns = seg[2];
  if (ns < 1u || ns > 4u || (uint32_t)seg_len != 6u + 2u * (uint32_t)ns)
    {
      return jpeg_err(OS_INVALID_ARGUMENT, OS_JPEG_ERR_BAD_HEADER);
    }

  /* At least 1 byte of entropy-coded payload must follow SOS header. */
  if ((size_t)seg_len >= src_len - seg_pos)
    {
      return jpeg_err(OS_INVALID_ARGUMENT, OS_JPEG_ERR_TRUNCATED);
    }

  for (i = 0u; i < (uint32_t)ns; i++)
    {
      uint8_t cs = seg[3u + 2u * i];
      uint8_t td_ta = seg[4u + 2u * i];
      uint8_t td = (uint8_t)(td_ta >> 4);
      uint8_t ta = (uint8_t)(td_ta & 0x0Fu);
      bool found = false;

      if (td > 3u || ta > 3u)
        {
          return jpeg_err(OS_INVALID_ARGUMENT, OS_JPEG_ERR_BAD_HEADER);
        }

      for (j = 0u; j < i; j++)
        {
          if (seen_cs[j] == cs)
            {
              return jpeg_err(OS_INVALID_ARGUMENT, OS_JPEG_ERR_BAD_HEADER);
            }
        }

      for (j = 0u; j < (uint32_t)sof_comp_count; j++)
        {
          if (src[sof_comp_pos + 3u * j] == cs)
            {
              found = true;
              break;
            }
        }

      if (!found)
        {
          return jpeg_err(OS_INVALID_ARGUMENT, OS_JPEG_ERR_BAD_HEADER);
        }

      seen_cs[i] = cs;
      if (td > 1u || ta > 1u)
        {
          all_tables_baseline = false;
        }
    }

  ss = seg[seg_len - 3u];
  se = seg[seg_len - 2u];
  ah_al = seg[seg_len - 1u];

  out->sos_offset = marker_pos;
  out->single_scan_baseline_ok =
    (ns == out->info.components) &&
    (ss == 0u) && (se == 63u) && (ah_al == 0u) &&
    all_tables_baseline;
  return OS_RESULT_OK;
}

bool os_jpeg_chroma_supported_by_caps(os_jpeg_chroma chroma, uint32_t caps)
{
  static const uint32_t k_chroma_caps[] =
  {
    [OS_JPEG_CHROMA_DEFAULT] = 0u,
    [OS_JPEG_CHROMA_420]     = OS_JPEG_CAP_CHROMA_420,
    [OS_JPEG_CHROMA_422]     = OS_JPEG_CAP_CHROMA_422,
    [OS_JPEG_CHROMA_444]     = OS_JPEG_CAP_CHROMA_444,
    [OS_JPEG_CHROMA_GRAY]    = OS_JPEG_CAP_CHROMA_GRAY
  };

  if ((unsigned)chroma < (unsigned)OS_JPEG_CHROMA_420 ||
      (unsigned)chroma > (unsigned)OS_JPEG_CHROMA_GRAY)
    {
      return false;
    }

  return (caps & k_chroma_caps[chroma]) != 0u;
}

os_result os_jpeg_parse_header(const uint8_t *src,
                               size_t src_len,
                               const os_jpeg_info *dev_info,
                               os_jpeg_parsed_header *out)
{
  size_t pos = 2u;
  size_t sof_comp_pos = 0u;
  uint8_t sof_comp_count = 0u;
  bool seen_sof = false;
  bool seen_sos = false;
  uint32_t caps;
  bool sof_and_scan_ok;

  if (out != NULL)
    {
      memset(out, 0, sizeof(*out));
    }

  if (src == NULL || dev_info == NULL || out == NULL)
    {
      return jpeg_res(OS_INVALID_ARGUMENT);
    }

  if (src_len < 4u || src[0] != 0xFFu || src[1] != 0xD8u)
    {
      return jpeg_err(OS_INVALID_ARGUMENT, OS_JPEG_ERR_BAD_HEADER);
    }

  while (pos < src_len)
    {
      size_t marker_pos = pos;
      uint8_t marker;
      uint16_t seg_len;
      const uint8_t *seg;
      os_result res;

      if (src[pos] != 0xFFu)
        {
          return jpeg_err(OS_INVALID_ARGUMENT, OS_JPEG_ERR_BAD_HEADER);
        }

      while (pos < src_len && src[pos] == 0xFFu)
        {
          pos++;
        }

      if (pos >= src_len)
        {
          return jpeg_err(OS_INVALID_ARGUMENT, OS_JPEG_ERR_TRUNCATED);
        }

      marker = src[pos++];

      /* 0xFF 0x00 is only valid inside entropy-coded data; duplicate SOI or
       * premature EOI before SOS is malformed.
       */
      if (marker == 0x00u || marker == 0xD8u || marker == 0xD9u)
        {
          return jpeg_err(OS_INVALID_ARGUMENT, OS_JPEG_ERR_BAD_HEADER);
        }

      /* Standalone 2-byte markers without length field (TEM, RST0..RST7). */
      if (marker == 0x01u || (marker >= 0xD0u && marker <= 0xD7u))
        {
          continue;
        }

      if (src_len - pos < 2u)
        {
          return jpeg_err(OS_INVALID_ARGUMENT, OS_JPEG_ERR_TRUNCATED);
        }

      seg = &src[pos];
      seg_len = read_be16(seg);
      if (seg_len < 2u)
        {
          return jpeg_err(OS_INVALID_ARGUMENT, OS_JPEG_ERR_BAD_HEADER);
        }

      if ((size_t)seg_len > src_len - pos)
        {
          return jpeg_err(OS_INVALID_ARGUMENT, OS_JPEG_ERR_TRUNCATED);
        }

      if (marker == 0xE0u)
        {
          if (seg_len >= 7u &&
              seg[2] == (uint8_t)'J' && seg[3] == (uint8_t)'F' &&
              seg[4] == (uint8_t)'I' && seg[5] == (uint8_t)'F' &&
              seg[6] == 0u)
            {
              out->info.has_jfif = true;
            }
        }
      else if (marker == 0xE1u)
        {
          if (seg_len >= 8u &&
              seg[2] == (uint8_t)'E' && seg[3] == (uint8_t)'x' &&
              seg[4] == (uint8_t)'i' && seg[5] == (uint8_t)'f' &&
              seg[6] == 0u && seg[7] == 0u)
            {
              out->info.has_exif = true;
            }
        }
      else if (marker == 0xEEu)
        {
          if (seg_len >= 14u &&
              seg[2] == (uint8_t)'A' && seg[3] == (uint8_t)'d' &&
              seg[4] == (uint8_t)'o' && seg[5] == (uint8_t)'b' &&
              seg[6] == (uint8_t)'e' && seg[13] == 0u)
            {
              out->adobe_rgb_or_cmyk = true;
            }
        }
      else if (marker == 0xDBu)
        {
          res = parse_dqt(seg, seg_len, out);
          if (res.code != OS_OK)
            {
              return res;
            }
        }
      else if (marker == 0xC4u)
        {
          res = parse_dht(seg, seg_len, out);
          if (res.code != OS_OK)
            {
              return res;
            }
        }
      else if (marker == 0xDDu)
        {
          if (seg_len != 4u)
            {
              return jpeg_err(OS_INVALID_ARGUMENT, OS_JPEG_ERR_BAD_HEADER);
            }
          out->info.restart_interval = read_be16(&seg[2]);
        }
      else if (marker >= 0xC0u && marker <= 0xCFu &&
               marker != 0xC4u && marker != 0xC8u && marker != 0xCCu)
        {
          res = parse_sof(marker, seg, seg_len, pos, &seen_sof,
                          &sof_comp_pos, &sof_comp_count, out);
          if (res.code != OS_OK)
            {
              return res;
            }
        }
      else if (marker == 0xDAu)
        {
          res = parse_sos(src, src_len, marker_pos, pos, seg_len,
                          seen_sof, sof_comp_pos, sof_comp_count, out);
          if (res.code != OS_OK)
            {
              return res;
            }
          seen_sos = true;
          break;
        }

      pos += (size_t)seg_len;
    }

  if (!seen_sos)
    {
      return jpeg_err(OS_INVALID_ARGUMENT, OS_JPEG_ERR_TRUNCATED);
    }

  caps = dev_info->caps;
  sof_and_scan_ok =
    ((out->info.sof_marker == 0xC0u && out->single_scan_baseline_ok) ||
     (out->info.progressive && ((caps & OS_JPEG_CAP_PROGRESSIVE_DEC) != 0u)));

  out->info.hw_decodable =
    ((caps & OS_JPEG_CAP_DECODE) != 0u) &&
    sof_and_scan_ok &&
    (out->info.precision_bits == 8u) &&
    out->info.has_dqt &&
    !out->has_16bit_dqt &&
    (out->info.has_dht || ((caps & OS_JPEG_CAP_MJPEG_AUTO_DHT) != 0u)) &&
    !out->adobe_rgb_or_cmyk &&
    !out->rgb_component_ids &&
    os_jpeg_chroma_supported_by_caps(out->info.chroma, caps) &&
    (out->info.width <= dev_info->max_width) &&
    (out->info.height <= dev_info->max_height) &&
    ((out->info.restart_interval == 0u) ||
     ((caps & OS_JPEG_CAP_RESTART_MARKERS) != 0u));

  return OS_RESULT_OK;
}
