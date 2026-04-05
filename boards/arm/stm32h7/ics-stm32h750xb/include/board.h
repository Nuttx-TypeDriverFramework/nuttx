/****************************************************************************
 * boards/arm/stm32h7/ics-stm32h723zg/include/board.h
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

#ifndef __BOARDS_ARM_STM32H7_ICS_STM32H723ZG_INCLUDE_BOARD_H
#define __BOARDS_ARM_STM32H7_ICS_STM32H723ZG_INCLUDE_BOARD_H

/****************************************************************************
 * Included Files
 ****************************************************************************/

#include <nuttx/config.h>

#ifndef __ASSEMBLY__
#  include <stdint.h>
#endif

// 移植时钟

#define STM32_HSI_FREQUENCY     16000000ul
#define STM32_LSI_FREQUENCY     32000
#define STM32_HSE_FREQUENCY     25000000ul
#define STM32_LSE_FREQUENCY     32768

#define STM32_BOARD_USEHSE

#define STM32_PLLCFG_PLLSRC      RCC_PLLCKSELR_PLLSRC_HSE

#define _PLL1M     5   
#define _PLL1N     192
#define _PLL1P     2
#define _PLL1Q     4
#define _PLL1R     2

#define _PLL2M     5
#define _PLL2N     80
#define _PLL2P     4
#define _PLL2Q     5
#define _PLL2R     2


#define STM32_PLLCFG_PLL1CFG  (RCC_PLLCFGR_PLL1VCOSEL_WIDE | \
                              RCC_PLLCFGR_PLL1RGE_4_8_MHZ | \
                              RCC_PLLCFGR_DIVP1EN | \
                              RCC_PLLCFGR_DIVQ1EN | \
                              RCC_PLLCFGR_DIVR1EN)


#define STM32_PLLCFG_PLL1M       RCC_PLLCKSELR_DIVM1(_PLL1M)
#define STM32_PLLCFG_PLL1N       RCC_PLL1DIVR_N1(_PLL1N)
#define STM32_PLLCFG_PLL1P       RCC_PLL1DIVR_P1(_PLL1P)
#define STM32_PLLCFG_PLL1Q       RCC_PLL1DIVR_Q1(_PLL1Q)
#define STM32_PLLCFG_PLL1R       RCC_PLL1DIVR_R1(_PLL1R)
#define STM32_VCO1_FREQUENCY     ((STM32_HSE_FREQUENCY / _PLL1M) * _PLL1N)      
#define STM32_PLL1P_FREQUENCY    (STM32_VCO1_FREQUENCY / _PLL1P)       
#define STM32_PLL1Q_FREQUENCY    (STM32_VCO1_FREQUENCY / _PLL1Q)      
#define STM32_PLL1R_FREQUENCY    (STM32_VCO1_FREQUENCY / _PLL1R)      
/* PLL2 */

#define STM32_PLLCFG_PLL2CFG (RCC_PLLCFGR_PLL2VCOSEL_WIDE | \
                              RCC_PLLCFGR_PLL2RGE_4_8_MHZ| \
                              RCC_PLLCFGR_DIVP2EN | \
                              RCC_PLLCFGR_DIVQ2EN | \
                              RCC_PLLCFGR_DIVR2EN)
#define STM32_PLLCFG_PLL2M       RCC_PLLCKSELR_DIVM2(_PLL2M)
#define STM32_PLLCFG_PLL2N       RCC_PLL2DIVR_N2(_PLL2N)
#define STM32_PLLCFG_PLL2P       RCC_PLL2DIVR_P2(_PLL2P)
#define STM32_PLLCFG_PLL2Q       RCC_PLL2DIVR_Q2(_PLL2Q)
#define STM32_PLLCFG_PLL2R       RCC_PLL2DIVR_R2(_PLL2R) 

#define STM32_VCO2_FREQUENCY     ((STM32_HSE_FREQUENCY / _PLL2M) * _PLL2N) 
#define STM32_PLL2P_FREQUENCY    (STM32_VCO2_FREQUENCY / _PLL2P)      
#define STM32_PLL2Q_FREQUENCY        (STM32_VCO2_FREQUENCY /_PLL2Q)  
#define STM32_PLL2R_FREQUENCY        (STM32_VCO2_FREQUENCY /_PLL2R)  

/* PLL3 */

#define STM32_PLLCFG_PLL3CFG 0
#define STM32_PLLCFG_PLL3M   0
#define STM32_PLLCFG_PLL3N   0
#define STM32_PLLCFG_PLL3P   0
#define STM32_PLLCFG_PLL3Q   0
#define STM32_PLLCFG_PLL3R   0


#define D1CPRE_PRE            1
#define STM32_RCC_D1CFGR_D1CPRE  (RCC_D1CFGR_D1CPRE_SYSCLK)
#define STM32_SYSCLK_FREQUENCY   (STM32_PLL1P_FREQUENCY)
#define STM32_CPUCLK_FREQUENCY   (STM32_SYSCLK_FREQUENCY / D1CPRE_PRE)

/* Configure Clock Assignments */

#define HPRE_PRE            2
#define STM32_RCC_D1CFGR_HPRE   RCC_D1CFGR_HPRE_SYSCLKd2        /* HCLK  = SYSCLK / 2 */
#define STM32_ACLK_FREQUENCY    (STM32_SYSCLK_FREQUENCY / HPRE_PRE)    /* ACLK in D1, HCLK3 in D1 */
#define STM32_HCLK_FREQUENCY    (STM32_SYSCLK_FREQUENCY / HPRE_PRE)    /* HCLK in D2, HCLK4 in D3 */


#define D2PPRE1_PRE         2
#define STM32_RCC_D2CFGR_D2PPRE1  RCC_D2CFGR_D2PPRE1_HCLKd2       /* PCLK1 = HCLK / 4 */
#define STM32_PCLK1_FREQUENCY     (STM32_HCLK_FREQUENCY/D2PPRE1_PRE)


#define D2PPRE2_PRE         2
#define STM32_RCC_D2CFGR_D2PPRE2  RCC_D2CFGR_D2PPRE2_HCLKd2       /* PCLK2 = HCLK / 4 */
#define STM32_PCLK2_FREQUENCY     (STM32_HCLK_FREQUENCY/D2PPRE2_PRE)


#define D1PPRE_PRE         2
#define STM32_RCC_D1CFGR_D1PPRE   RCC_D1CFGR_D1PPRE_HCLKd2        /* PCLK3 = HCLK / 4 */
#define STM32_PCLK3_FREQUENCY     (STM32_HCLK_FREQUENCY/D1PPRE_PRE)


#define D3PPRE_PRE         2
#define STM32_RCC_D3CFGR_D3PPRE   RCC_D3CFGR_D3PPRE_HCLKd2       /* PCLK4 = HCLK / 4 */
#define STM32_PCLK4_FREQUENCY     (STM32_HCLK_FREQUENCY/D3PPRE_PRE)

#  define STM32_RCC_D2CCIP2R_USBSRC    RCC_D2CCIP2R_USBSEL_HSI48

/* FMC clock source, use STM32_PLL1Q_FREQUENCY  */
#define BOARD_FMC_CLK                   RCC_D1CCIPR_FMCSEL_PLL2

/* BOARD_FMC_SDCR1 - Initial value for SDRAM control registers for SDRAM
 *      bank 1. Note bank 2 isn't used!
 */

 #define BOARD_FMC_SDCR1  (FMC_SDCR_COLBITS_9|   /* numcols = 9 bits */ \
    FMC_SDCR_ROWBITS_13|  /* numrows = 13 bits */ \
    FMC_SDCR_WIDTH_16|    /* width = 16 bits */ \
    FMC_SDCR_SDCLK_2X|    /* sdclk = 2 hclk */ \
    FMC_SDCR_BANKS_4|     /* 4 internal banks */ \
    FMC_SDCR_BURST_READ|  /* enable burst read */ \
    FMC_SDCR_RPIPE_0|     /* rpipe = 0 hclk */ \
    FMC_SDCR_CASLAT_3)    /* cas latency = 3 cycles */

/* BOARD_FMC_SDTR1 - Initial value for SDRAM timing registers for SDRAM
*      bank 1.
*
* FMC_SDTR_TMRD - Load mode register to active delay
* FMC_SDTR_TXSR - Exit self-refresh delay
* FMC_SDTR_TRAS - Self-refresh time
* FMC_SDTR_TRCD - RCDDelay
* FMC_SDTR_TWR  - Write recovery time
* FMC_SDTR_TRP  - RPDelay
* FMC_SDTR_TRC  - RowCycleDelay
*/
#define BOARD_FMC_SDTR1  (FMC_SDTR_TMRD(2)| /* tMRD     = 2CLK */ \
     FMC_SDTR_TXSR(8)| /* tXSR min = ns */ \
     FMC_SDTR_TRAS(5)| /* tRAS min = ns */ \
     FMC_SDTR_TRC(6)|  /* tRC  min = ns */ \
     FMC_SDTR_TWR(4)|  /* tWR      = ns */ \
     FMC_SDTR_TRP(2)|  /* tRP  min = ns */ \
     FMC_SDTR_TRCD(2)) /* tRCD min = ns */

#define BOARD_FMC_SDRAM_REFR_CYCLES  4096
#define BOARD_FMC_SDRAM_REFR_PERIOD  1000
#define BOARD_FMC_SDRAM_AUTOREFRESH  8
#define BOARD_FMC_SDRAM_MODE         (FMC_SDCMR_MRD_BURST_LENGTH_4| \
                FMC_SDCMR_MRD_BURST_TYPE_SEQUENTIAL| \
                FMC_SDCMR_MRD_CAS_LATENCY_3| \
                FMC_SDCMR_MRD_OPERATING_MODE_STANDARD |\
                FMC_SDCMR_MRD_WRITEBURST_MODE_SINGLE)

#define BOARD_FMC_GPIO_CONFIGS \
( (GPIO_ALT|GPIO_AF12|GPIO_PORTF|GPIO_PIN0)|GPIO_SPEED_100MHz),     /*A0 PF0 */ \
((GPIO_ALT|GPIO_AF12|GPIO_PORTF|GPIO_PIN1)|GPIO_SPEED_100MHz),     /*A1 PF1 */ \
( (GPIO_ALT|GPIO_AF12|GPIO_PORTF|GPIO_PIN2)|GPIO_SPEED_100MHz),     /*A2 PF2 */ \
((GPIO_ALT|GPIO_AF12|GPIO_PORTF|GPIO_PIN3)|GPIO_SPEED_100MHz),     /*A3 PF3 */ \
( (GPIO_ALT|GPIO_AF12|GPIO_PORTF|GPIO_PIN4)|GPIO_SPEED_100MHz),     /*A4 PF4 */ \
((GPIO_ALT|GPIO_AF12|GPIO_PORTF|GPIO_PIN5)|GPIO_SPEED_100MHz),     /*A5 PF5 */ \
((GPIO_ALT|GPIO_AF12|GPIO_PORTF|GPIO_PIN12)|GPIO_SPEED_100MHz),     /*A6 PF12 */ \
((GPIO_ALT|GPIO_AF12|GPIO_PORTF|GPIO_PIN13)|GPIO_SPEED_100MHz),     /*A7 PF13 */ \
((GPIO_ALT|GPIO_AF12|GPIO_PORTF|GPIO_PIN14)|GPIO_SPEED_100MHz),     /*A8 PF14 */ \
((GPIO_ALT|GPIO_AF12|GPIO_PORTF|GPIO_PIN15)|GPIO_SPEED_100MHz),     /*A9 PF15 */ \
((GPIO_ALT|GPIO_AF12|GPIO_PORTG|GPIO_PIN0)|GPIO_SPEED_100MHz),    /*A10 PG0 */ \
((GPIO_ALT|GPIO_AF12|GPIO_PORTG|GPIO_PIN1)|GPIO_SPEED_100MHz),    /*A11 PG1 */ \
((GPIO_ALT|GPIO_AF12|GPIO_PORTG|GPIO_PIN2)|GPIO_SPEED_100MHz),    /*A12 PG2 */ \
((GPIO_ALT|GPIO_AF12|GPIO_PORTD|GPIO_PIN14)|GPIO_SPEED_100MHz),     /*D0 PD14 */ \
((GPIO_ALT|GPIO_AF12|GPIO_PORTD|GPIO_PIN15)|GPIO_SPEED_100MHz),     /*D1 PD15 */ \
((GPIO_ALT|GPIO_AF12|GPIO_PORTD|GPIO_PIN0)|GPIO_SPEED_100MHz),     /*D2 PD0 */ \
((GPIO_ALT|GPIO_AF12|GPIO_PORTD|GPIO_PIN1)|GPIO_SPEED_100MHz),     /*D3 PD1 */ \
((GPIO_ALT|GPIO_AF12|GPIO_PORTE|GPIO_PIN7)|GPIO_SPEED_100MHz),     /*D4 PE7 */ \
((GPIO_ALT|GPIO_AF12|GPIO_PORTE|GPIO_PIN8)|GPIO_SPEED_100MHz),     /*D5 PE8 */ \
((GPIO_ALT|GPIO_AF12|GPIO_PORTE|GPIO_PIN9)|GPIO_SPEED_100MHz),     /*D6 PE9 */ \
((GPIO_ALT|GPIO_AF12|GPIO_PORTE|GPIO_PIN10)|GPIO_SPEED_100MHz),     /*D7 PE10 */ \
((GPIO_ALT|GPIO_AF12|GPIO_PORTE|GPIO_PIN11)|GPIO_SPEED_100MHz),     /* D8 PE11 */ \
((GPIO_ALT|GPIO_AF12|GPIO_PORTE|GPIO_PIN12)|GPIO_SPEED_100MHz),     /* D9 PE12 */ \
((GPIO_ALT|GPIO_AF12|GPIO_PORTE|GPIO_PIN13)|GPIO_SPEED_100MHz),    /*D10 PE13 */ \
((GPIO_ALT|GPIO_AF12|GPIO_PORTE|GPIO_PIN14)|GPIO_SPEED_100MHz),    /*D11 PE14 */ \
((GPIO_ALT|GPIO_AF12|GPIO_PORTE|GPIO_PIN15)|GPIO_SPEED_100MHz),    /*D12 PE15 */ \
((GPIO_ALT|GPIO_AF12|GPIO_PORTD|GPIO_PIN8)|GPIO_SPEED_100MHz),    /*D13 PD8 */ \
((GPIO_ALT|GPIO_AF12|GPIO_PORTD|GPIO_PIN9)|GPIO_SPEED_100MHz),    /*D14 PD9 */ \
((GPIO_ALT|GPIO_AF12|GPIO_PORTD|GPIO_PIN10)|GPIO_SPEED_100MHz),    /*D15 PD10 */ \
((GPIO_ALT|GPIO_AF12|GPIO_PORTE|GPIO_PIN0)|GPIO_SPEED_100MHz),   /*NBL0 PE0 */ \
((GPIO_ALT|GPIO_AF12|GPIO_PORTE|GPIO_PIN1)|GPIO_SPEED_100MHz),   /*NBL1 PE1 */ \
((GPIO_ALT|GPIO_AF12|GPIO_PORTG|GPIO_PIN4)|GPIO_SPEED_100MHz),    /*BA0 PG4 */ \
((GPIO_ALT|GPIO_AF12|GPIO_PORTG|GPIO_PIN5)|GPIO_SPEED_100MHz),    /*BA1 PG5 */ \
((GPIO_ALT|GPIO_AF12|GPIO_PORTG|GPIO_PIN15)|GPIO_SPEED_100MHz), /*SDNCAS PG15 */ \
((GPIO_ALT|GPIO_AF12|GPIO_PORTF|GPIO_PIN11)|GPIO_SPEED_100MHz), /*SDNRAS PF11 */ \
((GPIO_ALT|GPIO_AF12|GPIO_PORTC|GPIO_PIN0)|GPIO_SPEED_100MHz),  /*SDNWE PC0 */ \
( (GPIO_ALT|GPIO_AF12|GPIO_PORTH|GPIO_PIN3)|GPIO_SPEED_100MHz),  /*SDNE PH3 */ \
((GPIO_ALT|GPIO_AF12|GPIO_PORTH|GPIO_PIN2)|GPIO_SPEED_100MHz), /*SDCKE PH2 */ \
((GPIO_ALT|GPIO_AF12|GPIO_PORTG|GPIO_PIN8)|GPIO_SPEED_100MHz)   /*SDCLK PG8 */

#define BOARD_SDRAM_SIZE      32*1024*1024

/* FLASH wait states
 *
 *  ------------ ---------- -----------
 *  Vcore        MAX ACLK   WAIT STATES
 *  ------------ ---------- -----------
 *  1.15-1.26 V     70 MHz    0
 *  (VOS1 level)   140 MHz    1
 *                 210 MHz    2
 *  1.05-1.15 V     55 MHz    0
 *  (VOS2 level)   110 MHz    1
 *                 165 MHz    2
 *                 220 MHz    3
 *  0.95-1.05 V     45 MHz    0
 *  (VOS3 level)    90 MHz    1
 *                 135 MHz    2
 *                 180 MHz    3
 *                 225 MHz    4
 *  ------------ ---------- -----------
 */

#define BOARD_FLASH_WAITSTATES 3

/* SDMMC definitions ********************************************************/


#define STM32_RCC_D1CCIPR_SDMMCSEL  RCC_D1CCIPR_SDMMC_PLL2

//初始化频率不能高于400K，输入频率为Pll2R=((HSE/PLL2M)*PLL2N)/PLL2R 算出来的值为100Mhz, 100M/(125*2)=400K
#define STM32_SDMMC_INIT_CLKDIV     (125 << STM32_SDMMC_CLKCR_CLKDIV_SHIFT)



#define STM32_SDMMC_MMCXFR_CLKDIV   (2 << STM32_SDMMC_CLKCR_CLKDIV_SHIFT)     //计算方法同上100M/(2*2)=50Mhz  反客开发板 使用1 时 挂载不上
#define STM32_SDMMC_SDXFR_CLKDIV    (2 << STM32_SDMMC_CLKCR_CLKDIV_SHIFT)     //计算方法同上100M/(2*2)=50Mhz 反客开发板 使用1 时 挂载不上

//#define STM32_SDMMC_CLKCR_EDGE      STM32_SDMMC_CLKCR_NEGEDGE

/* Ethernet definitions *****************************************************/







/* Button definitions *******************************************************/

/* Alternate function pin selections ****************************************/

/* USART1 ( Console) */

/****************************************************************************
 * Public Data
 ****************************************************************************/



//串口GPIO
#define GPIO_USART1_RX GPIO_USART1_RX_2 |GPIO_SPEED_100MHz
#define GPIO_USART1_TX GPIO_USART1_TX_2|GPIO_SPEED_100MHz


#define DMAMAP_USART1_RX  DMAMAP_DMA12_USART1RX_0
#define DMAMAP_USART1_TX  DMAMAP_DMA12_USART1TX_0


#define STM32_RCC_D2CCIP1R_FDCANSEL RCC_D2CCIP1R_FDCANSEL_PLL2 //pll2q 80Mhz

// H750 用的 SDMMC2  GPIOs
#define GPIO_SDMMC1_D0  (GPIO_ALT|GPIO_AF12|GPIO_PORTC|GPIO_PIN8|GPIO_PULLUP|GPIO_SPEED_100MHz) //D0 PC8
#define GPIO_SDMMC1_D1  (GPIO_ALT|GPIO_AF12|GPIO_PORTC|GPIO_PIN9|GPIO_PULLUP|GPIO_SPEED_100MHz) //D1 PC9
#define GPIO_SDMMC1_D2  (GPIO_ALT|GPIO_AF12|GPIO_PORTC|GPIO_PIN10|GPIO_PULLUP|GPIO_SPEED_100MHz) //D2 PC10
#define GPIO_SDMMC1_D3  (GPIO_ALT|GPIO_AF12|GPIO_PORTC|GPIO_PIN11|GPIO_PULLUP|GPIO_SPEED_100MHz) //D3 PC11
#define GPIO_SDMMC1_CK  (GPIO_ALT|GPIO_AF12|GPIO_PORTC|GPIO_PIN12|GPIO_PULLUP|GPIO_SPEED_100MHz) //CK PC12
#define GPIO_SDMMC1_CMD (GPIO_ALT|GPIO_AF12|GPIO_PORTD|GPIO_PIN2|GPIO_PULLUP|GPIO_SPEED_100MHz) //CMD PD2
#define SDIO_NSD_SUPPORT 0
//#define GPIO_SDIO_NCD      (GPIO_INPUT|GPIO_FLOAT|GPIO_EXTI|GPIO_PORTD|GPIO_PIN12|GPIO_SPEED_100MHz)

//ethernet GPIOs

#define GPIO_ETH_MDC          ((GPIO_ALT|GPIO_AF11|GPIO_PUSHPULL|GPIO_PORTC|GPIO_PIN1)|GPIO_SPEED_100MHz)          /* PC1 */
#define GPIO_ETH_MDIO         ( (GPIO_ALT|GPIO_AF11|GPIO_PUSHPULL|GPIO_PORTA|GPIO_PIN2)|GPIO_SPEED_100MHz)         /* PA2 */
#define GPIO_ETH_RMII_CRS_DV  ((GPIO_ALT|GPIO_AF11|GPIO_PUSHPULL|GPIO_PORTA|GPIO_PIN7)|GPIO_SPEED_100MHz)  /* PA7 */
#define GPIO_ETH_RMII_REF_CLK ((GPIO_ALT|GPIO_AF11|GPIO_PUSHPULL|GPIO_PORTA|GPIO_PIN1)|GPIO_SPEED_100MHz) /* PA1 */
#define GPIO_ETH_RMII_RXD0    ((GPIO_ALT|GPIO_AF11|GPIO_PUSHPULL|GPIO_PORTC|GPIO_PIN4)|GPIO_SPEED_100MHz)    /* PC4 */
#define GPIO_ETH_RMII_RXD1    ((GPIO_ALT|GPIO_AF11|GPIO_PUSHPULL|GPIO_PORTC|GPIO_PIN5)|GPIO_SPEED_100MHz)    /* PC5 */
#define GPIO_ETH_RMII_TXD0    ((GPIO_ALT|GPIO_AF11|GPIO_PUSHPULL|GPIO_PORTG|GPIO_PIN13)|GPIO_SPEED_100MHz)    /* PG13 */
#define GPIO_ETH_RMII_TXD1    ((GPIO_ALT|GPIO_AF11|GPIO_PUSHPULL|GPIO_PORTG|GPIO_PIN14)|GPIO_SPEED_100MHz)    /* PG14 */
#define GPIO_ETH_RMII_TX_EN   ((GPIO_ALT|GPIO_AF11|GPIO_PUSHPULL|GPIO_PORTB|GPIO_PIN11)|GPIO_SPEED_100MHz)   /* PB11 */
#define GPIO_ETH_RESET      (GPIO_OUTPUT|GPIO_OUTPUT_SET|GPIO_PUSHPULL|GPIO_PULLUP|GPIO_SPEED_100MHz|GPIO_PORTD|GPIO_PIN13) /* PD13 */


#define GPIO_OTGFS_DM     ( GPIO_ALT|GPIO_AF10|GPIO_FLOAT|GPIO_PORTA|GPIO_PIN11|GPIO_SPEED_100MHz)    /* PA11 */
#define GPIO_OTGFS_DP     (GPIO_ALT|GPIO_AF10|GPIO_FLOAT|GPIO_PORTA|GPIO_PIN12|GPIO_SPEED_100MHz)    /* PA12 */

/* QSPI Mapping  不使用nuttx驱动框架,除非你很熟悉寄存器,我们这里打算直接用cubemx生成的代码*/
#if 0 
#define GPIO_QSPI_CS  (GPIO_QUADSPI_BK1_NCS_2|GPIO_FLOAT|GPIO_PUSHPULL|GPIO_SPEED_100MHz) /* PG6 */
#define GPIO_QSPI_IO0 (GPIO_QUADSPI_BK1_IO0_1|GPIO_FLOAT|GPIO_PUSHPULL|GPIO_SPEED_100MHz) /* PF8 */
#define GPIO_QSPI_IO1 (GPIO_QUADSPI_BK1_IO1_1|GPIO_FLOAT|GPIO_PUSHPULL|GPIO_SPEED_100MHz) /* PF9 */
#define GPIO_QSPI_IO2 (GPIO_QUADSPI_BK1_IO2_2|GPIO_FLOAT|GPIO_PUSHPULL|GPIO_SPEED_100MHz) /* PF7 */
#define GPIO_QSPI_IO3 (GPIO_QUADSPI_BK1_IO3_3|GPIO_FLOAT|GPIO_PUSHPULL|GPIO_SPEED_100MHz) /* PF6 */
#define GPIO_QSPI_SCK (GPIO_QUADSPI_CLK_2|GPIO_FLOAT|GPIO_PUSHPULL|GPIO_SPEED_100MHz)     /* PF10 */
#endif

#define STM32_RCC_D2CCIP1R_SPI123SRC RCC_D2CCIP1R_SPI123SEL_PLL2
#define GPIO_SPI1_SCK GPIO_SPI1_SCK_1
#define GPIO_SPI1_MISO GPIO_SPI1_MISO_1
#define GPIO_SPI1_MOSI GPIO_SPI1_MOSI_1 
//#define GPIO_SPI1_NSS GPIO_SPI1_NSS_1

#define DMAMAP_SPI1_RX DMAMAP_SPI1_RX_0     /* DMA1 */
#define DMAMAP_SPI1_TX DMAMAP_SPI1_TX_0     /* DMA1 */

//ADC时钟
#define STM32_RCC_D3CCIPR_ADCSRC     RCC_D3CCIPR_ADCSEL_PLL2

//用来挂在procfs的挂载点
#    define STM32_PROCFS_MOUNTPOINT "/proc"

#if defined(CONFIG_STM32H7_SDMMC2)
#  define HAVE_SDIO
#endif

#if defined(CONFIG_DISABLE_MOUNTPOINT) || !defined(CONFIG_MMCSD_SDIO)
#  undef HAVE_SDIO
#endif



#if defined(CONFIG_STM32H7_SDMMC1)
#  define SDMMC1_SLOT  0
#else
#  define SDMMC1_SLOT  1
#endif
#define SDIO_SLOTNO        SDMMC1_SLOT
#define SDIO_MINOR         0


#ifdef HAVE_SDIO
int stm32_sdio_initialize(void);
#endif


#if defined (CONFIG_FAT_DMAMEMORY)
int stm32_dma_alloc_init(void);
#endif

#ifdef CONFIG_ADC
int stm32_adc_setup(void);
#endif


#ifdef CONFIG_STM32H7_SPI
void stm32_spidev_initialize(void);
#endif

int stm32_bringup(void);

#define STM32_SDMMC_DMA_ALLOC(sdmmc_index,size) stm32_sdmmc_dma_alloc(sdmmc_index,size)
#define STM32_SDMMC_DMA_FREE(sdmmc_index,buf)   stm32_sdmmc_dma_free(sdmmc_index,buf)


#ifndef __ASSEMBLY__

#undef EXTERN
#if defined(__cplusplus)
#define EXTERN extern "C"
extern "C"
{
#else
#define EXTERN extern
#endif

/****************************************************************************
 * Public Function Prototypes
 ****************************************************************************/

uint8_t* stm32_sdmmc_dma_alloc(int sdmmc_index,size_t size);
int stm32_sdmmc_dma_free(int sdmmc_index,uint8_t *buf);
int stm32_gpio_initialize(void);

//
#define BOARD_NGPIOIN     1 /* Amount of GPIO Input pins */
#define GPIO_PE2          (GPIO_INPUT | GPIO_PULLUP | GPIO_PORTE | GPIO_PIN2)



#undef EXTERN
#if defined(__cplusplus)
}
#endif

#endif /* __ASSEMBLY__ */
#endif /* __BOARDS_ARM_STM32H7_ICS_STM32H723ZG_INCLUDE_BOARD_H */
