#ifndef __INCLUDE_NUTTX_TYPED_I2C_H
#define __INCLUDE_NUTTX_TYPED_I2C_H

#include <nuttx/typed/types.h>
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

struct os_device_desc;

typedef struct os_i2c
{
  uint32_t v;
} os_i2c;

_Static_assert(sizeof(os_i2c) == 4u, "os_i2c handle must be 4 bytes");
#define OS_I2C_INVALID ((os_i2c){ 0u })

typedef struct os_i2c_alias
{
  const char *name;
  bool optional;
} os_i2c_alias;

typedef struct os_i2c_slave_config
{
  uint16_t addr; /* 7-bit slave address 0x08..0x77 (unshifted) */
} os_i2c_slave_config;

typedef enum os_i2c_msg_dir
{
  OS_I2C_DIR_WRITE = 0u,
  OS_I2C_DIR_READ  = 1u
} os_i2c_msg_dir;

typedef enum os_i2c_msg_flags
{
  OS_I2C_MSG_NONE     = 0u,
  OS_I2C_MSG_NO_START = 1u << 0,
  OS_I2C_MSG_STOP     = 1u << 1
} os_i2c_msg_flags;

typedef struct os_i2c_msg
{
  os_i2c_msg_dir dir;
  uint32_t flags;
  const uint8_t *tx_buf;
  uint8_t *rx_buf;
  uint32_t len;
} os_i2c_msg;

typedef enum os_i2c_error_detail
{
  OS_I2C_ERR_NONE                  = 0u,
  OS_I2C_ERR_NACK_ADDR             = 1u,
  OS_I2C_ERR_NACK_DATA             = 2u,
  OS_I2C_ERR_ARBITRATION_LOST      = 3u,
  OS_I2C_ERR_BUS_ERROR             = 4u,
  OS_I2C_ERR_OVERRUN               = 5u,
  OS_I2C_ERR_BUS_STUCK             = 6u,
  OS_I2C_ERR_CLOCK_STRETCH_TIMEOUT = 7u,
  OS_I2C_ERR_DMA                   = 8u
} os_i2c_error_detail;

static inline os_i2c_error_detail os_i2c_result_detail(os_result res)
{
  return res.domain == OS_DOMAIN_I2C
             ? (os_i2c_error_detail)res.detail
             : OS_I2C_ERR_NONE;
}

typedef struct os_i2c_info
{
  uint32_t speed_hz;
  uint16_t addr;
  bool auto_recover;
} os_i2c_info;

typedef struct os_i2c_state
{
  uint32_t tx_count;
  uint32_t nack_addr_count;
  uint32_t nack_data_count;
  uint32_t arlo_count;
  uint32_t berr_count;
  uint32_t timeout_count;
  uint32_t recover_count;
  bool bus_busy;
} os_i2c_state;

/* Lifecycle */

os_result os_i2c_open(const os_i2c_alias *alias,
                      const os_i2c_slave_config *slave,
                      os_i2c *out);
os_result os_i2c_open_path(const char *path,
                           const os_i2c_slave_config *slave,
                           os_i2c *out);
os_result os_i2c_open_device(const struct os_device_desc *bus_dev,
                             const os_i2c_slave_config *slave,
                             os_i2c *out);
os_result os_i2c_close(os_i2c i2c, os_deadline deadline);

/* Transactions */

os_result os_i2c_probe(os_i2c i2c, os_deadline deadline);
os_result os_i2c_write(os_i2c i2c,
                       const uint8_t *tx_buf,
                       uint32_t len,
                       os_deadline deadline);
os_result os_i2c_read(os_i2c i2c,
                      uint8_t *rx_buf,
                      uint32_t len,
                      os_deadline deadline);
os_result os_i2c_write_read(os_i2c i2c,
                            const uint8_t *tx_buf,
                            uint32_t tx_len,
                            uint8_t *rx_buf,
                            uint32_t rx_len,
                            os_deadline deadline);
os_result os_i2c_transfer(os_i2c i2c,
                          const os_i2c_msg *msgs,
                          uint32_t msg_count,
                          os_deadline deadline);

/* Recovery, control, and diagnostics */

os_result os_i2c_recover_bus(os_i2c i2c, os_deadline deadline);
os_result os_i2c_abort(os_i2c i2c);
os_result os_i2c_get_info(os_i2c i2c, os_i2c_info *out);
os_result os_i2c_get_state(os_i2c i2c, os_i2c_state *out);

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_I2C_H */
