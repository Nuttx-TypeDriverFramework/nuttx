#ifndef __INCLUDE_NUTTX_TYPED_SPI_H
#define __INCLUDE_NUTTX_TYPED_SPI_H

#include <nuttx/typed/types.h>
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

struct os_device_desc;

typedef struct os_spi
{
  uint32_t v;
} os_spi;

_Static_assert(sizeof(os_spi) == 4u,
               "os_spi handle must be 4 bytes");

#define OS_SPI_INVALID ((os_spi){ 0u })

typedef struct os_spi_alias
{
  const char *name;
  bool optional;
} os_spi_alias;

typedef enum os_spi_mode
{
  OS_SPI_MODE_0 = 0u,
  OS_SPI_MODE_1 = 1u,
  OS_SPI_MODE_2 = 2u,
  OS_SPI_MODE_3 = 3u
} os_spi_mode;

#define OS_SPI_CS_NONE UINT32_MAX

typedef struct os_spi_slave_config
{
  uint32_t cs_id;
  uint32_t max_hz;
  os_spi_mode mode;
  uint8_t bits_per_word;
  bool lsb_first;
} os_spi_slave_config;

typedef struct os_spi_transfer_desc
{
  const uint8_t *tx_buf;
  uint8_t *rx_buf;
  uint32_t len;
  bool keep_cs_active;
} os_spi_transfer_desc;

typedef struct os_spi_info
{
  uint32_t bus_max_hz;
  uint32_t max_hz;
  uint32_t cs_id;
  os_spi_mode mode;
  uint8_t bits_per_word;
  bool lsb_first;
} os_spi_info;

typedef struct os_spi_state
{
  uint64_t tx_bytes;
  uint64_t rx_bytes;
  uint32_t transfers;
  uint32_t error_count;
  uint32_t actual_hz;
  uint32_t active_sessions;
  bool busy;
  bool open;
} os_spi_state;

os_result os_spi_open(const os_spi_alias *alias,
                      const os_spi_slave_config *slave,
                      os_spi *out);
os_result os_spi_open_path(const char *path,
                           const os_spi_slave_config *slave,
                           os_spi *out);
os_result os_spi_open_device(const struct os_device_desc *bus_dev,
                             const os_spi_slave_config *slave,
                             os_spi *out);
os_result os_spi_close(os_spi spi, os_deadline deadline);
os_result os_spi_get_info(os_spi spi, os_spi_info *out);
os_result os_spi_get_state(os_spi spi, os_spi_state *out);

os_result os_spi_transfer(os_spi spi,
                          const uint8_t *tx_buf,
                          uint8_t *rx_buf,
                          uint32_t len,
                          os_deadline deadline);

os_result os_spi_transfer_seq(os_spi spi,
                              const os_spi_transfer_desc *segs,
                              uint32_t seg_count,
                              os_deadline deadline);

os_result os_spi_send(os_spi spi,
                      const uint8_t *tx_buf,
                      uint32_t len,
                      os_deadline deadline);

os_result os_spi_recv(os_spi spi,
                      uint8_t *rx_buf,
                      uint32_t len,
                      os_deadline deadline);

os_result os_spi_abort(os_spi spi);

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_SPI_H */
