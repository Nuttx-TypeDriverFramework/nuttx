#include "session_private.h"
#include "device_session_layout.h"

#include <limits.h>
#include <string.h>
#include <nuttx/irq.h>
#include <nuttx/typed/device.h>
#include <nuttx/typed/device_query.h>
#include <generated/typed/product_profile.h>

#define TYPED_UNKNOWN_MAGIC 0x54595055u
#define TYPED_VIEW_MAGIC    0x54595056u
#define TYPED_VIEW_RESERVED 0x54595052u

static struct os_unknown g_unknowns[OS_CFG_CORE_SESSIONS];
static struct os_interface_ref g_views[OS_CFG_CORE_VIEWS];

static const os_interface_id *const g_family_interfaces[] =
{
  NULL,
  &OS_INTERFACE_CAN, &OS_INTERFACE_SPI, &OS_INTERFACE_I2C,
  &OS_INTERFACE_UART, &OS_INTERFACE_GPIO, &OS_INTERFACE_TIMER,
  &OS_INTERFACE_PWM, &OS_INTERFACE_ADC, &OS_INTERFACE_DAC,
  &OS_INTERFACE_SD_HOST, &OS_INTERFACE_BLOCK, &OS_INTERFACE_MTD,
  &OS_INTERFACE_QSPI, &OS_INTERFACE_FMC, &OS_INTERFACE_NET,
  &OS_INTERFACE_USB_HOST, &OS_INTERFACE_USB_INTERFACE,
  &OS_INTERFACE_USB_ENDPOINT, &OS_INTERFACE_USB_DEVICE,
  &OS_INTERFACE_DISPLAY, &OS_INTERFACE_CAMERA, &OS_INTERFACE_AUDIO,
  &OS_INTERFACE_SENSOR, &OS_INTERFACE_RTC, &OS_INTERFACE_WATCHDOG,
  &OS_INTERFACE_ENTROPY, &OS_INTERFACE_CRC
};

static os_result typed_device_interface(os_device_id device_id,
                                         uint64_t generation, os_epoch epoch,
                                         os_family_id family,
                                         os_device_interface_info *out)
{
  os_device_info device;
  os_device_interface_info info;
  os_result result;
  uint32_t i;

  if (family == 0 || family >= sizeof(g_family_interfaces) /
                               sizeof(g_family_interfaces[0]) ||
      g_family_interfaces[family] == NULL)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  memset(&device, 0, sizeof(device));
  device.abi.abi_size = sizeof(device);
  device.abi.abi_major = 1;
  result = os_typed_registry_get_info_epoch(device_id, generation, epoch,
                                             &device);
  if (result.code != OS_OK)
    {
      return result;
    }

  for (i = 0; i < device.interface_count; i++)
    {
      memset(&info, 0, sizeof(info));
      info.abi.abi_size = sizeof(info);
      info.abi.abi_major = 1;
      result = os_typed_registry_get_interface_epoch(device_id,
          generation, epoch, i, &info);
      if (result.code != OS_OK)
        {
          return result;
        }

      if (memcmp(info.interface_id.bytes, g_family_interfaces[family]->bytes,
                 sizeof(info.interface_id.bytes)) == 0)
        {
          *out = info;
          return os_typed_result(OS_OK);
        }
    }

  return os_typed_result(OS_TYPE_MISMATCH);
}

static os_result typed_unknown_create(struct os_session_core *session,
                                       os_unknown **out)
{
  irqstate_t flags;
  uint32_t i;

  flags = spin_lock_irqsave(&g_typed_core_lock);
  for (i = 0; i < OS_CFG_CORE_SESSIONS; i++)
    {
      if (g_unknowns[i].magic == 0)
        {
          g_unknowns[i].magic = TYPED_UNKNOWN_MAGIC;
          g_unknowns[i].references = 1;
          g_unknowns[i].session = session;
          *out = &g_unknowns[i];
          spin_unlock_irqrestore(&g_typed_core_lock, flags);
          return os_typed_result(OS_OK);
        }
    }

  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  return os_typed_result(OS_NO_MEMORY);
}

static os_result typed_view_create(struct os_session_core *session,
                                   os_family_id family_id,
                                   os_device_interface_info info,
                                   os_interface_ref **out)
{
  irqstate_t flags;
  uint32_t i;
  os_result result;

  result = os_typed_session_retain(session);
  if (result.code != OS_OK)
    {
      return result;
    }

  flags = spin_lock_irqsave(&g_typed_core_lock);
  for (i = 0; i < OS_CFG_CORE_VIEWS; i++)
    {
      if (g_views[i].magic == 0)
        {
          g_views[i].magic = TYPED_VIEW_MAGIC;
          g_views[i].references = 1;
          g_views[i].family_id = family_id;
          g_views[i].info = info;
          g_views[i].session = session;
          *out = &g_views[i];
          spin_unlock_irqrestore(&g_typed_core_lock, flags);
          return os_typed_result(OS_OK);
        }
    }

  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  os_typed_session_release(session);
  return os_typed_result(OS_NO_MEMORY);
}

static os_result typed_view_open_claimed_ex(
    struct os_typed_open_claim *claim,
    const os_device_open_options *options,
    os_result (*prepare_profile)(struct os_session_core *, void *),
    void (*rollback_profile)(struct os_session_core *, void *),
    void *context, void **view)
{
  struct os_session_core *session;
  os_device_interface_info info;
  os_interface_ref *slot = NULL;
  irqstate_t flags;
  os_result result;
  uint32_t i;

  if (claim == NULL || claim->blocker == NULL)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  if (view == NULL || claim->family_id == 0 ||
      claim->family_id >= sizeof(g_family_interfaces) /
                         sizeof(g_family_interfaces[0]))
    {
      os_typed_registry_gate_leave(claim->blocker);
      claim->blocker = NULL;
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  *view = NULL;
  flags = spin_lock_irqsave(&g_typed_core_lock);
  for (i = 0; i < OS_CFG_CORE_VIEWS; i++)
    {
      if (g_views[i].magic == 0)
        {
          slot = &g_views[i];
          slot->magic = TYPED_VIEW_RESERVED;
          break;
        }
    }

  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  if (slot == NULL)
    {
      os_typed_registry_gate_leave(claim->blocker);
      claim->blocker = NULL;
      return os_typed_result(OS_NO_MEMORY);
    }

  result = typed_device_interface(claim->device_id, claim->generation,
      claim->epoch, claim->family_id, &info);
  if (result.code == OS_OK)
    {
      result = os_typed_session_open_claimed_ex(claim, options,
          prepare_profile, rollback_profile, context, &session);
    }
  else
    {
      os_typed_registry_gate_leave(claim->blocker);
      claim->blocker = NULL;
    }
  if (result.code != OS_OK)
    {
      flags = spin_lock_irqsave(&g_typed_core_lock);
      slot->magic = 0;
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      return result;
    }

  flags = spin_lock_irqsave(&g_typed_core_lock);
  slot->references = 1;
  slot->family_id = claim->family_id;
  slot->session = session;
  slot->info = info;
  slot->magic = TYPED_VIEW_MAGIC;
  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  *view = slot;
  return os_typed_result(OS_OK);
}

os_result os_typed_view_open_claimed(struct os_typed_open_claim *claim,
                                     const os_device_open_options *options,
                                     void **view)
{
  return typed_view_open_claimed_ex(claim, options, NULL, NULL, NULL, view);
}

os_result os_typed_view_open_path_ex(
    const char *path, os_family_id expected_family,
    const os_device_open_options *options,
    os_result (*prepare_profile)(struct os_session_core *, void *),
    void (*rollback_profile)(struct os_session_core *, void *),
    void *context, void **view)
{
  struct os_typed_open_claim claim;
  os_result result;

  if (view == NULL || expected_family == 0 ||
      expected_family >= sizeof(g_family_interfaces) /
                         sizeof(g_family_interfaces[0]))
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  *view = NULL;
  result = os_typed_registry_path_reserve(path, expected_family, 0, 0,
                                           &claim);
  if (result.code != OS_OK)
    {
      return result;
    }

  return typed_view_open_claimed_ex(&claim, options, prepare_profile,
                                     rollback_profile, context, view);
}

os_result os_typed_view_open_path(const char *path,
                                  os_family_id expected_family,
                                  const os_device_open_options *options,
                                  void **view)
{
  return os_typed_view_open_path_ex(path, expected_family, options,
                                    NULL, NULL, NULL, view);
}

os_result os_typed_view_create(struct os_session_core *session,
                               os_family_id family_id, void **out)
{
  os_device_interface_info info;
  os_interface_ref *view;
  os_result result;

  if (out == NULL || session == NULL || family_id == 0 ||
      family_id >= sizeof(g_family_interfaces) / sizeof(g_family_interfaces[0]))
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  *out = NULL;
  if (session->family_id != family_id)
    {
      return os_typed_result(OS_TYPE_MISMATCH);
    }

  result = typed_device_interface(session->device_id,
      session->generation, session->epoch, family_id, &info);
  if (result.code != OS_OK)
    {
      return result;
    }

  result = typed_view_create(session, family_id, info, &view);
  if (result.code == OS_OK)
    {
      *out = view;
    }

  return result;
}

os_result os_typed_view_session(const void *view, os_family_id family_id,
                                struct os_session_core **out)
{
  const os_interface_ref *ref = view;

  if (out == NULL || ref == NULL || ref->magic != TYPED_VIEW_MAGIC)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  *out = NULL;
  if (ref->family_id != family_id)
    {
      return os_typed_result(OS_TYPE_MISMATCH);
    }

  *out = ref->session;
  return os_typed_result(OS_OK);
}

static os_result typed_device_open_claimed(struct os_typed_open_claim *claim,
                                            const os_device_open_options *options,
                                            os_unknown **out)
{
  struct os_session_core *session;
  os_result result;

  result = os_typed_session_open_claimed(claim, options, &session);
  if (result.code != OS_OK)
    {
      return result;
    }

  result = typed_unknown_create(session, out);
  if (result.code != OS_OK)
    {
      os_session_core_close(session, options->deadline);
      os_typed_session_release(session);
    }

  return result;
}

os_result os_device_open(const char *path,
                         const os_device_open_options *options,
                         os_unknown **out)
{
  struct os_typed_open_claim claim;
  os_result result;

  if (out == NULL)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  *out = NULL;
  result = os_typed_registry_path_reserve(path, 0, 0, 0, &claim);
  if (result.code != OS_OK)
    {
      return result;
    }

  return typed_device_open_claimed(&claim, options, out);
}

os_result os_device_open_checked(const char *path,
                                  os_device_id expected_device,
                                  uint64_t expected_generation,
                                  const os_device_open_options *options,
                                  os_unknown **out)
{
  struct os_typed_open_claim claim;
  os_result result;

  if (out == NULL || expected_device == 0 || expected_generation == 0)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  *out = NULL;
  result = os_typed_registry_path_reserve(path, 0, expected_device,
                                           expected_generation, &claim);
  if (result.code != OS_OK)
    {
      return result;
    }

  return typed_device_open_claimed(&claim, options, out);
}

os_result os_unknown_get_info(os_unknown *object, os_device_info *out)
{
  if (object == NULL || object->magic != TYPED_UNKNOWN_MAGIC)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  return os_typed_registry_get_info_epoch(
      object->session->device_id, object->session->generation,
      object->session->epoch, out);
}

os_result os_unknown_get_session_id(os_unknown *object, os_session_id *out)
{
  if (object == NULL || object->magic != TYPED_UNKNOWN_MAGIC || out == NULL)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  *out = os_typed_session_id(object->session);
  return os_typed_result(OS_OK);
}

os_result os_unknown_retain(os_unknown *object)
{
  irqstate_t flags;
  os_result result;

  if (object == NULL || object->magic != TYPED_UNKNOWN_MAGIC)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  result = os_typed_session_retain(object->session);
  if (result.code != OS_OK)
    {
      return result;
    }

  flags = spin_lock_irqsave(&g_typed_core_lock);
  if (object->references == UINT32_MAX)
    {
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      os_typed_session_release(object->session);
      return os_typed_result(OS_NO_MEMORY);
    }

  object->references++;
  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  return os_typed_result(OS_OK);
}

os_result os_unknown_release(os_unknown *object)
{
  struct os_session_core *session;
  irqstate_t flags;
  os_result result;

  if (object == NULL || object->magic != TYPED_UNKNOWN_MAGIC)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  session = object->session;
  result = os_typed_session_release(session);
  if (result.code != OS_OK)
    {
      return result;
    }

  flags = spin_lock_irqsave(&g_typed_core_lock);
  object->references--;
  if (object->references == 0)
    {
      memset(object, 0, sizeof(*object));
    }

  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  return os_typed_result(OS_OK);
}

os_result os_device_close(os_unknown *object, os_deadline deadline)
{
  if (object == NULL || object->magic != TYPED_UNKNOWN_MAGIC)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  return os_session_core_close(object->session, deadline);
}

os_result os_unknown_query_interface(os_unknown *object,
                                      const os_interface_id *interface_id,
                                      uint16_t major,
                                      uint16_t minimum_minor,
                                      os_interface_ref **out)
{
  os_device_interface_info info;
  os_device_info device;
  os_result result;
  uint32_t i;
  bool id_found = false;

  if (out == NULL || object == NULL ||
      object->magic != TYPED_UNKNOWN_MAGIC || interface_id == NULL)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  *out = NULL;
  device.abi.abi_size = sizeof(device);
  device.abi.abi_major = 1;
  device.abi.abi_minor = 0;
  result = os_unknown_get_info(object, &device);
  if (result.code != OS_OK)
    {
      return result;
    }

  info.abi.abi_size = sizeof(info);
  info.abi.abi_major = 1;
  info.abi.abi_minor = 0;
  for (i = 0; i < device.interface_count; i++)
    {
      result = os_typed_registry_get_interface_epoch(
          object->session->device_id, object->session->generation,
          object->session->epoch, i, &info);
      if (result.code != OS_OK)
        {
          return result;
        }

      if (memcmp(info.interface_id.bytes, interface_id->bytes, 16) != 0)
        {
          continue;
        }

      id_found = true;
      if (info.interface_major == major &&
          info.interface_minor >= minimum_minor)
        {
          for (uint32_t family = 1;
               family < sizeof(g_family_interfaces) /
                        sizeof(g_family_interfaces[0]); family++)
            {
              if (memcmp(g_family_interfaces[family]->bytes,
                         interface_id->bytes, 16) == 0)
                {
                  return typed_view_create(object->session, family,
                                           info, out);
                }
            }
        }
    }

  return os_typed_result(id_found ? OS_VERSION_MISMATCH : OS_TYPE_MISMATCH);
}

os_result os_interface_ref_get_info(os_interface_ref *view,
                                     os_device_interface_info *out)
{
  if (view == NULL || view->magic != TYPED_VIEW_MAGIC || out == NULL)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  if (out->abi.abi_size < sizeof(*out) || out->abi.abi_major != 1)
    {
      return os_typed_result(OS_VERSION_MISMATCH);
    }

  *out = view->info;
  return os_typed_result(OS_OK);
}

os_result os_interface_ref_get_session_id(os_interface_ref *view,
                                           os_session_id *out)
{
  if (view == NULL || view->magic != TYPED_VIEW_MAGIC || out == NULL)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  *out = os_typed_session_id(view->session);
  return os_typed_result(OS_OK);
}

os_result os_interface_ref_retain(os_interface_ref *view)
{
  irqstate_t flags;
  os_result result;

  if (view == NULL || view->magic != TYPED_VIEW_MAGIC)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  result = os_typed_session_retain(view->session);
  if (result.code != OS_OK)
    {
      return result;
    }

  flags = spin_lock_irqsave(&g_typed_core_lock);
  if (view->references == UINT32_MAX)
    {
      spin_unlock_irqrestore(&g_typed_core_lock, flags);
      os_typed_session_release(view->session);
      return os_typed_result(OS_NO_MEMORY);
    }

  view->references++;
  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  return os_typed_result(OS_OK);
}

os_result os_interface_ref_release(os_interface_ref *view)
{
  irqstate_t flags;
  os_result result;

  if (view == NULL || view->magic != TYPED_VIEW_MAGIC)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  result = os_typed_session_release(view->session);
  if (result.code != OS_OK)
    {
      return result;
    }

  flags = spin_lock_irqsave(&g_typed_core_lock);
  view->references--;
  if (view->references == 0)
    {
      memset(view, 0, sizeof(*view));
    }

  spin_unlock_irqrestore(&g_typed_core_lock, flags);
  return os_typed_result(OS_OK);
}

os_result os_interface_ref_close(os_interface_ref *view,
                                  os_deadline deadline)
{
  if (view == NULL || view->magic != TYPED_VIEW_MAGIC)
    {
      return os_typed_result(OS_INVALID_ARGUMENT);
    }

  return os_session_core_close(view->session, deadline);
}

os_result os_typed_view_close(void *view, os_deadline deadline)
{
  return os_interface_ref_close(view, deadline);
}

os_result os_typed_view_release(void *view)
{
  return os_interface_ref_release(view);
}

#define TYPED_QUERY(name, type, family)                                  \
  os_result os_unknown_query_##name(os_unknown *object, type **out)       \
  {                                                                       \
    if (out == NULL)                                                       \
      {                                                                   \
        return os_typed_result(OS_INVALID_ARGUMENT);                      \
      }                                                                   \
    *out = NULL;                                                           \
    return os_unknown_query_interface(object, g_family_interfaces[family], \
                                      1, 0, (os_interface_ref **)out);   \
  }

TYPED_QUERY(can, os_can_session, 1)
TYPED_QUERY(spi, os_spi_session, 2)
TYPED_QUERY(i2c, os_i2c_session, 3)
TYPED_QUERY(uart, os_uart_session, 4)
TYPED_QUERY(gpio, os_gpio_session, 5)
TYPED_QUERY(timer, os_timer_session, 6)
TYPED_QUERY(pwm, os_pwm_session, 7)
TYPED_QUERY(adc, os_adc_session, 8)
TYPED_QUERY(dac, os_dac_session, 9)
TYPED_QUERY(sd_host, os_sd_host_session, 10)
TYPED_QUERY(block, os_block_session, 11)
TYPED_QUERY(mtd, os_mtd_session, 12)
TYPED_QUERY(qspi, os_qspi_session, 13)
TYPED_QUERY(fmc, os_fmc_session, 14)
TYPED_QUERY(net, os_net_session, 15)
TYPED_QUERY(usb_host, os_usb_host_session, 16)
TYPED_QUERY(usb_interface, os_usb_interface_session, 17)
TYPED_QUERY(usb_endpoint, os_usb_endpoint_session, 18)
TYPED_QUERY(usb_device, os_usb_device_session, 19)
TYPED_QUERY(display, os_display_session, 20)
TYPED_QUERY(camera, os_camera_session, 21)
TYPED_QUERY(audio, os_audio_session, 22)
TYPED_QUERY(sensor, os_sensor_session, 23)
TYPED_QUERY(rtc, os_rtc_session, 24)
TYPED_QUERY(watchdog, os_watchdog_session, 25)
TYPED_QUERY(entropy, os_entropy_session, 26)
TYPED_QUERY(crc, os_crc_session, 27)
