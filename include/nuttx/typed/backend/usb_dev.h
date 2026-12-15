#ifndef __INCLUDE_NUTTX_TYPED_BACKEND_USB_DEV_H
#define __INCLUDE_NUTTX_TYPED_BACKEND_USB_DEV_H

#include <nuttx/config.h>

#include <nuttx/typed/dma.h>
#include <nuttx/typed/backend/console_transport.h>
#include <nuttx/typed/platform.h>
#include <nuttx/typed/types.h>
#include <nuttx/typed/usb_dev.h>
#include <nuttx/typed/usb_spec.h>
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#ifndef CONFIG_OS_USB_DEV_MAX_FUNCTIONS
#  define CONFIG_OS_USB_DEV_MAX_FUNCTIONS 8
#endif
#ifndef CONFIG_OS_USB_DEV_MAX_SERIAL_LEN
#  define CONFIG_OS_USB_DEV_MAX_SERIAL_LEN 32
#endif

#define OS_USB_DEV_MAX_ENDPOINTS   16u
#define OS_USB_DEV_MAX_FUNCTIONS   ((uint32_t)CONFIG_OS_USB_DEV_MAX_FUNCTIONS)
#define OS_USB_DEV_MAX_SERIAL_LEN  ((uint32_t)CONFIG_OS_USB_DEV_MAX_SERIAL_LEN)
#define OS_USB_SETUP_PKT_BYTES     8u

typedef struct os_usb_dev_family_config_t
{
  os_dtb_bytes       device_desc;            /* MaxBytes = 18 */
  os_dtb_bytes       device_qualifier_desc;  /* MaxBytes = 10 (FS-only empty) */
  os_dtb_bytes       fs_config_desc;         /* MaxBytes = 1024 */
  os_dtb_bytes       hs_config_desc;         /* MaxBytes = 1024 (FS-only empty) */
  os_dtb_bytes       bos_desc;               /* MaxBytes = 256 */
  os_dtb_bytes       msos20_desc;            /* MaxBytes = 512 */
  os_dtb_bytes       string_table;           /* MaxBytes = 512 */
  uint8_t           *ep0_buf;                /* CRefStorage: cache-line aligned */
  uint32_t           ep0_buf_bytes;
  uint8_t           *setup_dma_buf;          /* CRefStorage: cache-line aligned */
  uint32_t           setup_dma_buf_bytes;
  os_family_dma_caps dma;                    /* Kernel-managed DMA / IRQ caps */
  uint8_t            msos20_vendor_code;     /* Single-source from Host */
  uint8_t            max_endpoints;          /* Physical bidirectional EPs */
  bool               hs_capable;             /* true=ULPI HS, false=Embedded FS */
} os_usb_dev_family_config_t;

typedef struct os_usb_dev_port os_usb_dev_port;
typedef struct os_usb_udc_backend os_usb_udc_backend;
typedef struct os_usb_function os_usb_function;

typedef struct os_usb_udc_backend_ops
{
  os_result (*start)(os_usb_udc_backend *hw, uintptr_t setup_dma_addr);
  /* Thread-context teardown hook: under CONFIG_SMP=y, MUST mask hardware IRQ
   * sources and invoke os_device_irq_synchronize_all(dev) before returning.
   */
  void      (*stop)(os_usb_udc_backend *hw);
  /* Controller & endpoint hooks below (set_address through ep_abort):
   * - Invoked by usb_dev.c while holding the controller IRQ-safe spinlock.
   * - MUST be strictly non-blocking, MUST NOT invoke
   *   os_device_irq_synchronize_all(dev), and MUST NOT synchronously re-enter
   *   os_usb_udc_on_* upcalls (matching real hardware IRQ-masked semantics
   *   where completion ISRs fire only after leaving the critical section).
   * - For ep_abort(), cross-CPU IRQ quiesce is performed strictly by the
   *   thread-context callers (usb_dev_ep_stop_one / quiesce_and_stop_hw).
   */
  os_result (*set_address)(os_usb_udc_backend *hw, uint8_t addr);
  os_result (*ep0_arm_setup)(os_usb_udc_backend *hw, uintptr_t setup_dma_addr);
  os_result (*ep_open)(os_usb_udc_backend *hw,
                       uint8_t ep_addr,
                       os_usb_ep_type type,
                       uint16_t mps);
  void      (*ep_close)(os_usb_udc_backend *hw, uint8_t ep_addr);
  os_result (*ep_stall)(os_usb_udc_backend *hw, uint8_t ep_addr, bool stall);
  bool      (*ep_is_stalled)(os_usb_udc_backend *hw, uint8_t ep_addr);
  os_result (*ep_tx_irq)(os_usb_udc_backend *hw,
                         uint8_t ep_in,
                         const uint8_t *buf,
                         uint32_t len);
  os_result (*ep_rx_irq)(os_usb_udc_backend *hw,
                         uint8_t ep_out,
                         uint8_t *buf,
                         uint32_t max_len);
  /* DMA endpoint submissions pass safe_dma_addr == 0u with len == 0u for ZLPs
   * (no DMA mapping is created for zero-length transfers). For lengths above
   * the endpoint MPS, backends MUST perform multi-packet segmentation (IN)
   * and coalescing (OUT) up to the requested length / max_len.
   */
  os_result (*ep_tx_dma)(os_usb_udc_backend *hw,
                         uint8_t ep_in,
                         uintptr_t safe_dma_addr,
                         uint32_t len);
  os_result (*ep_rx_dma)(os_usb_udc_backend *hw,
                         uint8_t ep_out,
                         uintptr_t safe_dma_addr,
                         uint32_t max_len);
  void      (*ep_abort)(os_usb_udc_backend *hw, uint8_t ep_addr);
} os_usb_udc_backend_ops;

struct os_usb_udc_backend
{
  const os_usb_udc_backend_ops *ops;
  os_usb_dev_port              *owner;
  uint8_t                       min_setup_slots;
  bool                          set_address_pre_status;
};

/* Composite function callbacks (all MUST be non-reentrant with respect to
 * os_usb_dev_{register,unregister}_function, connect, and disconnect; bind()
 * runs in task context under lifecycle_lock, all other callbacks run either
 * in serialized UDC ISR context under bus_ref or, for on_reset(), in task
 * teardown after bus_ref drains to zero. on_reset() MUST be idempotent and
 * MUST NOT assume fn->parent != NULL).
 */
typedef struct os_usb_function_ops
{
  os_result (*bind)(os_usb_function *fn, os_usb_dev_port *parent);
  os_result (*set_config)(os_usb_function *fn, bool active, os_usb_speed speed);
  os_result (*set_interface)(os_usb_function *fn, uint8_t iface, uint8_t alt);
  os_result (*get_interface)(os_usb_function *fn, uint8_t iface, uint8_t *out_alt);
  os_result (*class_setup)(os_usb_function *fn,
                           const os_usb_setup_packet *setup,
                           uint8_t *data,
                           uint32_t data_len,
                           uint32_t *out_len);
  void      (*on_ep_in_done)(struct os_usb_function *fn,
                             uint8_t ep_addr,
                             uint32_t ep_gen,
                             uint32_t xferred,
                             os_result status);
  void      (*on_ep_out_done)(struct os_usb_function *fn,
                              uint8_t ep_addr,
                              uint32_t ep_gen,
                              uint32_t xferred,
                              os_result status);
  void      (*on_ep_clear_halt)(os_usb_function *fn, uint8_t ep_addr);
  void      (*on_reset)(os_usb_function *fn);
} os_usb_function_ops;

struct os_usb_function
{
  const os_usb_function_ops *ops;
  os_usb_dev_port           *parent;
  uint8_t                    first_interface;
  uint8_t                    interface_count;
};

/* UDC backend registration and serialized ISR-upcall entrypoints.
 * Backends (including CONFIG_SMP=y UDC backends) MUST serialize ALL
 * os_usb_udc_on_*() upcalls per controller port (never narrowing serialization
 * to bus/EP0 upcalls only), and MUST NOT hold any spinlock across
 * os_usb_udc_on_*() because usb_dev.c invokes fn->ops->*, DMA ops, and
 * usb_dev_notify_events() unlocked.
 */

os_result os_usb_dev_register_device(const os_device_desc *dev,
                                     os_usb_udc_backend *hw);

void os_usb_udc_on_reset(os_usb_dev_port *port, os_usb_speed speed);
void os_usb_udc_on_disconnect(os_usb_dev_port *port);
void os_usb_udc_on_suspend(os_usb_dev_port *port);
void os_usb_udc_on_resume(os_usb_dev_port *port);
/* IRQ/FIFO-mode SETUP upcall (rejected when the port operates in DMA mode). */
void os_usb_udc_on_setup(os_usb_dev_port *port,
                         const uint8_t setup_8b[OS_USB_SETUP_PKT_BYTES]);
/* DMA-mode SETUP upcall passing the bus address of the completed 8-byte slot. */
void os_usb_udc_on_setup_dma(os_usb_dev_port *port, uintptr_t setup_bus_addr);
void os_usb_udc_on_ep_in_done(os_usb_dev_port *port,
                              uint8_t ep_in,
                              uint32_t xferred);
void os_usb_udc_on_ep_out_done(os_usb_dev_port *port,
                               uint8_t ep_out,
                               uint32_t xferred);

void os_usb_dev_family_reset(void);
void os_usb_serial_family_reset(void);
void os_usb_bulk_family_reset(void);
void os_usb_msc_family_reset(void);
void os_usb_net_family_reset(void);

extern const os_console_transport_ops g_os_usb_serial_console_ops;

/* Composite function attachment and kernel-managed endpoint transport.
 *
 * Disconnect-First topology contract:
 * - os_usb_dev_register_function() is task-context only (OS_INVALID_CONTEXT in
 *   ISR) and requires the port to be STOPPED (otherwise OS_BUSY /
 *   OS_UNAVAILABLE). fn->ops->bind() runs before inserting fn into the table.
 * - os_usb_dev_unregister_function() is task-context only. If fn is registered
 *   and the port is CONNECTED, it disconnects the whole port first, invokes
 *   on_reset() on all attached os_usb_function instances (including fn), and
 *   emits OS_USB_DEV_EV_DISCONNECTED. Unregistering an unknown fn returns
 *   OS_NOT_FOUND without disrupting a live connection.
 */

os_usb_dev_port *os_usb_dev_port_from_device(const os_device_desc *dev);
os_result os_usb_dev_register_function(os_usb_dev_port *port,
                                       os_usb_function *fn);
os_result os_usb_dev_unregister_function(os_usb_dev_port *port,
                                         os_usb_function *fn);
os_usb_speed os_usb_dev_get_speed(const os_usb_dev_port *port);
bool os_usb_dev_is_configured(const os_usb_dev_port *port);
bool os_usb_dev_uses_dma(const os_usb_dev_port *port);

/* Non-EP0 endpoint transport API (ep_num MUST be in [1, max_endpoints - 1]).
 * EP0 (0x00 / 0x80) is owned exclusively by the USB device core; passing
 * ep_num == 0 returns OS_INVALID_ARGUMENT (or is a no-op for close/abort).
 */
os_result os_usb_dev_ep_open(os_usb_dev_port *port,
                             os_usb_function *owner,
                             uint8_t ep_addr,
                             os_usb_ep_type type,
                             uint16_t mps,
                             uint32_t *out_ep_gen);
void      os_usb_dev_ep_close(os_usb_dev_port *port,
                              uint8_t ep_addr,
                              uint32_t ep_gen);
os_result os_usb_dev_ep_tx(os_usb_dev_port *port,
                           uint8_t ep_in,
                           uint32_t ep_gen,
                           const uint8_t *buf,
                           uint32_t len);
os_result os_usb_dev_ep_rx(os_usb_dev_port *port,
                           uint8_t ep_out,
                           uint32_t ep_gen,
                           uint8_t *buf,
                           uint32_t max_len);
os_result os_usb_dev_ep_stall(os_usb_dev_port *port,
                              uint8_t ep_addr,
                              uint32_t ep_gen,
                              bool stall);
void      os_usb_dev_ep_abort(os_usb_dev_port *port,
                              uint8_t ep_addr,
                              uint32_t ep_gen);

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_BACKEND_USB_DEV_H */
