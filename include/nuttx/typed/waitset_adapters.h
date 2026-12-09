/*
 * Header-only static inline adapters binding all 17 event-producing typed families to os_waitset.
 */

#ifndef __INCLUDE_NUTTX_TYPED_WAITSET_ADAPTERS_H
#define __INCLUDE_NUTTX_TYPED_WAITSET_ADAPTERS_H

#ifdef __NuttX__
#  include <nuttx/config.h>
#endif

#if !defined(__NuttX__) || defined(CONFIG_OS_ADC_STREAM)
#  include <nuttx/typed/adc_stream.h>
#endif
#if !defined(__NuttX__) || defined(CONFIG_OS_BLOCK)
#  include <nuttx/typed/block.h>
#endif
#if !defined(__NuttX__) || defined(CONFIG_OS_CAN)
#  include <nuttx/typed/can.h>
#endif
#if !defined(__NuttX__) || defined(CONFIG_OS_DAC)
#  include <nuttx/typed/dac.h>
#endif
#if !defined(__NuttX__) || defined(CONFIG_OS_DISPLAY)
#  include <nuttx/typed/display.h>
#endif
#if !defined(__NuttX__) || defined(CONFIG_OS_ETH)
#  include <nuttx/typed/eth.h>
#endif
#if !defined(__NuttX__) || defined(CONFIG_OS_GPIO)
#  include <nuttx/typed/gpio.h>
#endif
#if !defined(__NuttX__) || defined(CONFIG_OS_INPUT)
#  include <nuttx/typed/input.h>
#endif
#if !defined(__NuttX__) || defined(CONFIG_OS_RTC)
#  include <nuttx/typed/rtc.h>
#endif
#if !defined(__NuttX__) || defined(CONFIG_OS_TIMER)
#  include <nuttx/typed/timer.h>
#endif
#if !defined(__NuttX__) || defined(CONFIG_OS_UART)
#  include <nuttx/typed/uart.h>
#endif
#if !defined(__NuttX__) || defined(CONFIG_OS_USB_BULK)
#  include <nuttx/typed/usb_bulk.h>
#endif
#if !defined(__NuttX__) || defined(CONFIG_OS_USB_DEV)
#  include <nuttx/typed/usb_dev.h>
#endif
#if !defined(__NuttX__) || defined(CONFIG_OS_USB_MSC)
#  include <nuttx/typed/usb_msc.h>
#endif
#if !defined(__NuttX__) || defined(CONFIG_OS_USB_NET)
#  include <nuttx/typed/usb_net.h>
#endif
#if !defined(__NuttX__) || defined(CONFIG_OS_USB_SERIAL)
#  include <nuttx/typed/usb_serial.h>
#endif
#include <nuttx/typed/waitset.h>
#if !defined(__NuttX__) || defined(CONFIG_OS_WDT)
#  include <nuttx/typed/wdt.h>
#endif
#include <string.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Event bit emitted by the WDT pre-timeout adapter (os_waitset_wdt). */
typedef enum os_waitset_wdt_event_mask
{
  OS_WAITSET_WDT_EV_PRETIMEOUT = 1u << 0
} os_waitset_wdt_event_mask;

/* Target discriminator for non-exclusive multi-watcher adapters. */
typedef enum os_waitset_target_kind
{
  OS_WAITSET_TARGET_NONE   = 0u,
  OS_WAITSET_TARGET_ALIAS  = 1u,
  OS_WAITSET_TARGET_PATH   = 2u,
  OS_WAITSET_TARGET_DEVICE = 3u
} os_waitset_target_kind;

static inline os_result _os_waitset_core_res(uint16_t code)
{
  os_result _ws_r = { code, OS_DOMAIN_CORE, 0u, 0u };
  return _ws_r;
}

/* Strict fail-closed unbind whitelist: only OS_OK (drained) and OS_NOT_FOUND
 * (session already closed & drained) prove zero in-flight ISR callbacks.
 */
static inline bool _os_waitset_unbind_code_safe(uint16_t code)
{
  return code == OS_OK || code == OS_NOT_FOUND;
}

static inline os_result _os_waitset_finish_unbind(os_waitset_entry *entry,
                                                  os_result unreg_res)
{
  os_result _ws_dres;

  if (!_os_waitset_unbind_code_safe(unreg_res.code))
    {
      return unreg_res;
    }

  _ws_dres = os_waitset_detach(entry);
  return (_ws_dres.code == OS_OK || _ws_dres.code == OS_NOT_FOUND)
           ? OS_RESULT_OK
           : _ws_dres;
}

#define _OS_WAITSET_BIND_HANDLE(ws, w, h, inv, fam_id, mask, all_mask, key,  \
                                flg, lfld, cbfld, cbfn, reg_expr)            \
  do                                                                         \
    {                                                                        \
      os_result _ws_res;                                                     \
      if ((ws) == NULL || (w) == NULL || (uint32_t)(mask) == 0u ||           \
          ((uint32_t)(mask) & ~(uint32_t)(all_mask)) != 0u)                  \
        {                                                                    \
          return _os_waitset_core_res(OS_INVALID_ARGUMENT);                  \
        }                                                                    \
      if ((w)->bound)                                                        \
        {                                                                    \
          return _os_waitset_core_res(OS_ALREADY_EXISTS);                    \
        }                                                                    \
      _ws_res = os_waitset_attach((ws), &(w)->entry, (uint32_t)(fam_id),     \
                                  (key), (flg));                             \
      if (_ws_res.code != OS_OK)                                             \
        {                                                                    \
          return _ws_res;                                                    \
        }                                                                    \
      memset(&(w)->lfld, 0, sizeof((w)->lfld));                              \
      (w)->lfld.cbfld = (cbfn);                                              \
      (w)->handle = (h);                                                     \
      (w)->bound = true;                                                     \
      _ws_res = (reg_expr);                                                  \
      if (_ws_res.code != OS_OK)                                             \
        {                                                                    \
          (w)->bound = false;                                                \
          (w)->handle = (inv);                                               \
          (void)os_waitset_detach(&(w)->entry);                              \
          return _ws_res;                                                    \
        }                                                                    \
    }                                                                        \
  while (0)

#define _OS_WAITSET_UNBIND_HANDLE(w, inv, unreg_expr)                        \
  do                                                                         \
    {                                                                        \
      os_result _ws_res;                                                     \
      if ((w) == NULL)                                                       \
        {                                                                    \
          return _os_waitset_core_res(OS_INVALID_ARGUMENT);                  \
        }                                                                    \
      if (!(w)->bound)                                                       \
        {                                                                    \
          return OS_RESULT_OK;                                               \
        }                                                                    \
      _ws_res = _os_waitset_finish_unbind(&(w)->entry, (unreg_expr));        \
      if (_ws_res.code != OS_OK)                                             \
        {                                                                    \
          return _ws_res;                                                    \
        }                                                                    \
      (w)->handle = (inv);                                                   \
      (w)->bound = false;                                                    \
      return OS_RESULT_OK;                                                   \
    }                                                                        \
  while (0)

#define _OS_WAITSET_BIND_WATCH(ws, w, tgt_ptr, fam_id, mask, all_mask, key,  \
                               flg, cbfn, tkind, tfld, tval, reg_expr)       \
  do                                                                         \
    {                                                                        \
      os_result _ws_res;                                                     \
      if ((ws) == NULL || (w) == NULL || (tgt_ptr) == NULL ||                \
          (uint32_t)(mask) == 0u ||                                          \
          ((uint32_t)(mask) & ~(uint32_t)(all_mask)) != 0u)                  \
        {                                                                    \
          return _os_waitset_core_res(OS_INVALID_ARGUMENT);                  \
        }                                                                    \
      if ((w)->bound)                                                        \
        {                                                                    \
          return _os_waitset_core_res(OS_ALREADY_EXISTS);                    \
        }                                                                    \
      _ws_res = os_waitset_attach((ws), &(w)->entry, (uint32_t)(fam_id),     \
                                  (key), (flg));                             \
      if (_ws_res.code != OS_OK)                                             \
        {                                                                    \
          return _ws_res;                                                    \
        }                                                                    \
      memset(&(w)->listener, 0, sizeof((w)->listener));                      \
      (w)->listener.on_event = (cbfn);                                       \
      (w)->target_kind = (tkind);                                            \
      (w)->target.tfld = (tval);                                             \
      (w)->bound = true;                                                     \
      _ws_res = (reg_expr);                                                  \
      if (_ws_res.code != OS_OK)                                             \
        {                                                                    \
          (w)->bound = false;                                                \
          (w)->target_kind = OS_WAITSET_TARGET_NONE;                         \
          memset(&(w)->target, 0, sizeof((w)->target));                      \
          (void)os_waitset_detach(&(w)->entry);                              \
          return _ws_res;                                                    \
        }                                                                    \
      return OS_RESULT_OK;                                                   \
    }                                                                        \
  while (0)

#define _OS_WAITSET_UNBIND_WATCH(w, unwatch_alias, unwatch_path,             \
                                 unwatch_dev)                                \
  do                                                                         \
    {                                                                        \
      os_result _ws_res;                                                     \
      if ((w) == NULL)                                                       \
        {                                                                    \
          return _os_waitset_core_res(OS_INVALID_ARGUMENT);                  \
        }                                                                    \
      if (!(w)->bound)                                                       \
        {                                                                    \
          return OS_RESULT_OK;                                               \
        }                                                                    \
      switch ((w)->target_kind)                                              \
        {                                                                    \
          case OS_WAITSET_TARGET_ALIAS:                                      \
            _ws_res = (unwatch_alias)(&(w)->target.alias, &(w)->listener);   \
            break;                                                           \
          case OS_WAITSET_TARGET_PATH:                                       \
            _ws_res = (unwatch_path)((w)->target.path, &(w)->listener);      \
            break;                                                           \
          case OS_WAITSET_TARGET_DEVICE:                                     \
            _ws_res = (unwatch_dev)((w)->target.dev, &(w)->listener);        \
            break;                                                           \
          default:                                                           \
            return _os_waitset_core_res(OS_INVALID_ARGUMENT);                \
        }                                                                    \
      _ws_res = _os_waitset_finish_unbind(&(w)->entry, _ws_res);             \
      if (_ws_res.code != OS_OK)                                             \
        {                                                                    \
          return _ws_res;                                                    \
        }                                                                    \
      (w)->target_kind = OS_WAITSET_TARGET_NONE;                             \
      memset(&(w)->target, 0, sizeof((w)->target));                          \
      (w)->bound = false;                                                    \
      return OS_RESULT_OK;                                                   \
    }                                                                        \
  while (0)

/* Callers MUST zero-initialize every adapter *w before first bind.
 * For watch alias/path binds, target string storage MUST stay valid until
 * unbind().
 */

#if !defined(__NuttX__) || defined(CONFIG_OS_UART)
/* 1. UART (OS_FAMILY_UART) */
typedef struct os_waitset_uart
{
  os_waitset_entry entry;
  os_uart_listener listener;
  os_uart          handle;
  bool             bound;
} os_waitset_uart;

static inline void _os_waitset_uart_on_event(os_uart_listener *self,
                                             uint32_t events)
{
  os_waitset_uart *w = OS_CONTAINER_OF(self, os_waitset_uart, listener);
  (void)os_waitset_signal(&w->entry, events);
}

static inline os_result os_waitset_uart_bind(os_waitset *ws,
                                             os_waitset_uart *w,
                                             os_uart uart,
                                             uint32_t event_mask,
                                             uint64_t user_key,
                                             uint32_t flags)
{
  _OS_WAITSET_BIND_HANDLE(ws, w, uart, OS_UART_INVALID, OS_FAMILY_UART,
                          event_mask, OS_UART_EV_ALL, user_key, flags,
                          listener, on_event, _os_waitset_uart_on_event,
                          os_uart_set_listener(uart, &w->listener,
                                               event_mask));
  if ((event_mask & (uint32_t)OS_UART_EV_RX_READY) != 0u)
    {
      os_uart_state _ws_st;
      if (os_uart_get_state(uart, &_ws_st).code == OS_OK &&
          _ws_st.rx_unread_bytes > 0u)
        {
          (void)os_waitset_signal(&w->entry, (uint32_t)OS_UART_EV_RX_READY);
        }
    }
  return OS_RESULT_OK;
}

static inline os_result os_waitset_uart_unbind(os_waitset_uart *w)
{
  _OS_WAITSET_UNBIND_HANDLE(w, OS_UART_INVALID,
                            os_uart_set_listener(w->handle, NULL, 0u));
}
#endif

#if !defined(__NuttX__) || defined(CONFIG_OS_CAN)
/* 2. CAN / CAN-FD (OS_FAMILY_CAN) */
typedef struct os_waitset_can
{
  os_waitset_entry entry;
  os_can_listener  listener;
  os_can           handle;
  bool             bound;
} os_waitset_can;

static inline void _os_waitset_can_on_event(os_can_listener *self,
                                            uint32_t events)
{
  os_waitset_can *w = OS_CONTAINER_OF(self, os_waitset_can, listener);
  (void)os_waitset_signal(&w->entry, events);
}

static inline os_result os_waitset_can_bind(os_waitset *ws,
                                            os_waitset_can *w,
                                            os_can can,
                                            uint32_t event_mask,
                                            uint64_t user_key,
                                            uint32_t flags)
{
  _OS_WAITSET_BIND_HANDLE(ws, w, can, OS_CAN_INVALID, OS_FAMILY_CAN,
                          event_mask, OS_CAN_EV_ALL, user_key, flags,
                          listener, on_event, _os_waitset_can_on_event,
                          os_can_set_listener(can, &w->listener, event_mask));
  if ((event_mask &
       ((uint32_t)OS_CAN_EV_RX_READY | (uint32_t)OS_CAN_EV_BUS_OFF)) != 0u)
    {
      os_can_state _ws_st;
      if (os_can_get_state(can, &_ws_st).code == OS_OK)
        {
          uint32_t _ws_ev = 0u;
          if ((event_mask & (uint32_t)OS_CAN_EV_RX_READY) != 0u &&
              _ws_st.rx_queued_frames > 0u)
            {
              _ws_ev |= (uint32_t)OS_CAN_EV_RX_READY;
            }
          if ((event_mask & (uint32_t)OS_CAN_EV_BUS_OFF) != 0u &&
              _ws_st.bus_state == OS_CAN_STATE_BUS_OFF)
            {
              _ws_ev |= (uint32_t)OS_CAN_EV_BUS_OFF;
            }
          if (_ws_ev != 0u)
            {
              (void)os_waitset_signal(&w->entry, _ws_ev);
            }
        }
    }
  return OS_RESULT_OK;
}

static inline os_result os_waitset_can_unbind(os_waitset_can *w)
{
  _OS_WAITSET_UNBIND_HANDLE(w, OS_CAN_INVALID,
                            os_can_set_listener(w->handle, NULL, 0u));
}
#endif

#if !defined(__NuttX__) || defined(CONFIG_OS_ADC_STREAM)
/* 3. ADC Stream (OS_FAMILY_ADC_STREAM) */
typedef struct os_waitset_adc_stream
{
  os_waitset_entry       entry;
  os_adc_stream_listener listener;
  os_adc_stream          handle;
  bool                   bound;
} os_waitset_adc_stream;

static inline void _os_waitset_adc_stream_on_event(
  os_adc_stream_listener *self,
  uint32_t events)
{
  os_waitset_adc_stream *w =
    OS_CONTAINER_OF(self, os_waitset_adc_stream, listener);
  (void)os_waitset_signal(&w->entry, events);
}

static inline os_result os_waitset_adc_stream_bind(os_waitset *ws,
                                                   os_waitset_adc_stream *w,
                                                   os_adc_stream stream,
                                                   uint32_t event_mask,
                                                   uint64_t user_key,
                                                   uint32_t flags)
{
  _OS_WAITSET_BIND_HANDLE(ws, w, stream, OS_ADC_STREAM_INVALID,
                          OS_FAMILY_ADC_STREAM, event_mask,
                          OS_ADC_STREAM_EV_ALL, user_key, flags, listener,
                          on_event, _os_waitset_adc_stream_on_event,
                          os_adc_stream_set_listener(stream, &w->listener,
                                                     event_mask));
  if ((event_mask & (uint32_t)OS_ADC_STREAM_EV_DATA_READY) != 0u)
    {
      os_adc_stream_state _ws_st;
      if (os_adc_stream_get_state(stream, &_ws_st).code == OS_OK &&
          _ws_st.queued_frames > 0u)
        {
          (void)os_waitset_signal(&w->entry,
                                  (uint32_t)OS_ADC_STREAM_EV_DATA_READY);
        }
    }
  return OS_RESULT_OK;
}

static inline os_result os_waitset_adc_stream_unbind(os_waitset_adc_stream *w)
{
  _OS_WAITSET_UNBIND_HANDLE(w, OS_ADC_STREAM_INVALID,
                            os_adc_stream_set_listener(w->handle, NULL, 0u));
}
#endif

#if !defined(__NuttX__) || defined(CONFIG_OS_INPUT)
/* 4. Input (OS_FAMILY_INPUT) */
typedef struct os_waitset_input
{
  os_waitset_entry  entry;
  os_input_listener listener;
  os_input          handle;
  bool              bound;
} os_waitset_input;

static inline void _os_waitset_input_on_event(os_input_listener *self,
                                              uint32_t events)
{
  os_waitset_input *w = OS_CONTAINER_OF(self, os_waitset_input, listener);
  (void)os_waitset_signal(&w->entry, events);
}

static inline os_result os_waitset_input_bind(os_waitset *ws,
                                              os_waitset_input *w,
                                              os_input input,
                                              uint32_t event_mask,
                                              uint64_t user_key,
                                              uint32_t flags)
{
  _OS_WAITSET_BIND_HANDLE(ws, w, input, OS_INPUT_INVALID, OS_FAMILY_INPUT,
                          event_mask, OS_INPUT_EV_ALL, user_key, flags,
                          listener, on_event, _os_waitset_input_on_event,
                          os_input_set_listener(input, &w->listener,
                                                event_mask));
  if ((event_mask &
       ((uint32_t)OS_INPUT_EV_DATA | (uint32_t)OS_INPUT_EV_ERROR)) != 0u)
    {
      os_input_state _ws_st;
      if (os_input_get_state(input, &_ws_st).code == OS_OK)
        {
          uint32_t _ws_ev = 0u;
          if ((event_mask & (uint32_t)OS_INPUT_EV_DATA) != 0u &&
              _ws_st.queued_events > 0u)
            {
              _ws_ev |= (uint32_t)OS_INPUT_EV_DATA;
            }
          if ((event_mask & (uint32_t)OS_INPUT_EV_ERROR) != 0u &&
              _ws_st.faulted)
            {
              _ws_ev |= (uint32_t)OS_INPUT_EV_ERROR;
            }
          if (_ws_ev != 0u)
            {
              (void)os_waitset_signal(&w->entry, _ws_ev);
            }
        }
    }
  return OS_RESULT_OK;
}

static inline os_result os_waitset_input_unbind(os_waitset_input *w)
{
  _OS_WAITSET_UNBIND_HANDLE(w, OS_INPUT_INVALID,
                            os_input_set_listener(w->handle, NULL, 0u));
}
#endif

#if !defined(__NuttX__) || defined(CONFIG_OS_USB_SERIAL)
/* 5. USB Serial (OS_FAMILY_USB_SERIAL) */
typedef struct os_waitset_usb_serial
{
  os_waitset_entry       entry;
  os_usb_serial_listener listener;
  os_usb_serial          handle;
  bool                   bound;
} os_waitset_usb_serial;

static inline void _os_waitset_usb_serial_on_event(
  os_usb_serial_listener *self,
  uint32_t events)
{
  os_waitset_usb_serial *w =
    OS_CONTAINER_OF(self, os_waitset_usb_serial, listener);
  (void)os_waitset_signal(&w->entry, events);
}

static inline os_result os_waitset_usb_serial_bind(os_waitset *ws,
                                                   os_waitset_usb_serial *w,
                                                   os_usb_serial ser,
                                                   uint32_t event_mask,
                                                   uint64_t user_key,
                                                   uint32_t flags)
{
  _OS_WAITSET_BIND_HANDLE(ws, w, ser, OS_USB_SERIAL_INVALID,
                          OS_FAMILY_USB_SERIAL, event_mask,
                          OS_USB_SERIAL_EV_ALL, user_key, flags, listener,
                          on_event, _os_waitset_usb_serial_on_event,
                          os_usb_serial_set_listener(ser, &w->listener,
                                                     event_mask));
  if ((event_mask & (uint32_t)OS_USB_SERIAL_EV_RX_READY) != 0u)
    {
      os_usb_serial_state _ws_st;
      if (os_usb_serial_get_state(ser, &_ws_st).code == OS_OK &&
          _ws_st.rx_buffered > 0u)
        {
          (void)os_waitset_signal(&w->entry,
                                  (uint32_t)OS_USB_SERIAL_EV_RX_READY);
        }
    }
  return OS_RESULT_OK;
}

static inline os_result os_waitset_usb_serial_unbind(os_waitset_usb_serial *w)
{
  _OS_WAITSET_UNBIND_HANDLE(w, OS_USB_SERIAL_INVALID,
                            os_usb_serial_set_listener(w->handle, NULL, 0u));
}
#endif

#if !defined(__NuttX__) || defined(CONFIG_OS_USB_BULK)
/* 6. USB Bulk (OS_FAMILY_USB_BULK) */
typedef struct os_waitset_usb_bulk
{
  os_waitset_entry     entry;
  os_usb_bulk_listener listener;
  os_usb_bulk          handle;
  bool                 bound;
} os_waitset_usb_bulk;

static inline void _os_waitset_usb_bulk_on_event(os_usb_bulk_listener *self,
                                                 uint32_t events)
{
  os_waitset_usb_bulk *w =
    OS_CONTAINER_OF(self, os_waitset_usb_bulk, listener);
  (void)os_waitset_signal(&w->entry, events);
}

static inline os_result os_waitset_usb_bulk_bind(os_waitset *ws,
                                                 os_waitset_usb_bulk *w,
                                                 os_usb_bulk bulk,
                                                 uint32_t event_mask,
                                                 uint64_t user_key,
                                                 uint32_t flags)
{
  _OS_WAITSET_BIND_HANDLE(ws, w, bulk, OS_USB_BULK_INVALID,
                          OS_FAMILY_USB_BULK, event_mask, OS_USB_BULK_EV_ALL,
                          user_key, flags, listener, on_event,
                          _os_waitset_usb_bulk_on_event,
                          os_usb_bulk_set_listener(bulk, &w->listener,
                                                   event_mask));
  if ((event_mask & (uint32_t)OS_USB_BULK_EV_RX_READY) != 0u)
    {
      os_usb_bulk_state _ws_st;
      if (os_usb_bulk_get_state(bulk, &_ws_st).code == OS_OK &&
          _ws_st.rx_packet_ready)
        {
          (void)os_waitset_signal(&w->entry,
                                  (uint32_t)OS_USB_BULK_EV_RX_READY);
        }
    }
  return OS_RESULT_OK;
}

static inline os_result os_waitset_usb_bulk_unbind(os_waitset_usb_bulk *w)
{
  _OS_WAITSET_UNBIND_HANDLE(w, OS_USB_BULK_INVALID,
                            os_usb_bulk_set_listener(w->handle, NULL, 0u));
}
#endif

#if !defined(__NuttX__) || defined(CONFIG_OS_RTC)
/* 7. RTC (OS_FAMILY_RTC) */
typedef struct os_waitset_rtc
{
  os_waitset_entry entry;
  os_rtc_watcher   watcher;
  os_rtc           handle;
  bool             bound;
} os_waitset_rtc;

static inline void _os_waitset_rtc_on_alarm(os_rtc_watcher *self,
                                            const os_rtc_alarm_event *event)
{
  if (event != NULL && event->alarm_id < OS_RTC_MAX_ALARMS)
    {
      os_waitset_rtc *w = OS_CONTAINER_OF(self, os_waitset_rtc, watcher);
      (void)os_waitset_signal(&w->entry, OS_RTC_EV_ALARM(event->alarm_id));
    }
}

static inline os_result os_waitset_rtc_bind(os_waitset *ws,
                                            os_waitset_rtc *w,
                                            os_rtc rtc,
                                            uint32_t event_mask,
                                            uint64_t user_key,
                                            uint32_t flags)
{
  os_rtc_state _ws_st;

  _OS_WAITSET_BIND_HANDLE(ws, w, rtc, OS_RTC_INVALID, OS_FAMILY_RTC,
                          event_mask, OS_RTC_EV_ALL_ALARMS, user_key, flags,
                          watcher, on_alarm, _os_waitset_rtc_on_alarm,
                          os_rtc_add_watcher(rtc, &w->watcher, event_mask));
  if (os_rtc_get_state(rtc, &_ws_st).code == OS_OK &&
      (_ws_st.alarm_fired_mask & event_mask) != 0u)
    {
      (void)os_waitset_signal(&w->entry,
                              _ws_st.alarm_fired_mask & event_mask);
    }
  return OS_RESULT_OK;
}

static inline os_result os_waitset_rtc_unbind(os_waitset_rtc *w)
{
  _OS_WAITSET_UNBIND_HANDLE(w, OS_RTC_INVALID,
                            os_rtc_remove_watcher(w->handle, &w->watcher));
}
#endif

#if !defined(__NuttX__) || defined(CONFIG_OS_GPIO)
/* 8. GPIO (OS_FAMILY_GPIO) */
typedef struct os_waitset_gpio
{
  os_waitset_entry entry;
  os_gpio_listener listener;
  os_gpio          handle;
  bool             bound;
} os_waitset_gpio;

static inline void _os_waitset_gpio_on_edge(os_gpio_listener *self,
                                            const os_gpio_event *event)
{
  if (event != NULL)
    {
      os_waitset_gpio *w = OS_CONTAINER_OF(self, os_waitset_gpio, listener);
      (void)os_waitset_signal(&w->entry, (uint32_t)event->edge);
    }
}

static inline os_result os_waitset_gpio_bind(os_waitset *ws,
                                             os_waitset_gpio *w,
                                             os_gpio gpio,
                                             uint32_t event_mask,
                                             uint64_t user_key,
                                             uint32_t flags)
{
  _OS_WAITSET_BIND_HANDLE(ws, w, gpio, OS_GPIO_INVALID, OS_FAMILY_GPIO,
                          event_mask, OS_GPIO_EV_ALL, user_key, flags,
                          listener, on_edge, _os_waitset_gpio_on_edge,
                          os_gpio_set_listener(gpio, &w->listener,
                                               event_mask));
  return OS_RESULT_OK;
}

static inline os_result os_waitset_gpio_unbind(os_waitset_gpio *w)
{
  _OS_WAITSET_UNBIND_HANDLE(w, OS_GPIO_INVALID,
                            os_gpio_set_listener(w->handle, NULL, 0u));
}
#endif

#if !defined(__NuttX__) || defined(CONFIG_OS_TIMER)
/* 9. Timer (OS_FAMILY_TIMER) */
typedef struct os_waitset_timer
{
  os_waitset_entry  entry;
  os_timer_listener listener;
  os_timer          handle;
  bool              bound;
} os_waitset_timer;

static inline void _os_waitset_timer_on_event(os_timer_listener *self,
                                              const os_timer_event *event)
{
  if (event != NULL)
    {
      os_waitset_timer *w = OS_CONTAINER_OF(self, os_waitset_timer, listener);
      (void)os_waitset_signal(&w->entry, event->events);
    }
}

static inline os_result os_waitset_timer_bind(os_waitset *ws,
                                              os_waitset_timer *w,
                                              os_timer timer,
                                              uint32_t event_mask,
                                              uint64_t user_key,
                                              uint32_t flags)
{
  _OS_WAITSET_BIND_HANDLE(ws, w, timer, OS_TIMER_INVALID, OS_FAMILY_TIMER,
                          event_mask, OS_TIMER_EV_ALL, user_key, flags,
                          listener, on_event, _os_waitset_timer_on_event,
                          os_timer_set_listener(timer, &w->listener,
                                                event_mask));
  return OS_RESULT_OK;
}

static inline os_result os_waitset_timer_unbind(os_waitset_timer *w)
{
  _OS_WAITSET_UNBIND_HANDLE(w, OS_TIMER_INVALID,
                            os_timer_set_listener(w->handle, NULL, 0u));
}
#endif

#if !defined(__NuttX__) || defined(CONFIG_OS_WDT)
/* 10. WDT (OS_FAMILY_WDT) */
typedef struct os_waitset_wdt
{
  os_waitset_entry           entry;
  os_wdt_pretimeout_listener listener;
  os_wdt                     handle;
  bool                       bound;
} os_waitset_wdt;

static inline void _os_waitset_wdt_on_pretimeout(
  os_wdt_pretimeout_listener *self,
  const os_wdt_pretimeout_event *event)
{
  os_waitset_wdt *w = OS_CONTAINER_OF(self, os_waitset_wdt, listener);
  (void)event;
  (void)os_waitset_signal(&w->entry, (uint32_t)OS_WAITSET_WDT_EV_PRETIMEOUT);
}

static inline os_result os_waitset_wdt_bind(os_waitset *ws,
                                            os_waitset_wdt *w,
                                            os_wdt wdt,
                                            uint64_t user_key,
                                            uint32_t flags)
{
  _OS_WAITSET_BIND_HANDLE(ws, w, wdt, OS_WDT_INVALID, OS_FAMILY_WDT,
                          OS_WAITSET_WDT_EV_PRETIMEOUT,
                          OS_WAITSET_WDT_EV_PRETIMEOUT, user_key, flags,
                          listener, on_pretimeout,
                          _os_waitset_wdt_on_pretimeout,
                          os_wdt_set_pretimeout_listener(wdt, &w->listener));
  return OS_RESULT_OK;
}

static inline os_result os_waitset_wdt_unbind(os_waitset_wdt *w)
{
  _OS_WAITSET_UNBIND_HANDLE(w, OS_WDT_INVALID,
                            os_wdt_set_pretimeout_listener(w->handle, NULL));
}
#endif

#if !defined(__NuttX__) || defined(CONFIG_OS_DAC)
/* 11. DAC (OS_FAMILY_DAC) */
typedef struct os_waitset_dac
{
  os_waitset_entry entry;
  os_dac_listener  listener;
  os_dac           handle;
  bool             bound;
} os_waitset_dac;

static inline void _os_waitset_dac_on_event(os_dac_listener *self,
                                            uint32_t events)
{
  os_waitset_dac *w = OS_CONTAINER_OF(self, os_waitset_dac, listener);
  (void)os_waitset_signal(&w->entry, events);
}

static inline os_result os_waitset_dac_bind(os_waitset *ws,
                                            os_waitset_dac *w,
                                            os_dac dac,
                                            uint32_t event_mask,
                                            uint64_t user_key,
                                            uint32_t flags)
{
  _OS_WAITSET_BIND_HANDLE(ws, w, dac, OS_DAC_INVALID, OS_FAMILY_DAC,
                          event_mask, OS_DAC_EV_ALL, user_key, flags,
                          listener, on_event, _os_waitset_dac_on_event,
                          os_dac_stream_set_listener(dac, &w->listener,
                                                     event_mask));
  return OS_RESULT_OK;
}

static inline os_result os_waitset_dac_unbind(os_waitset_dac *w)
{
  _OS_WAITSET_UNBIND_HANDLE(w, OS_DAC_INVALID,
                            os_dac_stream_set_listener(w->handle, NULL, 0u));
}
#endif

#if !defined(__NuttX__) || defined(CONFIG_OS_DISPLAY)
/* 12. Display (OS_FAMILY_DISPLAY) */
typedef struct os_waitset_display
{
  os_waitset_entry    entry;
  os_display_listener listener;
  os_display          handle;
  bool                bound;
} os_waitset_display;

static inline void _os_waitset_display_on_event(os_display_listener *self,
                                                uint32_t events)
{
  os_waitset_display *w = OS_CONTAINER_OF(self, os_waitset_display, listener);
  (void)os_waitset_signal(&w->entry, events);
}

static inline os_result os_waitset_display_bind(os_waitset *ws,
                                                os_waitset_display *w,
                                                os_display disp,
                                                uint32_t event_mask,
                                                uint64_t user_key,
                                                uint32_t flags)
{
  _OS_WAITSET_BIND_HANDLE(ws, w, disp, OS_DISPLAY_INVALID, OS_FAMILY_DISPLAY,
                          event_mask, OS_DISPLAY_EV_ALL, user_key, flags,
                          listener, on_event, _os_waitset_display_on_event,
                          os_display_set_listener(disp, &w->listener,
                                                  event_mask));
  return OS_RESULT_OK;
}

static inline os_result os_waitset_display_unbind(os_waitset_display *w)
{
  _OS_WAITSET_UNBIND_HANDLE(w, OS_DISPLAY_INVALID,
                            os_display_set_listener(w->handle, NULL, 0u));
}
#endif

#if !defined(__NuttX__) || defined(CONFIG_OS_ETH)
/* 13. Ethernet (OS_FAMILY_ETH) */
typedef struct os_waitset_eth
{
  os_waitset_entry entry;
  os_eth_listener  listener;
  os_eth           handle;
  bool             bound;
} os_waitset_eth;

static inline void _os_waitset_eth_on_event(os_eth_listener *self,
                                            uint32_t events)
{
  os_waitset_eth *w = OS_CONTAINER_OF(self, os_waitset_eth, listener);
  (void)os_waitset_signal(&w->entry, events);
}

static inline os_result os_waitset_eth_bind(os_waitset *ws,
                                            os_waitset_eth *w,
                                            os_eth eth,
                                            uint32_t event_mask,
                                            uint64_t user_key,
                                            uint32_t flags)
{
  _OS_WAITSET_BIND_HANDLE(ws, w, eth, OS_ETH_INVALID, OS_FAMILY_ETH,
                          event_mask, OS_ETH_EV_ALL, user_key, flags,
                          listener, on_event, _os_waitset_eth_on_event,
                          os_eth_set_listener(eth, &w->listener, event_mask));
  return OS_RESULT_OK;
}

static inline os_result os_waitset_eth_unbind(os_waitset_eth *w)
{
  _OS_WAITSET_UNBIND_HANDLE(w, OS_ETH_INVALID,
                            os_eth_set_listener(w->handle, NULL, 0u));
}
#endif

#if !defined(__NuttX__) || defined(CONFIG_OS_USB_NET)
/* 14. USB Network (OS_FAMILY_USB_NET) */
typedef struct os_waitset_usb_net
{
  os_waitset_entry    entry;
  os_usb_net_listener listener;
  os_usb_net          handle;
  bool                bound;
} os_waitset_usb_net;

static inline void _os_waitset_usb_net_on_event(os_usb_net_listener *self,
                                                uint32_t events)
{
  os_waitset_usb_net *w = OS_CONTAINER_OF(self, os_waitset_usb_net, listener);
  (void)os_waitset_signal(&w->entry, events);
}

static inline os_result os_waitset_usb_net_bind(os_waitset *ws,
                                                os_waitset_usb_net *w,
                                                os_usb_net net,
                                                uint32_t event_mask,
                                                uint64_t user_key,
                                                uint32_t flags)
{
  _OS_WAITSET_BIND_HANDLE(ws, w, net, OS_USB_NET_INVALID, OS_FAMILY_USB_NET,
                          event_mask, OS_USB_NET_EV_ALL, user_key, flags,
                          listener, on_event, _os_waitset_usb_net_on_event,
                          os_usb_net_set_listener(net, &w->listener,
                                                  event_mask));
  return OS_RESULT_OK;
}

static inline os_result os_waitset_usb_net_unbind(os_waitset_usb_net *w)
{
  _OS_WAITSET_UNBIND_HANDLE(w, OS_USB_NET_INVALID,
                            os_usb_net_set_listener(w->handle, NULL, 0u));
}
#endif

#if !defined(__NuttX__) || defined(CONFIG_OS_USB_MSC)
/* 15. USB MSC (OS_FAMILY_USB_MSC) */
typedef struct os_waitset_usb_msc
{
  os_waitset_entry    entry;
  os_usb_msc_listener listener;
  os_usb_msc          handle;
  bool                bound;
} os_waitset_usb_msc;

static inline void _os_waitset_usb_msc_on_event(os_usb_msc_listener *self,
                                                uint32_t events)
{
  os_waitset_usb_msc *w = OS_CONTAINER_OF(self, os_waitset_usb_msc, listener);
  (void)os_waitset_signal(&w->entry, events);
}

static inline os_result os_waitset_usb_msc_bind(os_waitset *ws,
                                                os_waitset_usb_msc *w,
                                                os_usb_msc msc,
                                                uint32_t event_mask,
                                                uint64_t user_key,
                                                uint32_t flags)
{
  _OS_WAITSET_BIND_HANDLE(ws, w, msc, OS_USB_MSC_INVALID, OS_FAMILY_USB_MSC,
                          event_mask, OS_USB_MSC_EV_ALL, user_key, flags,
                          listener, on_event, _os_waitset_usb_msc_on_event,
                          os_usb_msc_set_listener(msc, &w->listener,
                                                  event_mask));
  return OS_RESULT_OK;
}

static inline os_result os_waitset_usb_msc_unbind(os_waitset_usb_msc *w)
{
  _OS_WAITSET_UNBIND_HANDLE(w, OS_USB_MSC_INVALID,
                            os_usb_msc_set_listener(w->handle, NULL, 0u));
}
#endif

#if !defined(__NuttX__) || defined(CONFIG_OS_USB_DEV)
/* 16. USB Device (OS_FAMILY_USB_DEV) - Non-exclusive multi-watcher adapter */
typedef struct os_waitset_usb_dev_watch
{
  os_waitset_entry       entry;
  os_usb_dev_listener    listener;
  os_waitset_target_kind target_kind;
  union
  {
    os_usb_dev_alias             alias;
    const char                  *path;
    const struct os_device_desc *dev;
  } target;
  bool                   bound;
} os_waitset_usb_dev_watch;

static inline void _os_waitset_usb_dev_watch_on_event(
  os_usb_dev_listener *self,
  uint32_t events)
{
  os_waitset_usb_dev_watch *w =
    OS_CONTAINER_OF(self, os_waitset_usb_dev_watch, listener);
  (void)os_waitset_signal(&w->entry, events);
}

static inline os_result os_waitset_usb_dev_watch_bind(
  os_waitset *ws,
  os_waitset_usb_dev_watch *w,
  const os_usb_dev_alias *alias,
  uint32_t event_mask,
  uint64_t user_key,
  uint32_t flags,
  os_usb_dev_state_info *out_initial)
{
  if (out_initial != NULL)
    {
      memset(out_initial, 0, sizeof(*out_initial));
    }

  _OS_WAITSET_BIND_WATCH(ws, w, alias, OS_FAMILY_USB_DEV, event_mask,
                         OS_USB_DEV_EV_ALL, user_key, flags,
                         _os_waitset_usb_dev_watch_on_event,
                         OS_WAITSET_TARGET_ALIAS, alias, *alias,
                         os_usb_dev_watch(&w->target.alias, &w->listener,
                                          event_mask, out_initial));
}

static inline os_result os_waitset_usb_dev_watch_bind_path(
  os_waitset *ws,
  os_waitset_usb_dev_watch *w,
  const char *path,
  uint32_t event_mask,
  uint64_t user_key,
  uint32_t flags,
  os_usb_dev_state_info *out_initial)
{
  if (out_initial != NULL)
    {
      memset(out_initial, 0, sizeof(*out_initial));
    }

  _OS_WAITSET_BIND_WATCH(ws, w, path, OS_FAMILY_USB_DEV, event_mask,
                         OS_USB_DEV_EV_ALL, user_key, flags,
                         _os_waitset_usb_dev_watch_on_event,
                         OS_WAITSET_TARGET_PATH, path, path,
                         os_usb_dev_watch_path(w->target.path, &w->listener,
                                               event_mask, out_initial));
}

static inline os_result os_waitset_usb_dev_watch_bind_device(
  os_waitset *ws,
  os_waitset_usb_dev_watch *w,
  const struct os_device_desc *dev,
  uint32_t event_mask,
  uint64_t user_key,
  uint32_t flags,
  os_usb_dev_state_info *out_initial)
{
  if (out_initial != NULL)
    {
      memset(out_initial, 0, sizeof(*out_initial));
    }

  _OS_WAITSET_BIND_WATCH(ws, w, dev, OS_FAMILY_USB_DEV, event_mask,
                         OS_USB_DEV_EV_ALL, user_key, flags,
                         _os_waitset_usb_dev_watch_on_event,
                         OS_WAITSET_TARGET_DEVICE, dev, dev,
                         os_usb_dev_watch_device(w->target.dev, &w->listener,
                                                 event_mask, out_initial));
}

static inline os_result os_waitset_usb_dev_watch_unbind(
  os_waitset_usb_dev_watch *w)
{
  _OS_WAITSET_UNBIND_WATCH(w, os_usb_dev_unwatch, os_usb_dev_unwatch_path,
                           os_usb_dev_unwatch_device);
}
#endif

#if !defined(__NuttX__) || defined(CONFIG_OS_BLOCK)
/* 17a. Block Session (OS_FAMILY_BLOCK) - Exclusive session listener */
typedef struct os_waitset_block
{
  os_waitset_entry  entry;
  os_block_listener listener;
  os_block          handle;
  bool              bound;
} os_waitset_block;

static inline void _os_waitset_block_on_event(os_block_listener *self,
                                              uint32_t events)
{
  os_waitset_block *w = OS_CONTAINER_OF(self, os_waitset_block, listener);
  (void)os_waitset_signal(&w->entry, events);
}

static inline os_result os_waitset_block_bind(os_waitset *ws,
                                              os_waitset_block *w,
                                              os_block blk,
                                              uint32_t event_mask,
                                              uint64_t user_key,
                                              uint32_t flags)
{
  _OS_WAITSET_BIND_HANDLE(ws, w, blk, OS_BLOCK_INVALID, OS_FAMILY_BLOCK,
                          event_mask, OS_BLOCK_EV_ALL, user_key, flags,
                          listener, on_event, _os_waitset_block_on_event,
                          os_block_set_listener(blk, &w->listener,
                                                event_mask));
  return OS_RESULT_OK;
}

static inline os_result os_waitset_block_unbind(os_waitset_block *w)
{
  _OS_WAITSET_UNBIND_HANDLE(w, OS_BLOCK_INVALID,
                            os_block_set_listener(w->handle, NULL, 0u));
}

/* 17b. Block Watch (OS_FAMILY_BLOCK) - Non-exclusive media hotplug watcher */
typedef struct os_waitset_block_watch
{
  os_waitset_entry       entry;
  os_block_listener      listener;
  os_waitset_target_kind target_kind;
  union
  {
    os_block_alias               alias;
    const char                  *path;
    const struct os_device_desc *dev;
  } target;
  bool                   bound;
} os_waitset_block_watch;

static inline void _os_waitset_block_watch_on_event(os_block_listener *self,
                                                    uint32_t events)
{
  os_waitset_block_watch *w =
    OS_CONTAINER_OF(self, os_waitset_block_watch, listener);
  (void)os_waitset_signal(&w->entry, events);
}

static inline os_result os_waitset_block_watch_bind(
  os_waitset *ws,
  os_waitset_block_watch *w,
  const os_block_alias *alias,
  uint32_t event_mask,
  uint64_t user_key,
  uint32_t flags,
  os_block_media_state *out_initial)
{
  if (out_initial != NULL)
    {
      memset(out_initial, 0, sizeof(*out_initial));
    }

  _OS_WAITSET_BIND_WATCH(ws, w, alias, OS_FAMILY_BLOCK, event_mask,
                         OS_BLOCK_EV_ALL, user_key, flags,
                         _os_waitset_block_watch_on_event,
                         OS_WAITSET_TARGET_ALIAS, alias, *alias,
                         os_block_watch_media(&w->target.alias, &w->listener,
                                              event_mask, out_initial));
}

static inline os_result os_waitset_block_watch_bind_path(
  os_waitset *ws,
  os_waitset_block_watch *w,
  const char *path,
  uint32_t event_mask,
  uint64_t user_key,
  uint32_t flags,
  os_block_media_state *out_initial)
{
  if (out_initial != NULL)
    {
      memset(out_initial, 0, sizeof(*out_initial));
    }

  _OS_WAITSET_BIND_WATCH(ws, w, path, OS_FAMILY_BLOCK, event_mask,
                         OS_BLOCK_EV_ALL, user_key, flags,
                         _os_waitset_block_watch_on_event,
                         OS_WAITSET_TARGET_PATH, path, path,
                         os_block_watch_media_path(w->target.path,
                                                   &w->listener, event_mask,
                                                   out_initial));
}

static inline os_result os_waitset_block_watch_bind_device(
  os_waitset *ws,
  os_waitset_block_watch *w,
  const struct os_device_desc *dev,
  uint32_t event_mask,
  uint64_t user_key,
  uint32_t flags)
{
  _OS_WAITSET_BIND_WATCH(ws, w, dev, OS_FAMILY_BLOCK, event_mask,
                         OS_BLOCK_EV_ALL, user_key, flags,
                         _os_waitset_block_watch_on_event,
                         OS_WAITSET_TARGET_DEVICE, dev, dev,
                         os_block_watch_media_device(w->target.dev,
                                                     &w->listener,
                                                     event_mask));
}

static inline os_result os_waitset_block_watch_unbind(
  os_waitset_block_watch *w)
{
  _OS_WAITSET_UNBIND_WATCH(w, os_block_unwatch_media,
                           os_block_unwatch_media_path,
                           os_block_unwatch_media_device);
}
#endif

#undef _OS_WAITSET_BIND_HANDLE
#undef _OS_WAITSET_UNBIND_HANDLE
#undef _OS_WAITSET_BIND_WATCH
#undef _OS_WAITSET_UNBIND_WATCH

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_WAITSET_ADAPTERS_H */
