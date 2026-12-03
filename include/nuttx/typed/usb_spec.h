#ifndef __INCLUDE_NUTTX_TYPED_USB_SPEC_H
#define __INCLUDE_NUTTX_TYPED_USB_SPEC_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* =========================================================================
 * Common USB 2.0 enums (shared by Device and future Host stacks)
 * ========================================================================= */

typedef enum os_usb_speed
{
  OS_USB_SPEED_UNKNOWN = 0u,
  OS_USB_SPEED_LOW     = 1u,
  OS_USB_SPEED_FULL    = 2u,
  OS_USB_SPEED_HIGH    = 3u
} os_usb_speed;

typedef enum os_usb_ep_type
{
  OS_USB_EP_TYPE_CONTROL     = 0u,
  OS_USB_EP_TYPE_ISOCHRONOUS = 1u,
  OS_USB_EP_TYPE_BULK        = 2u,
  OS_USB_EP_TYPE_INTERRUPT   = 3u
} os_usb_ep_type;

typedef enum os_usb_dir
{
  OS_USB_DIR_OUT = 0x00u,
  OS_USB_DIR_IN  = 0x80u
} os_usb_dir;

typedef enum os_usb_device_state
{
  OS_USB_STATE_DETACHED   = 0u,
  OS_USB_STATE_ATTACHED   = 1u,
  OS_USB_STATE_POWERED    = 2u,
  OS_USB_STATE_DEFAULT    = 3u,
  OS_USB_STATE_ADDRESS    = 4u,
  OS_USB_STATE_CONFIGURED = 5u,
  OS_USB_STATE_SUSPENDED  = 6u
} os_usb_device_state;

/* =========================================================================
 * USB 2.0 Standard Setup Packet (8 bytes, little-endian on wire)
 * ========================================================================= */

typedef struct os_usb_setup_packet
{
  uint8_t  bm_request_type;
  uint8_t  b_request;
  uint16_t w_value;
  uint16_t w_index;
  uint16_t w_length;
} os_usb_setup_packet;

_Static_assert(sizeof(os_usb_setup_packet) == 8u,
               "os_usb_setup_packet must be exactly 8 bytes");

/* bmRequestType bitfields */
#define OS_USB_REQ_DIR_MASK        0x80u
#define OS_USB_REQ_DIR_OUT         0x00u
#define OS_USB_REQ_DIR_IN          0x80u

#define OS_USB_REQ_TYPE_MASK       0x60u
#define OS_USB_REQ_TYPE_STANDARD   0x00u
#define OS_USB_REQ_TYPE_CLASS      0x20u
#define OS_USB_REQ_TYPE_VENDOR     0x40u

#define OS_USB_REQ_RECIP_MASK      0x1Fu
#define OS_USB_REQ_RECIP_DEVICE    0x00u
#define OS_USB_REQ_RECIP_INTERFACE 0x01u
#define OS_USB_REQ_RECIP_ENDPOINT  0x02u
#define OS_USB_REQ_RECIP_OTHER     0x03u

/* Standard bRequest codes (USB 2.0 Table 9-4) */
#define OS_USB_REQ_GET_STATUS        0x00u
#define OS_USB_REQ_CLEAR_FEATURE     0x01u
#define OS_USB_REQ_SET_FEATURE       0x03u
#define OS_USB_REQ_SET_ADDRESS       0x05u
#define OS_USB_REQ_GET_DESCRIPTOR    0x06u
#define OS_USB_REQ_SET_DESCRIPTOR    0x07u
#define OS_USB_REQ_GET_CONFIGURATION 0x08u
#define OS_USB_REQ_SET_CONFIGURATION 0x09u
#define OS_USB_REQ_GET_INTERFACE     0x0Au
#define OS_USB_REQ_SET_INTERFACE     0x0Bu
#define OS_USB_REQ_SYNCH_FRAME       0x0Cu

/* Standard Feature Selectors (USB 2.0 Table 9-6) */
#define OS_USB_FEAT_ENDPOINT_HALT        0x00u
#define OS_USB_FEAT_DEVICE_REMOTE_WAKEUP 0x01u
#define OS_USB_FEAT_TEST_MODE            0x02u

/* Standard & Class-Specific Descriptor Types */
#define OS_USB_DESC_DEVICE                    0x01u
#define OS_USB_DESC_CONFIGURATION             0x02u
#define OS_USB_DESC_STRING                    0x03u
#define OS_USB_DESC_INTERFACE                 0x04u
#define OS_USB_DESC_ENDPOINT                  0x05u
#define OS_USB_DESC_DEVICE_QUALIFIER          0x06u
#define OS_USB_DESC_OTHER_SPEED_CONFIGURATION 0x07u
#define OS_USB_DESC_INTERFACE_POWER           0x08u
#define OS_USB_DESC_OTG                       0x09u
#define OS_USB_DESC_DEBUG                     0x0Au
#define OS_USB_DESC_IAD                       0x0Bu
#define OS_USB_DESC_BOS                       0x0Fu
#define OS_USB_DESC_DEVICE_CAPABILITY         0x10u
#define OS_USB_DESC_CS_INTERFACE              0x24u
#define OS_USB_DESC_CS_ENDPOINT               0x25u

/* Standard Descriptor Lengths and Byte Offsets */
#define OS_USB_DESC_OFF_LENGTH      0u
#define OS_USB_DESC_OFF_TYPE        1u

#define OS_USB_DEV_DESC_LEN         18u
#define OS_USB_DEV_DESC_OFF_ISERIAL 16u
#define OS_USB_DEV_QUAL_DESC_LEN    10u
#define OS_USB_CFG_DESC_LEN         9u
#define OS_USB_CFG_DESC_OFF_TOTLEN  2u
#define OS_USB_IF_DESC_LEN          9u
#define OS_USB_EP_DESC_LEN          7u
#define OS_USB_IAD_DESC_LEN         8u
#define OS_USB_BOS_DESC_HDR_LEN     5u

/* Standard Packet Sizes */
#define OS_USB_EP0_MPS              64u
#define OS_USB_FS_BULK_MPS          64u
#define OS_USB_HS_BULK_MPS          512u
#define OS_USB_INT_DEFAULT_MPS      16u

/* USB Class Codes */
#define OS_USB_CLASS_CDC            0x02u
#define OS_USB_CLASS_MSC            0x08u
#define OS_USB_CLASS_CDC_DATA       0x0Au
#define OS_USB_CLASS_MISC           0xEFu
#define OS_USB_CLASS_VENDOR         0xFFu

#define OS_USB_SUBCLASS_ACM         0x02u
#define OS_USB_SUBCLASS_NCM         0x0Du
#define OS_USB_SUBCLASS_SCSI        0x06u
#define OS_USB_PROTOCOL_BOT         0x50u
#define OS_USB_PROTOCOL_NTB         0x01u

/* =========================================================================
 * CDC-ACM & CDC-NCM Class Requests and Constants
 * ========================================================================= */

#define OS_USB_CDC_REQ_SET_LINE_CODING         0x20u
#define OS_USB_CDC_REQ_GET_LINE_CODING         0x21u
#define OS_USB_CDC_REQ_SET_CONTROL_LINE_STATE  0x22u
#define OS_USB_CDC_REQ_SEND_BREAK              0x23u

#define OS_USB_CDC_REQ_SET_ETH_PACKET_FILTER   0x43u
#define OS_USB_CDC_REQ_GET_NTB_PARAMETERS      0x80u
#define OS_USB_CDC_REQ_GET_NET_ADDRESS         0x81u
#define OS_USB_CDC_REQ_SET_NET_ADDRESS         0x82u
#define OS_USB_CDC_REQ_GET_NTB_FORMAT          0x83u
#define OS_USB_CDC_REQ_SET_NTB_FORMAT          0x84u
#define OS_USB_CDC_REQ_GET_NTB_INPUT_SIZE      0x85u
#define OS_USB_CDC_REQ_SET_NTB_INPUT_SIZE      0x86u
#define OS_USB_CDC_REQ_GET_MAX_DATAGRAM_SIZE   0x87u
#define OS_USB_CDC_REQ_SET_MAX_DATAGRAM_SIZE   0x88u

/* CDC Notifications */
#define OS_USB_CDC_NOTIF_NETWORK_CONNECTION    0x00u
#define OS_USB_CDC_NOTIF_SERIAL_STATE          0x20u
#define OS_USB_CDC_NOTIF_CONN_SPEED_CHANGE     0x2Au

/* CDC-ACM Control Line State bits */
#define OS_USB_CDC_CLS_DTR                     0x0001u
#define OS_USB_CDC_CLS_RTS                     0x0002u

/* CDC-NCM NTB-16 Signatures and Structure Sizes */
#define OS_USB_NCM_NTH16_SIG                   UINT32_C(0x484D434E) /* "NCMH" */
#define OS_USB_NCM_NDP16_NOCRC_SIG             UINT32_C(0x304D434E) /* "NCM0" */
#define OS_USB_NCM_NDP16_CRC_SIG               UINT32_C(0x314D434E) /* "NCM1" */
#define OS_USB_NCM_NTH16_LEN                   12u
#define OS_USB_NCM_NDP16_MIN_LEN               16u
#define OS_USB_NCM_NTB_PARAMS_LEN              28u
#define OS_USB_NCM_FS_LINK_BPS                 UINT32_C(12000000)
#define OS_USB_NCM_HS_LINK_BPS                 UINT32_C(480000000)

/* =========================================================================
 * Mass Storage Class (BOT + SCSI Transparent Command Set) Constants
 * ========================================================================= */

#define OS_USB_MSC_REQ_GET_MAX_LUN             0xFEu
#define OS_USB_MSC_REQ_BOT_RESET               0xFFu

#define OS_USB_MSC_CBW_SIG                     UINT32_C(0x43425355) /* "USBC" */
#define OS_USB_MSC_CSW_SIG                     UINT32_C(0x53425355) /* "USBS" */
#define OS_USB_MSC_CBW_LEN                     31u
#define OS_USB_MSC_CSW_LEN                     13u
#define OS_USB_MSC_CBW_FLAG_DATA_IN            0x80u

#define OS_USB_MSC_CSW_STATUS_PASSED           0x00u
#define OS_USB_MSC_CSW_STATUS_FAILED           0x01u
#define OS_USB_MSC_CSW_STATUS_PHASE_ERROR      0x02u

/* Core SCSI Opcodes */
#define OS_USB_SCSI_TEST_UNIT_READY            0x00u
#define OS_USB_SCSI_REQUEST_SENSE              0x03u
#define OS_USB_SCSI_INQUIRY                    0x12u
#define OS_USB_SCSI_MODE_SENSE_6               0x1Au
#define OS_USB_SCSI_START_STOP_UNIT            0x1Bu
#define OS_USB_SCSI_PREVENT_ALLOW_REMOVAL      0x1Eu
#define OS_USB_SCSI_READ_FORMAT_CAPACITIES     0x23u
#define OS_USB_SCSI_READ_CAPACITY_10           0x25u
#define OS_USB_SCSI_READ_10                    0x28u
#define OS_USB_SCSI_WRITE_10                   0x2Au
#define OS_USB_SCSI_VERIFY_10                  0x2Fu
#define OS_USB_SCSI_SYNCHRONIZE_CACHE_10       0x35u
#define OS_USB_SCSI_MODE_SENSE_10              0x5Au
#define OS_USB_SCSI_REPORT_LUNS                0xA0u

/* SCSI Sense Keys & Common ASC/ASCQ */
#define OS_USB_SCSI_SENSE_NO_SENSE             0x00u
#define OS_USB_SCSI_SENSE_NOT_READY            0x02u
#define OS_USB_SCSI_SENSE_MEDIUM_ERROR         0x03u
#define OS_USB_SCSI_SENSE_HARDWARE_ERROR       0x04u
#define OS_USB_SCSI_SENSE_ILLEGAL_REQUEST      0x05u
#define OS_USB_SCSI_SENSE_UNIT_ATTENTION       0x06u
#define OS_USB_SCSI_SENSE_DATA_PROTECT         0x07u

#define OS_USB_SCSI_ASC_WRITE_ERROR            0x0Cu
#define OS_USB_SCSI_ASC_UNRECOVERED_READ       0x11u
#define OS_USB_SCSI_ASC_INVALID_CMD            0x20u
#define OS_USB_SCSI_ASC_LBA_OUT_OF_RANGE       0x21u
#define OS_USB_SCSI_ASC_INVALID_FIELD_IN_CDB   0x24u
#define OS_USB_SCSI_ASC_WRITE_PROTECTED        0x27u
#define OS_USB_SCSI_ASC_MEDIUM_CHANGED         0x28u
#define OS_USB_SCSI_ASC_MEDIUM_NOT_PRESENT     0x3Au

/* =========================================================================
 * Microsoft OS 2.0 Descriptor Constants
 * ========================================================================= */

#define OS_USB_MSOS20_INDEX_GET_DESC_SET       0x0007u
#define OS_USB_MSOS20_INDEX_SET_ALT_ENUM       0x0008u

#define OS_USB_MSOS20_SET_HEADER_DESC          0x0000u
#define OS_USB_MSOS20_SUBSET_HEADER_CONFIG     0x0001u
#define OS_USB_MSOS20_SUBSET_HEADER_FUNCTION   0x0002u
#define OS_USB_MSOS20_FEATURE_COMPATIBLE_ID    0x0003u
#define OS_USB_MSOS20_FEATURE_REG_PROPERTY     0x0004u
#define OS_USB_MSOS20_REG_MULTI_SZ             0x0007u
#define OS_USB_MSOS20_WIN_VER_BLUE             UINT32_C(0x06030000)

/* =========================================================================
 * Endpoint Address & Safe Endianness Inline Helpers (Zero void*, Alignment-Safe)
 * ========================================================================= */

static inline uint8_t os_usb_ep_num(uint8_t ep_addr)
{
  return (uint8_t)(ep_addr & 0x0Fu);
}

static inline bool os_usb_ep_is_in(uint8_t ep_addr)
{
  return (ep_addr & OS_USB_DIR_IN) != 0u;
}

static inline uint8_t os_usb_ep_addr_in(uint8_t ep_num)
{
  return (uint8_t)((ep_num & 0x0Fu) | OS_USB_DIR_IN);
}

static inline uint8_t os_usb_ep_addr_out(uint8_t ep_num)
{
  return (uint8_t)(ep_num & 0x0Fu);
}

static inline uint16_t os_usb_get_le16(const uint8_t *p)
{
  return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

static inline uint32_t os_usb_get_le32(const uint8_t *p)
{
  return (uint32_t)p[0] |
         ((uint32_t)p[1] << 8) |
         ((uint32_t)p[2] << 16) |
         ((uint32_t)p[3] << 24);
}

static inline void os_usb_put_le16(uint8_t *p, uint16_t v)
{
  p[0] = (uint8_t)(v & 0xFFu);
  p[1] = (uint8_t)((v >> 8) & 0xFFu);
}

static inline void os_usb_put_le32(uint8_t *p, uint32_t v)
{
  p[0] = (uint8_t)(v & 0xFFu);
  p[1] = (uint8_t)((v >> 8) & 0xFFu);
  p[2] = (uint8_t)((v >> 16) & 0xFFu);
  p[3] = (uint8_t)((v >> 24) & 0xFFu);
}

static inline uint16_t os_usb_get_be16(const uint8_t *p)
{
  return (uint16_t)(((uint16_t)p[0] << 8) | (uint16_t)p[1]);
}

static inline uint32_t os_usb_get_be32(const uint8_t *p)
{
  return ((uint32_t)p[0] << 24) |
         ((uint32_t)p[1] << 16) |
         ((uint32_t)p[2] << 8) |
         (uint32_t)p[3];
}

static inline void os_usb_put_be16(uint8_t *p, uint16_t v)
{
  p[0] = (uint8_t)((v >> 8) & 0xFFu);
  p[1] = (uint8_t)(v & 0xFFu);
}

static inline void os_usb_put_be32(uint8_t *p, uint32_t v)
{
  p[0] = (uint8_t)((v >> 24) & 0xFFu);
  p[1] = (uint8_t)((v >> 16) & 0xFFu);
  p[2] = (uint8_t)((v >> 8) & 0xFFu);
  p[3] = (uint8_t)(v & 0xFFu);
}

static inline void os_usb_parse_setup(const uint8_t raw[8],
                                      os_usb_setup_packet *out)
{
  out->bm_request_type = raw[0];
  out->b_request = raw[1];
  out->w_value = os_usb_get_le16(&raw[2]);
  out->w_index = os_usb_get_le16(&raw[4]);
  out->w_length = os_usb_get_le16(&raw[6]);
}

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_USB_SPEC_H */
