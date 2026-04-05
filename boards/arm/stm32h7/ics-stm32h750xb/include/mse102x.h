/****************************************************************************
 * include/nuttx/net/mse102x.h
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 ****************************************************************************/

#ifndef __INCLUDE_NUTTX_NET_MSE102X_H
#define __INCLUDE_NUTTX_NET_MSE102X_H

/****************************************************************************
 * Included Files
 ****************************************************************************/

#include <nuttx/config.h>
#include <net/ethernet.h>

/****************************************************************************
 * Pre-processor Definitions
 ****************************************************************************/

/****************************************************************************
 * Type Definitions
 ****************************************************************************/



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
 ****************************************************************************/

int mse102x_initialize(void);

#endif /* __INCLUDE_NUTTX_NET_MSE102X_H */
