/****************************************************************************
 * drivers/net/mse102x.c
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Licensed to the Apache Software Foundation (ASF) under one or more
 * contributor license agreements.  See the NOTICE file distributed with
 * this work for additional information regarding copyright ownership.  The
 * ASF licenses this file to you under the Apache License, Version 2.0 (the
 * "License"); you may not use this file except in compliance with the
 * License.  You may obtain a copy of the License at
 *
 *   http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS, WITHOUT
 * WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.  See the
 * License for the specific language governing permissions and limitations
 * under the License.
 *
 ****************************************************************************/

/****************************************************************************
 * References:
 *   TODO: Add MSE102x Datasheet reference here
 ****************************************************************************/

/****************************************************************************
 * Included Files
 ****************************************************************************/
#include <nuttx/config.h>

#include <stdint.h>
#include <stdbool.h>
#include <time.h>
#include <string.h>
#include <errno.h>
#include <assert.h>
#include <debug.h>
#include <stdlib.h>
#include <arpa/inet.h>
#include <nuttx/arch.h>
#include <nuttx/irq.h>
#include <nuttx/wdog.h>
#include <nuttx/wqueue.h>
#include <nuttx/signal.h>
#include <nuttx/net/ip.h>
#include <nuttx/net/netdev.h>
#include <mse102x.h>
#ifdef CONFIG_NET_PKT
#  include <nuttx/net/pkt.h>
#endif


#ifdef CONFIG_NET_MSE102X
#include "mse102x.port.h"

/****************************************************************************
 * Pre-processor Definitions
 ****************************************************************************/

/* Work queue support is required. */

#if !defined(CONFIG_SCHED_WORKQUEUE)
#  error Work queue support is required in this configuration (CONFIG_SCHED_WORKQUEUE)
#else

/* The low priority work queue is preferred.  If it is not enabled, LPWORK
 * will be the same as HPWORK.
 *
 * NOTE:  However, the network should NEVER run on the high priority work
 * queue!  That queue is intended only to service short back end interrupt
 * processing that never suspends.  Suspending the high priority work queue
 * may bring the system to its knees!
 */

#define ETHWORK HPWORK

/* CONFIG_NET_MSE102X_NINTERFACES determines the number of physical interfaces
 * that will be supported.
 */

#ifndef CONFIG_NET_MSE102X_NINTERFACES
#  define CONFIG_NET_MSE102X_NINTERFACES 1
#endif

/* TX timeout = 1 minute
 * CLK_TCK is the number of clock ticks per second
 */

#define MSE102X_TXTIMEOUT (60 * CLK_TCK)

/* Packet buffer size */

#define PKTBUF_SIZE (MAX_NETDEV_PKTSIZE + CONFIG_NET_GUARDSIZE)

/* This is a helper pointer for accessing the contents of Ethernet header */

#define BUF ((FAR struct eth_hdr_s *)self->m_dev.d_buf)

/* TODO: Define number of TX buffers based on MSE102x memory architecture */
/* MSE102x uses synchronous transmission, so no buffering needed */
#define NUM_TXBUFS 1

/* Minimum Ethernet frame size (without CRC) */
#define ETH_ZLEN 60

/* Max frame we need to stage: worst case pad plus headers */
#define MSE102X_MAX_FRAME_TOTAL \
  (MSE102X_DET_SOF_LEN + CONFIG_NET_ETH_PKTSIZE + ETH_ZLEN + \
   MSE102X_DET_DFT_LEN)

/* MSE102x SPI Interface *****************************************************/

/* MSE102x SPI Protocol Constants (from Linux driver) */
#define MSE102X_DET_CMD           0x0001  /* Command detection header */
#define MSE102X_DET_SOF           0x0002  /* Start of frame marker */
#define MSE102X_DET_DFT           0x55AA  /* Data frame tail marker */

#define MSE102X_CMD_SHIFT         12
#define MSE102X_CMD_RTS           (0x1 << MSE102X_CMD_SHIFT)  /* Ready to Send */
#define MSE102X_CMD_CTR           (0x2 << MSE102X_CMD_SHIFT)  /* Clear to Receive */

#define MSE102X_CMD_MASK          (0xf << MSE102X_CMD_SHIFT)
#define MSE102X_LEN_MASK          ((1 << (MSE102X_CMD_SHIFT - 1)) - 1)

#define MSE102X_DET_CMD_LEN       4   /* Command header length */
#define MSE102X_DET_SOF_LEN       2   /* SOF marker length */
#define MSE102X_DET_DFT_LEN       2   /* DFT marker length */

/* Frame format: [DET_CMD(4)] [DET_SOF(2)] [Ethernet Frame] [DET_DFT(2)] */

/****************************************************************************
 * Private Types
 ****************************************************************************/

/* The mse102x_driver_s encapsulates all state information for a single
 * hardware interface
 */

struct mse102x_driver_s
{
  bool m_bifup;               /* true:ifup false:ifdown */
  struct wdog_s m_txtimeout;  /* TX timeout timer */
  struct work_s m_irqwork;    /* For deferring interrupt work to the work queue */
  struct work_s m_pollwork;   /* For deferring poll work to the work queue */

  /* Ethernet frame transmission buffer management */

  //uint16_t txbuf_offset[NUM_TXBUFS + 1];
  //uint8_t  txbuf_rdptr;
  //uint8_t  txbuf_wrptr;

  /* SPI communication buffers for frame transfers */
  
  uint8_t tx_cmd_buffer[8];             /* TX buffer for SPI transfers */
  uint8_t rx_cmd_buffer[8];             /* RX buffer for SPI transfers */

  /* Staging buffer for framed TX (SOF + frame + pad + DFT) */
  uint8_t tx_frame_buf[MSE102X_MAX_FRAME_TOTAL];

  /* Staging buffer for framed RX (SOF + frame + DFT) */
  uint8_t rx_frame_buf[MSE102X_MAX_FRAME_TOTAL];

  /* This holds the information visible to the NuttX network */

  struct net_driver_s m_dev;  /* Interface understood by the network */
};

/****************************************************************************
 * Private Data
 ****************************************************************************/

/* A single packet buffer is used */

static uint16_t g_pktbuf[CONFIG_NET_MSE102X_NINTERFACES]
                        [(PKTBUF_SIZE + 1) / 2];

/* Driver state structure */

static struct mse102x_driver_s g_mse102x[CONFIG_NET_MSE102X_NINTERFACES];

/****************************************************************************
 * Private Function Prototypes
 ****************************************************************************/

/* Common TX logic */

static int  mse102x_transmit(FAR struct mse102x_driver_s *priv);
static int  mse102x_txpoll(FAR struct net_driver_s *dev);

/* Interrupt handling */

static void mse102x_reply(FAR struct mse102x_driver_s *priv);
static void mse102x_receive(FAR struct mse102x_driver_s *priv);
static void mse102x_txdone(FAR struct mse102x_driver_s *priv);

static void mse102x_interrupt_work(FAR void *arg);

/* Watchdog timer expirations */

static void mse102x_txtimeout_work(FAR void *arg);
static void mse102x_txtimeout_expiry(wdparm_t arg);

/* NuttX callback functions */

static int  mse102x_ifup(FAR struct net_driver_s *dev);
static int  mse102x_ifdown(FAR struct net_driver_s *dev);

static void mse102x_txavail_work(FAR void *arg);
static int  mse102x_txavail(FAR struct net_driver_s *dev);

#if defined(CONFIG_NET_MCASTGROUP) || defined(CONFIG_NET_ICMPv6)
static int  mse102x_addmac(FAR struct net_driver_s *dev,
              FAR const uint8_t *mac);
#ifdef CONFIG_NET_MCASTGROUP
static int  mse102x_rmmac(FAR struct net_driver_s *dev,
              FAR const uint8_t *mac);
#endif
#endif
#ifdef CONFIG_NETDEV_IOCTL
static int  mse102x_ioctl(FAR struct net_driver_s *dev, int cmd,
              unsigned long arg);
#endif

/****************************************************************************
 * Private Functions
 ****************************************************************************/

/* Hardware interface to MSE102x ********************************************/

/****************************************************************************
 * Name: mse102x_reset
 *
 * Description:
 *   Apply the hardware reset sequence to the MSE102x.
 *
 * Input Parameters:
 *   self  - The respective mse102x device
 *   keep  - Whether the hardware reset shall be left asserted.
 *
 * Assumptions:
 *   This function must only be called in interrupt context, if argument
 *   keep is set to false (otherwise it sleeps, which is not allowed in
 *   interrupt context).
 *
 ****************************************************************************/

static void mse102x_reset(FAR struct mse102x_driver_s *self, bool keep)
{
  /* TODO: Implement MSE102x reset sequence based on datasheet */
  
  //拉高GPIO
  //self->gpio_dev->gp_ops->go_write(self->gpio_dev, true); //保持复位
  MSE102X_SET_RESET_PIN(true);

  if (!keep)
    {
      /* TODO: Adjust timing based on MSE102x datasheet requirements */
      nxsched_usleep(1500);   /* Reset cycle time */
      //拉低GPIO 
      MSE102X_SET_RESET_PIN(false);

      /* TODO: Adjust timing based on MSE102x datasheet requirements */
      nxsched_sleep(2);  /* Reset to ready time */
    }
}

/****************************************************************************
 * Name: mse102x_lock
 *
 * Description:
 *   Acquire exclusive access to the MSE102x's SPI bus and configure it
 *   accordingly.
 *
 * Input Parameters:
 *   self  - The respective mse102x device
 *
 ****************************************************************************/

static void mse102x_lock(FAR struct mse102x_driver_s *self)
{

}

/****************************************************************************
 * Name: mse102x_unlock
 *
 * Description:
 *   Relinquish exclusive access to the MSE102x's SPI bus
 *
 * Input Parameters:
 *   self  - The respective mse102x device
 *
 ****************************************************************************/

static void mse102x_unlock(FAR struct mse102x_driver_s *self)
{
  
}

/****************************************************************************
 * Name: mse102x_tx_cmd_spi
 *
 * Description:
 *   Send a command to MSE102x and wait for response.
 *   Frame format: [DET_CMD] [Command with length]
 *
 * Input Parameters:
 *   self - The respective mse102x device
 *   cmd  - Command to send (includes command type and data length)
 *
 ****************************************************************************/

static void mse102x_tx_cmd_spi(FAR struct mse102x_driver_s *self, uint16_t cmd)
{
  uint8_t addr_cntl[4];
  uint16_t *pCmd = (uint16_t *)addr_cntl;

  /* Build command frame: [DET_CMD (0x0001)] [CMD with length] */
  pCmd[0] = HTONS(MSE102X_DET_CMD);
  pCmd[1] = HTONS(cmd);

  Mse102X_Spi_Transfer(addr_cntl, NULL, MSE102X_DET_CMD_LEN);
}

/****************************************************************************
 * Name: mse102x_rx_cmd_spi
 *
 * Description:
 *   Receive command response from MSE102x.
 *   Response format: [DET_CMD] [Response with length]
 *
 * Input Parameters:
 *   self - The respective mse102x device
 *   rxb  - Buffer to receive response (2 bytes)
 *
 * Returned Value:
 *   OK on success, -EIO on error
 *
 ****************************************************************************/

static int mse102x_rx_cmd_spi(FAR struct mse102x_driver_s *self, 
                              FAR uint8_t *rxb)
{
  
  uint16_t *pTx = (uint16_t *)self->tx_cmd_buffer;
  uint16_t *pRx = (uint16_t *)self->rx_cmd_buffer;
  uint16_t det_cmd;

  /* Prepare TX buffer (zeros) */
  pTx[0] = 0;
  pTx[1] = 0;

  Mse102X_Spi_Transfer((uint8_t *)pTx,(uint8_t *)pRx, MSE102X_DET_CMD_LEN);

  /* Check if response contains valid DET_CMD header */
  det_cmd = NTOHS(pRx[0]);
  if (det_cmd != MSE102X_DET_CMD)
    {
      nwarn("Invalid DET_CMD in response: 0x%04x\n", det_cmd);
      return -EIO;
    }

  /* Copy the response command (without DET_CMD header) */
  memcpy(rxb, pRx + 2, 2);

  return OK;
}


/****************************************************************************
 * Name: mse102x_tx_frame_spi
 *
 * Description:
 *   Transmit an Ethernet frame via SPI.
 *   Frame format: [DET_SOF(2)] [Ethernet Frame] [padding] [DET_DFT(2)]
 *
 * Input Parameters:
 *   self   - The respective mse102x device
 *   buffer - Ethernet frame data
 *   len    - Frame length
 *   pad    - Padding bytes to add
 *
 * Returned Value:
 *   OK on success, -EIO on error
 *
 ****************************************************************************/

static int mse102x_tx_frame_spi(FAR struct mse102x_driver_s *self,
                                FAR const uint8_t *buffer,
                                uint16_t len,
                                unsigned int pad)
{
  uint16_t total_len;
  int ret = OK;

  /* TODO: Allocate temporary buffer for frame with headers/trailers */
  /* Frame structure: [SOF(2)] [data(len)] [padding(pad)] [DFT(2)] */
  total_len = MSE102X_DET_SOF_LEN + len + pad + MSE102X_DET_DFT_LEN;

  if (total_len > sizeof(self->tx_frame_buf))
    {
      nerr("TX frame too large: %u\n", total_len);
      return -EINVAL;
    }

  /* Build frame with SOF, data, padding, and DFT */
  uint8_t *tx_buf = self->tx_frame_buf;
  uint16_t offset = 0;
  uint16_t *header = (uint16_t *)tx_buf;
  *header = HTONS(MSE102X_DET_SOF);
  offset += MSE102X_DET_SOF_LEN;

  memcpy(tx_buf + offset, buffer, len);
  offset += len;

  if (pad > 0)
    {
      memset(tx_buf + offset, 0, pad);
      offset += pad;
    }

  uint16_t *footer = (uint16_t *)(tx_buf + offset);
  *footer = HTONS(MSE102X_DET_DFT);

  Mse102X_Spi_Transfer(tx_buf, NULL, total_len);

  return ret;
}

/****************************************************************************
 * Name: mse102x_rx_frame_spi
 *
 * Description:
 *   Receive an Ethernet frame via SPI.
 *   Frame format: [DET_SOF(2)] [Ethernet Frame] [DET_DFT(2)]
 *
 * Input Parameters:
 *   self      - The respective mse102x device
 *   buff      - Buffer to receive frame
 *   frame_len - Expected frame length (without SOF/DFT)
 *   drop      - If true, frame is dropped (but still received to clear buffer)
 *
 * Returned Value:
 *   OK on success, -EIO on error
 *
 ****************************************************************************/

static int mse102x_rx_frame_spi(FAR struct mse102x_driver_s *self,
                                FAR uint8_t *buff,
                                unsigned int frame_len,
                                bool drop)
{
  uint16_t total_len;
  uint16_t sof;
  uint16_t dft;
  int ret = OK;

  total_len = MSE102X_DET_SOF_LEN + frame_len + MSE102X_DET_DFT_LEN;

  if (total_len > sizeof(self->rx_frame_buf))
    {
      nerr("RX frame too large: %u\n", total_len);
      return -EINVAL;
    }

  uint8_t *rx_buf = self->rx_frame_buf;
  
  Mse102X_Spi_Transfer(NULL,rx_buf, total_len);

  if (drop)
    {
      ninfo("Dropping received frame\n");
      return -EINVAL;
    }

  /* Verify SOF marker */
  sof = NTOHS(*(uint16_t *)rx_buf);
  if (sof != MSE102X_DET_SOF)
    {
      nwarn("Invalid SOF marker: 0x%04x (expected 0x%04x)\n", 
            sof, MSE102X_DET_SOF);
      return -EIO;
    }

  /* Copy frame data to output buffer (skip SOF) */
  memcpy(buff, rx_buf + MSE102X_DET_SOF_LEN, frame_len);

  /* Verify DFT marker */
  dft = NTOHS(*(uint16_t *)(rx_buf + MSE102X_DET_SOF_LEN + frame_len));
  if (dft != MSE102X_DET_DFT)
    {
      nwarn("Invalid DFT marker: 0x%04x (expected 0x%04x)\n", 
            dft, MSE102X_DET_DFT);
      return -EIO;
    }

  return ret;
}




/****************************************************************************
 * Name: mse102x_fence
 *
 * Description:
 *   Put the MSE102x into reset and disable respective interrupt handling.
 *
 * Input Parameters:
 *   self - The respective mse102x device
 *
 ****************************************************************************/

static void mse102x_fence(FAR struct mse102x_driver_s *self)
{
  mse102x_reset(self, true);  /* Reset and keep reset asserted */
  self->m_bifup = false;
}

/****************************************************************************
 * Name: mse102x_unfence
 *
 * Description:
 *   Release MSE102x from reset, initialize it and wait up to ten seconds
 *   for link up.
 *
 * Input Parameters:
 *   self - The respective mse102x device
 *
 * Returned Value:
 *   OK in case of success. A negated errno value in case of failure, in
 *   which case the MSE102x is fenced again.
 *
 ****************************************************************************/

static int mse102x_unfence(FAR struct mse102x_driver_s *self)
{
  /* Initialize PHYs, Ethernet interface, and setup Ethernet interrupts */

  mse102x_reset(self, false);  /* Reset sequence and keep reset de-asserted */

  /* TODO: Validate device is responding by sending a command */
  /* This can be done by sending CMD_CTR and checking for response */

  ninfo("MSE102x device initialized\n");

  return OK;
}

/****************************************************************************
 * Name: mse102x_transmit
 *
 * Description:
 *   Start hardware transmission. Called either from the txdone interrupt
 *   handling or from watchdog based polling.
 *   
 *   Protocol: Send CMD_RTS (Ready to Send) with frame length, wait for
 *   CMD_CTR (Clear to Receive) response, then send the frame.
 *
 * Input Parameters:
 *   priv - Reference to the driver state structure
 *
 * Returned Value:
 *   OK on success; a negated errno on failure
 *
 * Assumptions:
 *   The network is locked.
 *
 ****************************************************************************/

static int mse102x_transmit(FAR struct mse102x_driver_s *self)
{
  uint16_t cmd_resp;
  uint16_t frame_len;
  unsigned int pad = 0;
  uint8_t rx_buf[2];
  int retry_count = 0;
  const int MAX_RETRIES = 2; /* Allow retries for up to ~1 second */

  /* Increment statistics */
  NETDEV_TXPACKETS(&self->m_dev);

  frame_len = self->m_dev.d_len;

  /* Ensure minimum frame length (Ethernet minimum is 60 bytes) */
  if (frame_len < ETH_ZLEN)
    {
      pad = ETH_ZLEN - frame_len;
    }

  /* Retry loop: Send CMD_RTS and wait for CMD_CTR response */
  while (retry_count < MAX_RETRIES)
    {
      /* Send RTS command with total frame length (data + padding) */
      mse102x_tx_cmd_spi(self, MSE102X_CMD_RTS | (frame_len + pad));

      /* Wait for CTR response */
      if (mse102x_rx_cmd_spi(self, rx_buf) != OK)
        {
          nwarn("Failed to get CMD response\n");
          retry_count++;
          nxsched_usleep(50000); /* Sleep 50ms and retry */
          continue;
        }

      cmd_resp = NTOHS(*(uint16_t *)rx_buf);

      /* Check if ready to send (CMD_CTR) */
      if (cmd_resp == MSE102X_CMD_CTR)
        {
          break; /* Device is ready to receive frame */
        }

      nwarn("Unexpected response: 0x%04x, retrying...\n", cmd_resp);
      retry_count++;
      nxsched_usleep(20000); /* Sleep 20ms before retry */
    }

  if (retry_count >= MAX_RETRIES)
    {
      nerr("Timeout waiting for device ready\n");
      NETDEV_TXERRORS(&self->m_dev);
      return -ETIMEDOUT;
    }

  /* Now send the actual frame data */
  if (mse102x_tx_frame_spi(self, self->m_dev.d_buf, frame_len, pad) != OK)
    {
      nerr("Failed to transmit frame\n");
      NETDEV_TXERRORS(&self->m_dev);
      return -EIO;
    }

  /* Update statistics */
  NETDEV_TXDONE(&self->m_dev);

#ifdef CONFIG_DEBUG_NET_INFO
  ninfo("Transmitted:", self->m_dev.d_buf, self->m_dev.d_len);
#endif
    //不存在发送超时的场景
  /* Setup the TX timeout watchdog */
  //wd_start(&self->m_txtimeout, MSE102X_TXTIMEOUT,
  //         mse102x_txtimeout_expiry, (wdparm_t)self);
  
  return OK;
}

/****************************************************************************
 * Name: mse102x_txpoll
 *
 * Description:
 *   The transmitter is available, check if the network has any outgoing
 *   packets ready to send. This is a callback from devif_poll().
 *
 * Input Parameters:
 *   dev - Reference to the NuttX driver state structure
 *
 * Returned Value:
 *   OK on success; a negated errno on failure
 *
 * Assumptions:
 *   The network is locked.
 *
 ****************************************************************************/

static int mse102x_txpoll(FAR struct net_driver_s *dev)
{
  FAR struct mse102x_driver_s *self =
    (FAR struct mse102x_driver_s *)dev->d_private;

  /* Send the packet */

  return mse102x_transmit(self);

  /* Check if there is room in the device to hold another packet. */
}
/****************************************************************************
 * Name: mse102x_reply
 *
 * Description:
 *   After a packet has been received and dispatched to the network, it
 *   may return with an outgoing packet. This function checks for that case
 *   and performs the transmission if necessary.
 *
 * Input Parameters:
 *   self - Reference to the driver state structure
 *
 * Returned Value:
 *   None
 *
 * Assumptions:
 *   The network is locked.
 *
 ****************************************************************************/

static void mse102x_reply(FAR struct mse102x_driver_s *self)
{
  /* If the packet dispatch resulted in data that should be sent out on the
   * network, the field d_len will set to a value > 0.
   */

  if (self->m_dev.d_len > 0)
    {
      /* And send the packet */

      mse102x_transmit(self);
    }
}

/****************************************************************************
 * Name: mse102x_receive
 *
 * Description:
 *   An interrupt was received indicating the availability of a new RX packet.
 *   Send CMD_CTR to device, receive CMD_RTS response with frame length.
 *   Then receive the actual frame data.
 *
 * Input Parameters:
 *   priv - Reference to the driver state structure
 *
 * Returned Value:
 *   None
 *
 * Assumptions:
 *   The network is locked.
 *
 ****************************************************************************/

static void mse102x_receive(FAR struct mse102x_driver_s *self)
{
  uint16_t cmd_resp;
  uint16_t rxlen;
  bool drop = false;
  uint8_t rx_buf[2];

  /* Send CTR command to check if data is ready */
  mse102x_tx_cmd_spi(self, MSE102X_CMD_CTR);

  /* Receive response with frame length */
  if (mse102x_rx_cmd_spi(self, rx_buf) != OK)
    {
      nwarn("Failed to receive CMD response\n");
      return;
    }

  cmd_resp = NTOHS(*(uint16_t *)rx_buf);

  /* Check if response is CMD_RTS (Ready to Send) */
  if ((cmd_resp & MSE102X_CMD_MASK) != MSE102X_CMD_RTS)
    {
      /* No frame pending; leave without consuming data */
      ninfo("No RTS, resp=0x%04x\n", cmd_resp);
      return;
    }

  /* Extract frame length from response */
  rxlen = cmd_resp & MSE102X_LEN_MASK;

  /* Validate frame length */
  if (rxlen < ETH_HDRLEN || rxlen > CONFIG_NET_ETH_PKTSIZE)
    {
      nwarn("Invalid frame length: %u\n", rxlen);
      drop = true;
    }

  if (drop)
    {
      /* Must consume frame even if it will be dropped */
      rxlen = CONFIG_NET_ETH_PKTSIZE;
    }

  /* Receive the actual frame data */
  self->m_dev.d_len = rxlen;

  if (mse102x_rx_frame_spi(self, self->m_dev.d_buf, rxlen, drop) != OK)
    {
      NETDEV_RXERRORS(&self->m_dev);
      nwarn("Failed to receive frame\n");
      return;
    }

  if (drop)
    {
      ninfo("Frame dropped due to invalid length\n");
      NETDEV_RXDROPPED(&self->m_dev);
      return;
    }

  /* Update statistics */
  NETDEV_RXPACKETS(&self->m_dev);

#ifdef CONFIG_DEBUG_NET_INFO
  ninfo("Received Packet:",
                  self->m_dev.d_buf,
                  self->m_dev.d_len);
#endif

#ifdef CONFIG_NET_PKT
  /* When packet sockets are enabled, feed the frame into the tap */
  pkt_input(&self->m_dev);
#endif

  /* Dispatch packet based on EtherType */
  switch (BUF->type)
    {
#ifdef CONFIG_NET_IPv4
      case HTONS(ETHTYPE_IP):
        ninfo("IPv4 frame\n");
        NETDEV_RXIPV4(&self->m_dev);
        ipv4_input(&self->m_dev);
        mse102x_reply(self);
        break;
#endif

#ifdef CONFIG_NET_IPv6
      case HTONS(ETHTYPE_IP6):
        ninfo("IPv6 frame\n");
        NETDEV_RXIPV6(&self->m_dev);
        ipv6_input(&self->m_dev);
        mse102x_reply(self);
        break;
#endif

#ifdef CONFIG_NET_ARP
      case HTONS(ETHTYPE_ARP):
        ninfo("ARP frame\n");
        arp_input(&self->m_dev);
        NETDEV_RXARP(&self->m_dev);
        mse102x_reply(self);
        break;
#endif
      default:
        ninfo("Dropped frame\n");
        NETDEV_RXDROPPED(&self->m_dev);
        break;
    }
}

/****************************************************************************
 * Name: mse102x_txdone
 *
 * Description:
 *   An interrupt was received indicating that the last TX packet(s) is done.
 *   For MSE102x, transmission is synchronous, so this may not be called often.
 *
 * Input Parameters:
 *   priv - Reference to the driver state structure
 *
 * Returned Value:
 *   None
 *
 * Assumptions:
 *   The network is locked.
 *
 ****************************************************************************/

static void mse102x_txdone(FAR struct mse102x_driver_s *self)
{
  /* Check for errors and update statistics */

  NETDEV_TXDONE(&self->m_dev);

  /* Cancel the TX timeout timer since transmission is complete */

  wd_cancel(&self->m_txtimeout);

  /* In any event, poll the network for new TX data */

  devif_poll(&self->m_dev, mse102x_txpoll);
}

/****************************************************************************
 * Name: mse102x_interrupt_work
 *
 * Description:
 *   Perform interrupt related work from the worker thread.
 *   MSE102x doesn't have an interrupt status register - we simply try to
 *   receive a packet. If no packet is available, the response will indicate
 *   that (no CMD_RTS).
 *
 * Input Parameters:
 *   arg - The argument passed when work_queue() was called.
 *
 * Returned Value:
 *   OK on success
 *
 * Assumptions:
 *   Runs on a worker thread.
 *
 ****************************************************************************/

static void mse102x_interrupt_work(FAR void *arg)
{
  FAR struct mse102x_driver_s *self = (FAR struct mse102x_driver_s *)arg;

  /* Lock the network and serialize driver operations if necessary. */
  ninfo("MSE102x interrupt work\n");
  netdev_lock(&self->m_dev);

  /* MSE102x receives data via polled mechanism rather than true interrupts.
   * Simply attempt to receive any pending packets.
   */

  mse102x_receive(self);

  netdev_unlock(&self->m_dev);

}

/****************************************************************************
 * Name: mse102x_interrupt
 *
 * Description:
 *   Hardware interrupt handler
 *
 * Input Parameters:
 *   irq     - Number of the IRQ that generated the interrupt
 *   context - Interrupt register state save info (architecture-specific)
 *
 * Returned Value:
 *   OK on success
 *
 * Assumptions:
 *   Runs in the context of a the Ethernet interrupt handler. Local
 *   interrupts are disabled by the interrupt logic.
 *
 ****************************************************************************/

static void mse102x_gpio_interrupt(void *arg)
{
  FAR struct mse102x_driver_s *self = (FAR struct mse102x_driver_s *)arg;

  DEBUGASSERT(self != NULL);
  work_queue(ETHWORK, &self->m_irqwork, mse102x_interrupt_work, self, 0);
}

/****************************************************************************
 * Name: mse102x_txtimeout_work
 *
 * Description:
 *   Perform TX timeout related work from the worker thread
 *
 * Input Parameters:
 *   arg - The argument passed when work_queue() as called.
 *
 * Returned Value:
 *   OK on success
 *
 ****************************************************************************/

static void mse102x_txtimeout_work(FAR void *arg)
{
  FAR struct mse102x_driver_s *self = (FAR struct mse102x_driver_s *)arg;

  /* Lock the network and serialize driver operations if necessary. */

  netdev_lock(&self->m_dev);

  /* Increment statistics and dump debug info */

  NETDEV_TXTIMEOUTS(&self->m_dev);

  /* Then reset the hardware */

  if (mse102x_unfence(self) == OK)
    {
      /* Then poll the network for new XMIT data */

      devif_poll(&self->m_dev, mse102x_txpoll);
    }

  netdev_unlock(&self->m_dev);
}

/****************************************************************************
 * Name: mse102x_txtimeout_expiry
 *
 * Description:
 *   Our TX watchdog timed out. Called from the timer interrupt handler.
 *   The last TX never completed. Reset the hardware and start again.
 *
 * Input Parameters:
 *   arg - The argument
 *
 * Returned Value:
 *   None
 *
 * Assumptions:
 *   Runs in the context of a the timer interrupt handler. Local
 *   interrupts are disabled by the interrupt logic.
 *
 ****************************************************************************/

static void mse102x_txtimeout_expiry(wdparm_t arg)
{
  FAR struct mse102x_driver_s *self = (FAR struct mse102x_driver_s *)arg;

  /* Disable further Ethernet interrupts. */

  mse102x_fence(self);

  /* Schedule to perform the TX timeout processing on the worker thread. */

  work_queue(ETHWORK, &self->m_irqwork, mse102x_txtimeout_work, self, 0);
}

/****************************************************************************
 * Name: mse102x_ifup
 *
 * Description:
 *   NuttX Callback: Bring up the Ethernet interface when an IP address is
 *   provided
 *
 * Input Parameters:
 *   dev - Reference to the NuttX driver state structure
 *
 * Returned Value:
 *   None
 *
 * Assumptions:
 *   The network is locked.
 *
 ****************************************************************************/

static int mse102x_ifup(FAR struct net_driver_s *dev)
{
  FAR struct mse102x_driver_s *self =
    (FAR struct mse102x_driver_s *)dev->d_private;
  int ret;

#ifdef CONFIG_NET_IPv4
  ninfo("Bringing up: %u.%u.%u.%u\n",
        ip4_addr1(dev->d_ipaddr), ip4_addr2(dev->d_ipaddr),
        ip4_addr3(dev->d_ipaddr), ip4_addr4(dev->d_ipaddr));
#endif
#ifdef CONFIG_NET_IPv6
  ninfo("Bringing up: %04x:%04x:%04x:%04x:%04x:%04x:%04x:%04x\n",
        HTONS(dev->d_ipv6addr[0]), HTONS(dev->d_ipv6addr[1]), HTONS(dev->d_ipv6addr[2]),
        HTONS(dev->d_ipv6addr[3]), HTONS(dev->d_ipv6addr[4]), HTONS(dev->d_ipv6addr[5]),
        HTONS(dev->d_ipv6addr[6]), HTONS(dev->d_ipv6addr[7]));
#endif

  /* Initialize PHYs, Ethernet interface, and setup up Ethernet interrupts */

  ret = mse102x_unfence(self);

  if (ret != OK)
    {
      return ret;
    }

  /* Enable the Ethernet interrupt */

  self->m_bifup = true;
  //打开GPIO中断
  //self->gpio_dev->gp_ops->go_enable(self->gpio_dev, true);

  return OK;
}

/****************************************************************************
 * Name: mse102x_ifdown
 *
 * Description:
 *   NuttX Callback: Stop the interface.
 *
 * Input Parameters:
 *   dev - Reference to the NuttX driver state structure
 *
 * Returned Value:
 *   None
 *
 * Assumptions:
 *   The network is locked.
 *
 ****************************************************************************/

static int mse102x_ifdown(FAR struct net_driver_s *dev)
{
  FAR struct mse102x_driver_s *self =
    (FAR struct mse102x_driver_s *)dev->d_private;
  irqstate_t flags;

  /* Disable the Ethernet interrupt */

  flags = enter_critical_section();
  
  //关闭gpio中断
  //self->gpio_dev->gp_ops->go_enable(self->gpio_dev, false);

  /* Cancel the TX timeout timer */

  wd_cancel(&self->m_txtimeout);

  /* Put the device in its reset, non-operational state. */

  mse102x_fence(self);

  /* Mark the device "down" */

  self->m_bifup = false;
  leave_critical_section(flags);
  return OK;
}

/****************************************************************************
 * Name: mse102x_txavail_work
 *
 * Description:
 *   Perform an out-of-cycle poll on the worker thread.
 *
 * Input Parameters:
 *   arg - Reference to the NuttX driver state structure (cast to void*)
 *
 * Returned Value:
 *   None
 *
 * Assumptions:
 *   Runs on a work queue thread.
 *
 ****************************************************************************/

static void mse102x_txavail_work(FAR void *arg)
{
  FAR struct mse102x_driver_s *priv = (FAR struct mse102x_driver_s *)arg;

  /* Lock the network and serialize driver operations if necessary. */

  netdev_lock(&priv->m_dev);

  /* Ignore the notification if the interface is not yet up */

  if (priv->m_bifup)
    {
      /* Check if there is room in the hardware to hold another packet. */

      /* If so, then poll the network for new XMIT data */

      devif_poll(&priv->m_dev, mse102x_txpoll);
    }

  netdev_unlock(&priv->m_dev);
}

/****************************************************************************
 * Name: mse102x_txavail
 *
 * Description:
 *   Driver callback invoked when new TX data is available. This is a
 *   stimulus perform an out-of-cycle poll and, thereby, reduce the TX
 *   latency.
 *
 * Input Parameters:
 *   dev - Reference to the NuttX driver state structure
 *
 * Returned Value:
 *   None
 *
 * Assumptions:
 *   The network is locked.
 *
 ****************************************************************************/

static int mse102x_txavail(FAR struct net_driver_s *dev)
{
  FAR struct mse102x_driver_s *priv =
    (FAR struct mse102x_driver_s *)dev->d_private;

  /* Is our single work structure available? */

  if (work_available(&priv->m_pollwork))
    {
      /* Schedule to serialize the poll on the worker thread. */

      work_queue(ETHWORK, &priv->m_pollwork, mse102x_txavail_work, priv, 0);
    }

  return OK;
}

/****************************************************************************
 * Name: mse102x_addmac
 *
 * Description:
 *   NuttX Callback: Add the specified MAC address to the hardware multicast
 *   address filtering
 *
 * Input Parameters:
 *   dev - Reference to the NuttX driver state structure
 *   mac - The MAC address to be added
 *
 * Returned Value:
 *   Zero (OK) on success; a negated errno value on failure.
 *
 ****************************************************************************/

#if defined(CONFIG_NET_MCASTGROUP) || defined(CONFIG_NET_ICMPv6)
static int mse102x_addmac(FAR struct net_driver_s *dev,
                          FAR const uint8_t *mac)
{
  FAR struct mse102x_driver_s *priv =
    (FAR struct mse102x_driver_s *)dev->d_private;

  /* TODO: Add the MAC address to the hardware multicast routing table */

  UNUSED(priv);
  return OK;
}
#endif

/****************************************************************************
 * Name: mse102x_rmmac
 *
 * Description:
 *   NuttX Callback: Remove the specified MAC address from the hardware
 *   multicast address filtering
 *
 * Input Parameters:
 *   dev - Reference to the NuttX driver state structure
 *   mac - The MAC address to be removed
 *
 * Returned Value:
 *   Zero (OK) on success; a negated errno value on failure.
 *
 ****************************************************************************/

#ifdef CONFIG_NET_MCASTGROUP
static int mse102x_rmmac(FAR struct net_driver_s *dev,
                         FAR const uint8_t *mac)
{
  FAR struct mse102x_driver_s *priv =
    (FAR struct mse102x_driver_s *)dev->d_private;

  /* TODO: Remove the MAC address from the hardware multicast routing table */

  UNUSED(priv);
  return OK;
}
#endif

/****************************************************************************
 * Name: mse102x_ioctl
 *
 * Description:
 *   Handle network IOCTL commands directed to this device.
 *
 * Input Parameters:
 *   dev - Reference to the NuttX driver state structure
 *   cmd - The IOCTL command
 *   arg - The argument for the IOCTL command
 *
 * Returned Value:
 *   OK on success; Negated errno on failure.
 *
 * Assumptions:
 *   The network is locked.
 *
 ****************************************************************************/

#ifdef CONFIG_NETDEV_IOCTL
static int mse102x_ioctl(FAR struct net_driver_s *dev, int cmd,
                         unsigned long arg)
{
  FAR struct mse102x_driver_s *priv =
    (FAR struct mse102x_driver_s *)dev->d_private;
    UNUSED(priv);
  /* Decode and dispatch the driver-specific IOCTL command */

  switch (cmd)
    {
      /* TODO: Add cases here to support the IOCTL commands */

      default:
        nerr("Unrecognized IOCTL command: %d\n", cmd);
        return -ENOTTY;
    }

  return OK;
}
#endif

/****************************************************************************
 * Public Functions
 ****************************************************************************/

/****************************************************************************
 * Name: mse102x_initialize
 *
 * Description:
 *   Initialize the Ethernet controller and driver
 *
 * Parameters:
 *   spi   - A reference to the platform's SPI driver for the MSE102x.
 *   lower - The lower half driver instance for this MSE102x chip.
 *   devno - If more than one MSE102x is supported, then this is the
 *           zero based number that identifies the MSE102x.
 *
 * Returned Value:
 *   OK on success; Negated errno on failure.
 *
 * Assumptions:
 *
 ****************************************************************************/

int mse102x_initialize(void)
{
  FAR struct mse102x_driver_s *self;

  /* Get the interface structure associated with this interface number. */


  self = &g_mse102x[0];

  /* Check if a Ethernet chip is recognized at its I/O base */

  /* TODO: Add chip detection/verification code */

  /* Attach the IRQ to the driver */
  Mse102x_Reset_Pin_Init();
  
  Mse102X_Spi_Init();
  //把gpio中断绑定到mse102x_interrupt函数
  Mse102X_Gpio_Interrupt_Init(mse102x_gpio_interrupt, self);

  
 
  

  /* Initialize the driver structure */

  memset(self, 0, sizeof(struct mse102x_driver_s));
  self->m_dev.d_buf     = (FAR uint8_t *)g_pktbuf[0]; /* Single packet buffer */
  self->m_dev.d_ifup    = mse102x_ifup;                   /* I/F up (new IP address) callback */
  self->m_dev.d_ifdown  = mse102x_ifdown;                 /* I/F down callback */
  self->m_dev.d_txavail = mse102x_txavail;                /* New TX data callback */
#ifdef CONFIG_NET_MCASTGROUP
  self->m_dev.d_addmac  = mse102x_addmac;                 /* Add multicast MAC address */
  self->m_dev.d_rmmac   = mse102x_rmmac;                  /* Remove multicast MAC address */
#endif
#ifdef CONFIG_NETDEV_IOCTL
  self->m_dev.d_ioctl   = mse102x_ioctl;                  /* Handle network IOCTL commands */
#endif
  self->m_dev.d_private = g_mse102x;                      /* Used to recover private state from dev */

  /* Put the interface in the down state. */

  mse102x_ifdown(&self->m_dev);

  /* Register the device with the OS so that socket IOCTLs can be performed */

  netdev_register(&self->m_dev, NET_LL_ETHERNET);
  return OK;
}

#endif /* !defined(CONFIG_SCHED_WORKQUEUE) */

#endif /* CONFIG_NET_MSE102X */