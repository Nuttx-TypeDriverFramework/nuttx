#ifndef __INCLUDE_NUTTX_TYPED_BACKEND_NETDEV_BRIDGE_H
#define __INCLUDE_NUTTX_TYPED_BACKEND_NETDEV_BRIDGE_H

#include <nuttx/config.h>
#include <nuttx/typed/types.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#ifndef CONFIG_OS_NETDEV_BRIDGE_MAX_TX_SLOTS
#  define CONFIG_OS_NETDEV_BRIDGE_MAX_TX_SLOTS 16
#endif

#define OS_NETDEV_BRIDGE_MAX_TX_SLOTS ((uint32_t)CONFIG_OS_NETDEV_BRIDGE_MAX_TX_SLOTS)
#define OS_NETDEV_BRIDGE_MAX_RX_QUOTA 128u

_Static_assert(OS_NETDEV_BRIDGE_MAX_TX_SLOTS >= 2u &&
                 OS_NETDEV_BRIDGE_MAX_TX_SLOTS <= 128u,
               "OS_NETDEV_BRIDGE_MAX_TX_SLOTS must be in [2, 128]");

/* Note: os_netdev_bridge does not support CONFIG_NET_VLAN (enforced at build
 * time in netdev_bridge.c).
 */

typedef enum os_netdev_bridge_wq
{
  OS_NETDEV_BRIDGE_WQ_HPWORK = 0u,
  OS_NETDEV_BRIDGE_WQ_LPWORK = 1u
} os_netdev_bridge_wq;

typedef struct os_netdev_bridge os_netdev_bridge;

typedef struct os_netdev_bridge_ops
{
  os_result (*ifup)(os_netdev_bridge *bridge);
  void      (*ifdown)(os_netdev_bridge *bridge);
  os_result (*tx_begin)(os_netdev_bridge *bridge, uint32_t frame_len,
                        uint8_t **out_dst, uint32_t *out_token);
  /* tx_commit() always consumes token regardless of return status; bridge
   * never invokes tx_abort() after tx_commit().
   */
  os_result (*tx_commit)(os_netdev_bridge *bridge, uint32_t frame_len,
                         uint32_t token);
  void      (*tx_abort)(os_netdev_bridge *bridge, uint32_t token);
  uint32_t  (*tx_reclaim_poll)(os_netdev_bridge *bridge); /* Returns newly completed TX frame count (optional, NULL = txdone only) */
  bool      (*rx_peek)(os_netdev_bridge *bridge, const uint8_t **out_frame,
                       uint16_t *out_len, uint32_t *out_token);
  /* Returns true when the peeked token is committed for delivery; false causes
   * the bridge to free the copied netpkt and drop the frame.
   */
  bool      (*rx_consume)(os_netdev_bridge *bridge, uint32_t token, bool delivered);
#ifdef CONFIG_NET_MCASTGROUP
  os_result (*addmac)(os_netdev_bridge *bridge, const uint8_t mac[6]);
  os_result (*rmmac)(os_netdev_bridge *bridge, const uint8_t mac[6]);
#endif
} os_netdev_bridge_ops;

typedef struct os_netdev_bridge_config
{
  const char          *ifname_prefix;
  uint8_t              mac[6];
  uint16_t             mtu;        /* 0 = default 1500, else 68..1500 */
  uint8_t              tx_quota;   /* 1..OS_NETDEV_BRIDGE_MAX_TX_SLOTS */
  uint8_t              rx_quota;   /* 1..OS_NETDEV_BRIDGE_MAX_RX_QUOTA */
  os_netdev_bridge_wq  work_queue;
  uint8_t              err_domain; /* OS_DOMAIN_NET or OS_DOMAIN_USB */
} os_netdev_bridge_config;

typedef enum os_netdev_bridge_state
{
  OS_NETDEV_BRIDGE_IDLE       = 0u,
  OS_NETDEV_BRIDGE_BUSY       = 1u,
  OS_NETDEV_BRIDGE_REGISTERED = 2u
} os_netdev_bridge_state;

struct os_netdev_bridge
{
  const os_netdev_bridge_ops *ops;
  char                        ifname[16];
  uint8_t                     reg_state; /* os_netdev_bridge_state (atomic) */
  _Alignas(uint64_t) uint64_t priv_storage[104u + OS_NETDEV_BRIDGE_MAX_TX_SLOTS]; /* _Static_assert verified */
};

_Static_assert(sizeof(((struct os_netdev_bridge *)0)->priv_storage) ==
                 (104u + OS_NETDEV_BRIDGE_MAX_TX_SLOTS) * sizeof(uint64_t),
               "os_netdev_bridge.priv_storage size mismatch");
_Static_assert((offsetof(struct os_netdev_bridge, priv_storage) %
                 _Alignof(uint64_t)) == 0u,
               "os_netdev_bridge.priv_storage must be uint64_t aligned");

static inline bool os_netdev_bridge_is_valid_prefix(const char *prefix)
{
  size_t len = 0u;

  if (prefix == NULL)
    {
      return false;
    }

  while (prefix[len] != '\0')
    {
      char c = prefix[len];
      bool is_alpha = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z');
      if (!is_alpha || len >= 10u)
        {
          return false;
        }
      len++;
    }

  return len >= 1u && len <= 10u;
}

static inline bool os_netdev_bridge_is_registered(
  const os_netdev_bridge *bridge)
{
  return bridge != NULL &&
         __atomic_load_n(&bridge->reg_state, __ATOMIC_ACQUIRE) ==
           (uint8_t)OS_NETDEV_BRIDGE_REGISTERED;
}

os_result os_netdev_bridge_register(os_netdev_bridge *bridge,
                                    const os_netdev_bridge_ops *ops,
                                    const os_netdev_bridge_config *cfg);
void      os_netdev_bridge_unregister(os_netdev_bridge *bridge);
void      os_netdev_bridge_set_carrier(os_netdev_bridge *bridge, bool up);
void      os_netdev_bridge_rxready(os_netdev_bridge *bridge);
void      os_netdev_bridge_txdone(os_netdev_bridge *bridge);
void      os_netdev_bridge_txdone_n(os_netdev_bridge *bridge, uint32_t count);

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_BACKEND_NETDEV_BRIDGE_H */
