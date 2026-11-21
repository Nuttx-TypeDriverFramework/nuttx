#include "product_profile.h"
#include "memory_internal.h"

const os_cfg_device_capacity os_cfg_device_capacities[OS_CFG_DEVICES_COUNT] =
{
  { UINT64_C(1), 1u, 0u, 0u, 0u, 0u, 0u },
  { UINT64_C(2), 2u, 2u, 0u, 128u, 0u, 64u },
  { UINT64_C(3), 1u, 1u, 0u, 128u, 0u, 64u }
};
const os_cfg_uart_capacity os_cfg_uart_capacities[OS_CFG_UARTS_COUNT] =
{
  { UINT64_C(1), 16u, 2u, 8u, 2u, 16u, 1u }
};

const os_typed_pool_class_config os_generated_pool_classes[1] =
{
  { 0u, 0u, 0u }
};
const os_typed_pool_block_config os_generated_pool_blocks[1] =
{
  { 0u, UINT64_C(0), 0u, 0u }
};
const os_typed_pool_class_path_span os_generated_pool_class_paths[1] =
{
  { 0u, 0u }
};
const os_transport_path_id os_generated_pool_permitted_path_ids[1] =
{
  0u
};
