#include <nuttx/config.h>
#include <drivers/typed/platform/platform_internal.h>

uint32_t os_typed_dma_align_bytes(void)
{
#ifdef CONFIG_OS_DMA
  uint32_t line = os_dma_cache_line_bytes();
  return line > 4u ? line : 4u;
#else
  return 4u;
#endif
}

os_result os_typed_validate_reg_dev(const struct os_device_desc *dev,
                                    os_family_kind expected,
                                    uint8_t domain)
{
  if (dev == NULL)
    {
      return os_typed_res(OS_INVALID_ARGUMENT, domain, 0u, 0u);
    }

  if (dev->family != expected)
    {
      return os_typed_res(OS_TYPE_MISMATCH, domain, 0u, 0u);
    }

  if (dev->runtime == NULL || dev->family_config == NULL)
    {
      return os_typed_res(OS_INVALID_ARGUMENT, domain, 0u, 0u);
    }

  return OS_RESULT_OK;
}

os_result os_typed_open_device_checked(const struct os_device_desc *dev,
                                       os_family_kind expected_family,
                                       uint8_t domain,
                                       uint32_t *out_handle_u32)
{
  if (out_handle_u32 != NULL)
    {
      *out_handle_u32 = 0u;
    }

  if (os_typed_in_bad_thread_context())
    {
      return os_typed_res(OS_INVALID_CONTEXT, domain, 0u, 0u);
    }

  if (dev == NULL || out_handle_u32 == NULL)
    {
      return os_typed_res(OS_INVALID_ARGUMENT, domain, 0u, 0u);
    }

  if (dev->family != expected_family)
    {
      return os_typed_res(OS_TYPE_MISMATCH, domain, 0u, 0u);
    }

  if (os_device_state_load_acq(dev) != OS_DEVICE_STATE_READY ||
      dev->runtime == NULL)
    {
      return os_typed_res(OS_UNAVAILABLE, domain, 0u, 0u);
    }

  return OS_RESULT_OK;
}

os_result os_typed_resolve_alias_checked(const char *alias_name,
                                         bool optional,
                                         os_family_kind family,
                                         uint8_t domain,
                                         const struct os_device_desc **out_dev)
{
  const os_device_desc *dev = NULL;
  os_result res;

  if (out_dev != NULL)
    {
      *out_dev = NULL;
    }

  if (os_typed_in_bad_thread_context())
    {
      return os_typed_res(OS_INVALID_CONTEXT, domain, 0u, 0u);
    }

  if (alias_name == NULL || alias_name[0] == '\0' || out_dev == NULL)
    {
      return os_typed_res(OS_INVALID_ARGUMENT, domain, 0u, 0u);
    }

  res = os_platform_resolve_alias(alias_name, optional, family, &dev);
  if (res.code != OS_OK)
    {
      return os_typed_res(res.code, domain, res.flags, res.detail);
    }

  *out_dev = dev;
  return OS_RESULT_OK;
}

os_result os_typed_resolve_path_checked(const char *path,
                                        os_family_kind family,
                                        uint8_t domain,
                                        const struct os_device_desc **out_dev)
{
  const os_device_desc *dev = NULL;
  os_result res;

  if (out_dev != NULL)
    {
      *out_dev = NULL;
    }

  if (os_typed_in_bad_thread_context())
    {
      return os_typed_res(OS_INVALID_CONTEXT, domain, 0u, 0u);
    }

  if (path == NULL || path[0] == '\0' || out_dev == NULL)
    {
      return os_typed_res(OS_INVALID_ARGUMENT, domain, 0u, 0u);
    }

  res = os_platform_resolve_path(path, family, &dev);
  if (res.code != OS_OK)
    {
      return os_typed_res(res.code, domain, res.flags, res.detail);
    }

  *out_dev = dev;
  return OS_RESULT_OK;
}
