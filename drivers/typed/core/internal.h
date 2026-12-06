#ifndef __DRIVERS_TYPED_CORE_INTERNAL_H
#define __DRIVERS_TYPED_CORE_INTERNAL_H

#include <nuttx/irq.h>
#include <nuttx/mutex.h>
#include <nuttx/semaphore.h>
#include <nuttx/spinlock.h>
#include <nuttx/typed/backend/sync.h>
#include <nuttx/typed/types.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

static inline os_result os_typed_res(uint16_t code,
                                     uint8_t domain,
                                     uint8_t flags,
                                     uint32_t detail)
{
  os_result r;
  r.code = code;
  r.domain = domain;
  r.flags = flags;
  r.detail = detail;
  return r;
}

static inline os_result os_core_res(uint16_t code)
{
  return os_typed_res(code, OS_DOMAIN_CORE, 0u, 0u);
}

static inline os_result os_plat_res(uint16_t code)
{
  return os_typed_res(code, OS_DOMAIN_PLATFORM, 0u, 0u);
}

static inline uint16_t os_handle_next_gen(uint16_t gen)
{
  uint16_t next = (uint16_t)(gen + 1u);
  return next == 0u ? 1u : next;
}

static inline uint32_t os_handle_pack(uint16_t slot, uint16_t gen)
{
  if (gen == 0u)
    {
      return 0u;
    }

  return ((uint32_t)gen << 16) | (uint32_t)slot;
}

static inline bool os_handle_unpack(uint32_t raw,
                                    uint16_t *out_slot,
                                    uint16_t *out_gen)
{
  uint16_t gen = (uint16_t)(raw >> 16);
  if (raw == 0u || gen == 0u || out_slot == NULL || out_gen == NULL)
    {
      return false;
    }

  *out_slot = (uint16_t)(raw & 0xFFFFu);
  *out_gen = gen;
  return true;
}

static inline os_result os_typed_norm_res(os_result res, uint8_t domain)
{
  if (res.code != OS_OK && res.domain == 0u)
    {
      res.domain = domain;
    }

  return res;
}

static inline uint32_t os_typed_sat_add_u32(uint32_t a, uint32_t b)
{
  return (b > UINT32_MAX - a) ? UINT32_MAX : (a + b);
}

bool os_typed_irqs_disabled(void);
void *os_typed_malloc(size_t size);
void *os_typed_zalloc(size_t size);
void os_typed_free(void *ptr);
uint32_t os_typed_dma_align_bytes(void);
void os_typed_sem_post_n(sem_t *sem, uint32_t count);
bool os_typed_ascii_ieq(const char *a, const char *b);
uint32_t os_typed_crc32_ieee_update(uint32_t crc,
                                    const uint8_t *data,
                                    size_t len);
uint32_t os_typed_crc32_ieee(const uint8_t *data, size_t len);

void os_platform_set_console_boot_clock_hold(bool enable);
void os_platform_release_console_boot_clock(void);
void os_platform_reset(void);

#endif /* __DRIVERS_TYPED_CORE_INTERNAL_H */
