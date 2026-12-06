#ifndef __INCLUDE_NUTTX_TYPED_BACKEND_USB_MSC_STORAGE_H
#define __INCLUDE_NUTTX_TYPED_BACKEND_USB_MSC_STORAGE_H

#ifndef OS_TYPED_ALLOW_STORAGE_HEADERS
#  error "<nuttx/typed/backend/usb_msc_storage.h> may only be included by generated firmware code or the kernel USB_MSC family runtime."
#endif

#include <nuttx/typed/backend/usb_dev.h>
#include <nuttx/typed/block.h>
#include <nuttx/typed/driver.h>
#include <nuttx/typed/platform.h>
#include <nuttx/typed/usb_msc.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct os_usb_msc_hw_config
{
  uint8_t reserved;
} os_usb_msc_hw_config;

OS_DRIVER_DECLARE(os_usb_msc_driver, os_usb_msc_hw_config);

typedef struct os_usb_msc_family_config_t
{
  const char *vendor_str;   /* 8B ASCII Inquiry Vendor */
  const char *product_str;  /* 16B ASCII Inquiry Product */
  const char *revision_str; /* 4B ASCII Inquiry Revision */
  uint8_t    *io_buf;       /* CRefStorage: cache-line-aligned, N * 512 (default 4096B) */
  uint32_t    io_buf_bytes;
  uint8_t    *cbw_csw_buf;  /* CRefStorage: cache-line-aligned, >= max(hs_mps, 64) */
  uint32_t    cbw_csw_bytes;
  uint16_t    fs_mps;
  uint16_t    hs_mps;
  uint8_t     first_interface;
  uint8_t     ep_bulk_in;
  uint8_t     ep_bulk_out;
} os_usb_msc_family_config_t;

struct os_usb_msc_port
{
  const os_device_desc       *dev;
  os_usb_dev_port            *parent;
  os_usb_function             fn;
  os_usb_msc_family_config_t  config;

  uint16_t                    slot_index;
  uint16_t                    generation;
  uint16_t                    active_mps;

  bool                        initialized;
  bool                        registered;
  bool                        open;
  bool                        closing;
  bool                        resetting;
  bool                        configured;

  /* Attached block media state (default: empty card slot) */
  os_block                    blk;
  bool                        media_attached;
  bool                        media_read_only;
  bool                        host_ejected;
  bool                        ua_pending;
  bool                        prevent_removal;
  bool                        media_removed_pending;
  const struct os_device_desc *block_watch_dev;
  uint64_t                    sector_count;
  uint32_t                    sector_bytes;

  /* SCSI sense state (Fixed Format, cleared after REQUEST_SENSE) */
  uint8_t                     sense_key;
  uint8_t                     sense_asc;
  uint8_t                     sense_ascq;

  /* BOT transport state */
  uint8_t                     bot_stage;
  bool                        bot_reset_received;
  bool                        need_reset_in_halted;
  bool                        need_reset_out_halted;
  uint8_t                     stalled_ep_addr;
  bool                        csw_pending;
  uint8_t                     csw_pending_buf[13];

  bool                        cbw_ready;
  uint32_t                    cbw_rx_len;
  uint8_t                     cbw_raw[31];

  bool                        data_in_done;
  uint32_t                    data_in_xferred;
  bool                        data_out_done;
  uint32_t                    data_out_xferred;
  bool                        csw_in_flight;

  /* Managed service thread state */
  bool                        service_running;
  bool                        service_stop_req;
  bool                        poll_in_progress;

  /* Sticky event bitmap (independent from single-slot listener) */
  uint32_t                    pending_events;
  uint32_t                    event_waiters;
  uint32_t                    bot_waiters;

  /* Statistics */
  uint64_t                    read_sectors;
  uint64_t                    write_sectors;
  uint32_t                    cmd_count;
  uint32_t                    error_count;
  uint32_t                    reset_count;

  /* Synchronization & lifecycle tracking */
  uint32_t                    conn_gen;
  uint32_t                    abort_seq;
  uint32_t                    active_ops;
  uint32_t                    callback_running;
  uint32_t                    quiesce_waiters;

  os_usb_msc_listener        *listener;
  uint32_t                    listener_mask;

  _Alignas(uint64_t) uint64_t sync_storage[48];
};

_Static_assert(sizeof(((struct os_usb_msc_port *)0)->sync_storage) ==
                 48u * sizeof(uint64_t),
               "os_usb_msc_port.sync_storage must be 384 bytes");
_Static_assert((offsetof(struct os_usb_msc_port, sync_storage) %
                 _Alignof(uint64_t)) == 0u,
               "os_usb_msc_port.sync_storage must be 8-byte aligned");

typedef struct os_usb_msc_instance
{
  struct os_usb_msc_port port;
} os_usb_msc_instance;

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_BACKEND_USB_MSC_STORAGE_H */
