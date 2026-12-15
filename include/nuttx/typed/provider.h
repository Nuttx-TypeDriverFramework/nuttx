#ifndef __INCLUDE_NUTTX_TYPED_PROVIDER_H
#define __INCLUDE_NUTTX_TYPED_PROVIDER_H

#include <nuttx/typed/types.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum os_resource_kind
{
  OS_RESOURCE_CLOCK = 0u,
  OS_RESOURCE_PIN   = 1u,
  OS_RESOURCE_IRQ   = 2u,
  OS_RESOURCE_DMA   = 3u
} os_resource_kind;

typedef struct os_provider
{
  const char *symbol;
  os_resource_kind kind;
  size_t config_size;
  size_t config_align;
} os_provider;

typedef struct os_resource
{
  os_resource_kind kind;
  const os_provider *provider;
  const uint8_t *config;
  uint32_t config_size;
} os_resource;

typedef struct os_clock_provider
{
  os_provider base;
  os_result (*enable)(const struct os_clock_provider *self, const uint8_t *config);
  os_result (*disable)(const struct os_clock_provider *self, const uint8_t *config);
  os_result (*get_rate_hz)(const struct os_clock_provider *self,
                           const uint8_t *config,
                           uint64_t *out_hz);
} os_clock_provider;

typedef struct os_pin_provider
{
  os_provider base;
  os_result (*apply)(const struct os_pin_provider *self, const uint8_t *config);
  os_result (*release)(const struct os_pin_provider *self, const uint8_t *config);
} os_pin_provider;

typedef struct os_irq_listener
{
  void (*on_irq)(struct os_irq_listener *self);
} os_irq_listener;

typedef struct os_irq_provider
{
  os_provider base;
  os_result (*enable)(const struct os_irq_provider *self, const uint8_t *config);
  /* Disable IRQ delivery; MUST be idempotent on already-disabled IRQs. */
  os_result (*disable)(const struct os_irq_provider *self, const uint8_t *config);
  /* Attach IRQ listener; passing listener == NULL detaches the handler. */
  os_result (*attach)(const struct os_irq_provider *self,
                      const uint8_t *config,
                      os_irq_listener *listener);
  /* Thread-only: wait until every CPU executing an attached listener for this
   * IRQ that entered prior to this call has exited. Mandatory (non-NULL) when
   * CONFIG_SMP=y; NULL permitted on UP. MUST be safe to call BOTH after
   * disable() (teardown) AND while the IRQ remains enabled (live sub-source
   * abort such as UART tx_abort/rx_stop or USB ep_abort): MUST NOT mask/disable
   * the IRQ or assert disabled state, and MUST NOT livelock under continuous
   * unrelated interrupts on the same IRQ line.
   */
  os_result (*synchronize)(const struct os_irq_provider *self,
                           const uint8_t *config);
} os_irq_provider;

typedef struct os_dma_token
{
  const os_provider *provider;
  uint32_t slot;
} os_dma_token;

typedef struct os_dma_provider
{
  os_provider base;
  os_result (*reserve)(const struct os_dma_provider *self,
                       const uint8_t *config,
                       os_dma_token *out_token);
  os_result (*release)(const struct os_dma_provider *self,
                       const os_dma_token *token);
} os_dma_provider;

#define OS_PROVIDER_CONFIG_TYPE(sym, cfg_type) \
  typedef cfg_type sym##_config_t

#define OS_CLOCK_PROVIDER_DECLARE(sym, cfg_type) \
  OS_PROVIDER_CONFIG_TYPE(sym, cfg_type); \
  extern const os_clock_provider sym

#define OS_PIN_PROVIDER_DECLARE(sym, cfg_type) \
  OS_PROVIDER_CONFIG_TYPE(sym, cfg_type); \
  extern const os_pin_provider sym

#define OS_IRQ_PROVIDER_DECLARE(sym, cfg_type) \
  OS_PROVIDER_CONFIG_TYPE(sym, cfg_type); \
  extern const os_irq_provider sym

#define OS_DMA_PROVIDER_DECLARE(sym, cfg_type) \
  OS_PROVIDER_CONFIG_TYPE(sym, cfg_type); \
  extern const os_dma_provider sym

#define OS_CLOCK_PROVIDER(sym, cfg_type, enable_fn, disable_fn, rate_fn) \
  static os_result _os_clk_en_##sym(const os_clock_provider *self, const uint8_t *raw) \
  { \
    (void)self; \
    return enable_fn((const cfg_type *)(uintptr_t)raw); \
  } \
  static os_result _os_clk_dis_##sym(const os_clock_provider *self, const uint8_t *raw) \
  { \
    (void)self; \
    return disable_fn((const cfg_type *)(uintptr_t)raw); \
  } \
  static os_result _os_clk_rate_##sym(const os_clock_provider *self, \
                                      const uint8_t *raw, uint64_t *out_hz) \
  { \
    (void)self; \
    return rate_fn((const cfg_type *)(uintptr_t)raw, out_hz); \
  } \
  const os_clock_provider sym = \
  { \
    .base = { #sym, OS_RESOURCE_CLOCK, sizeof(cfg_type), _Alignof(cfg_type) }, \
    .enable = _os_clk_en_##sym, \
    .disable = _os_clk_dis_##sym, \
    .get_rate_hz = _os_clk_rate_##sym \
  }

#define OS_PIN_PROVIDER(sym, cfg_type, apply_fn, release_fn) \
  static os_result _os_pin_apply_##sym(const os_pin_provider *self, const uint8_t *raw) \
  { \
    (void)self; \
    return apply_fn((const cfg_type *)(uintptr_t)raw); \
  } \
  static os_result _os_pin_rel_##sym(const os_pin_provider *self, const uint8_t *raw) \
  { \
    (void)self; \
    return release_fn((const cfg_type *)(uintptr_t)raw); \
  } \
  const os_pin_provider sym = \
  { \
    .base = { #sym, OS_RESOURCE_PIN, sizeof(cfg_type), _Alignof(cfg_type) }, \
    .apply = _os_pin_apply_##sym, \
    .release = _os_pin_rel_##sym \
  }

/* UP-only 5-arg IRQ provider macro (sets .synchronize = NULL; rejected with
 * OS_UNSUPPORTED on CONFIG_SMP=y). Use OS_IRQ_PROVIDER_SMP for SMP providers.
 */
#define OS_IRQ_PROVIDER(sym, cfg_type, enable_fn, disable_fn, attach_fn) \
  static os_result _os_irq_en_##sym(const os_irq_provider *self, const uint8_t *raw) \
  { \
    (void)self; \
    return enable_fn((const cfg_type *)(uintptr_t)raw); \
  } \
  static os_result _os_irq_dis_##sym(const os_irq_provider *self, const uint8_t *raw) \
  { \
    (void)self; \
    return disable_fn((const cfg_type *)(uintptr_t)raw); \
  } \
  static os_result _os_irq_att_##sym(const os_irq_provider *self, \
                                     const uint8_t *raw, os_irq_listener *listener) \
  { \
    (void)self; \
    return attach_fn((const cfg_type *)(uintptr_t)raw, listener); \
  } \
  const os_irq_provider sym = \
  { \
    .base = { #sym, OS_RESOURCE_IRQ, sizeof(cfg_type), _Alignof(cfg_type) }, \
    .enable = _os_irq_en_##sym, \
    .disable = _os_irq_dis_##sym, \
    .attach = _os_irq_att_##sym, \
    .synchronize = NULL \
  }

/* SMP-capable 6-arg IRQ provider macro binding non-NULL synchronize callback. */
#define OS_IRQ_PROVIDER_SMP(sym, cfg_type, enable_fn, disable_fn, attach_fn, sync_fn) \
  static os_result _os_irq_en_##sym(const os_irq_provider *self, const uint8_t *raw) \
  { \
    (void)self; \
    return enable_fn((const cfg_type *)(uintptr_t)raw); \
  } \
  static os_result _os_irq_dis_##sym(const os_irq_provider *self, const uint8_t *raw) \
  { \
    (void)self; \
    return disable_fn((const cfg_type *)(uintptr_t)raw); \
  } \
  static os_result _os_irq_att_##sym(const os_irq_provider *self, \
                                     const uint8_t *raw, os_irq_listener *listener) \
  { \
    (void)self; \
    return attach_fn((const cfg_type *)(uintptr_t)raw, listener); \
  } \
  static os_result _os_irq_sync_##sym(const os_irq_provider *self, const uint8_t *raw) \
  { \
    (void)self; \
    return sync_fn((const cfg_type *)(uintptr_t)raw); \
  } \
  const os_irq_provider sym = \
  { \
    .base = { #sym, OS_RESOURCE_IRQ, sizeof(cfg_type), _Alignof(cfg_type) }, \
    .enable = _os_irq_en_##sym, \
    .disable = _os_irq_dis_##sym, \
    .attach = _os_irq_att_##sym, \
    .synchronize = _os_irq_sync_##sym \
  }

#define OS_DMA_PROVIDER(sym, cfg_type, reserve_fn, release_fn) \
  static os_result _os_dma_res_##sym(const os_dma_provider *self, \
                                     const uint8_t *raw, os_dma_token *out_token) \
  { \
    os_result _r = reserve_fn((const cfg_type *)(uintptr_t)raw, out_token); \
    if (_r.code == OS_OK && out_token != NULL && out_token->provider == NULL) \
      { \
        out_token->provider = &self->base; \
      } \
    return _r; \
  } \
  static os_result _os_dma_rel_##sym(const os_dma_provider *self, \
                                     const os_dma_token *token) \
  { \
    (void)self; \
    return release_fn(token); \
  } \
  const os_dma_provider sym = \
  { \
    .base = { #sym, OS_RESOURCE_DMA, sizeof(cfg_type), _Alignof(cfg_type) }, \
    .reserve = _os_dma_res_##sym, \
    .release = _os_dma_rel_##sym \
  }

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_PROVIDER_H */
