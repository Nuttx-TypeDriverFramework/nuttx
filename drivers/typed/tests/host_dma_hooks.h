#ifndef __DRIVERS_TYPED_TESTS_HOST_DMA_HOOKS_H
#define __DRIVERS_TYPED_TESTS_HOST_DMA_HOOKS_H

#include <stddef.h>
#include <stdint.h>

typedef void (*host_dma_post_alloc_hook_fn)(uint8_t *cpu_addr,
                                            size_t eff_align,
                                            size_t aligned_bytes);

void host_dma_set_post_alloc_hook(host_dma_post_alloc_hook_fn hook);

#endif /* __DRIVERS_TYPED_TESTS_HOST_DMA_HOOKS_H */
