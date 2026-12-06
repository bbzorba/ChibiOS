/*
    ChibiOS - Copyright (C) 2006-2026 Giovanni Di Sirio.

    Licensed under the Apache License, Version 2.0 (the "License");
    you may not use this file except in compliance with the License.
    You may obtain a copy of the License at

        http://www.apache.org/licenses/LICENSE-2.0

    Unless required by applicable law or agreed to in writing, software
    distributed under the License is distributed on an "AS IS" BASIS,
    WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
    See the License for the specific language governing permissions and
    limitations under the License.
*/

/**
 * @file    ECSPIv1/hal_spi_lld.h
 * @brief   i.MX 8M ECSPI SPI driver low level header.
 * @details SPID1..SPID3 are ECSPI1..ECSPI3, master mode only, channel 0,
 *          no DMA. Two chip select styles, chosen per configuration
 *          (@p hwcs): a GPIO handled by the SPI_SELECT_MODE of the HAL
 *          (8-bit bursts), or the ECSPI's own SS0 pad (one burst per
 *          transfer, see hal_spi_lld.c).
 *
 * @addtogroup SPI
 * @{
 */

#ifndef HAL_SPI_LLD_H
#define HAL_SPI_LLD_H

#if (HAL_USE_SPI == TRUE) || defined(__DOXYGEN__)

/*===========================================================================*/
/* Driver constants.                                                         */
/*===========================================================================*/

/**
 * @brief   Circular mode is not supported, but the flag also enables
 *          @p spiAbort(), which portable code (ArduPilot) uses for
 *          transfer time-outs.
 */
#define SPI_SUPPORTS_CIRCULAR               TRUE

/**
 * @name    ECSPI registers and bits
 * @{
 */
#define MX8MP_ECSPI_RXDATA                  0x00U
#define MX8MP_ECSPI_TXDATA                  0x04U
#define MX8MP_ECSPI_CONREG                  0x08U
#define MX8MP_ECSPI_CONFIGREG               0x0CU
#define MX8MP_ECSPI_INTREG                  0x10U
#define MX8MP_ECSPI_DMAREG                  0x14U
#define MX8MP_ECSPI_STATREG                 0x18U
#define MX8MP_ECSPI_PERIODREG               0x1CU
#define MX8MP_ECSPI_TESTREG                 0x20U

/* CONREG.*/
#define MX8MP_ECSPI_CON_EN                  (1U << 0)
#define MX8MP_ECSPI_CON_XCH                 (1U << 2)
#define MX8MP_ECSPI_CON_SMC                 (1U << 3)
#define MX8MP_ECSPI_CON_CH0_MASTER          (1U << 4)
#define MX8MP_ECSPI_CON_POST_SHIFT          8U
#define MX8MP_ECSPI_CON_PRE_SHIFT           12U
#define MX8MP_ECSPI_CON_BURST_SHIFT         20U
#define MX8MP_ECSPI_CON_BURST_MASK          (0xFFFU << MX8MP_ECSPI_CON_BURST_SHIFT)
/* CONFIGREG, channel 0 bits.*/
#define MX8MP_ECSPI_CFG_SCLK_PHA            (1U << 0)
#define MX8MP_ECSPI_CFG_SCLK_POL            (1U << 4)
#define MX8MP_ECSPI_CFG_SCLK_CTL            (1U << 20)
/* INTREG.*/
#define MX8MP_ECSPI_INT_RDREN               (1U << 4)
/* STATREG.*/
#define MX8MP_ECSPI_STAT_TE                 (1U << 0)
#define MX8MP_ECSPI_STAT_TF                 (1U << 2)
#define MX8MP_ECSPI_STAT_RR                 (1U << 3)
#define MX8MP_ECSPI_STAT_RO                 (1U << 6)
/* DMAREG: RXFIFO threshold, request when more entries than this.*/
#define MX8MP_ECSPI_DMA_RX_THRESHOLD(n)     ((uint32_t)(n) << 16)
/** @} */

/**
 * @name    SPI clock divider helpers
 * @details SCLK = 24 MHz / ((pre + 1) * 2^post). Use
 *          @p MX8MP_ECSPI_DIV(pre, post) with pre = 1..16, post = 0..15 to
 *          build the @p clkdiv field of the configuration.
 * @{
 */
#define MX8MP_ECSPI_DIV(pre, post)                                          \
  ((((uint32_t)(pre) - 1U) << MX8MP_ECSPI_CON_PRE_SHIFT) |                  \
   ((uint32_t)(post) << MX8MP_ECSPI_CON_POST_SHIFT))
/** @} */

/*===========================================================================*/
/* Driver pre-compile time settings.                                         */
/*===========================================================================*/

/**
 * @name    Configuration options
 * @{
 */
#if !defined(MX8MP_SPI_USE_ECSPI1) || defined(__DOXYGEN__)
#define MX8MP_SPI_USE_ECSPI1                FALSE
#endif
#if !defined(MX8MP_SPI_USE_ECSPI2) || defined(__DOXYGEN__)
#define MX8MP_SPI_USE_ECSPI2                FALSE
#endif
#if !defined(MX8MP_SPI_USE_ECSPI3) || defined(__DOXYGEN__)
#define MX8MP_SPI_USE_ECSPI3                FALSE
#endif

/**
 * @brief   ECSPI interrupt priority level setting.
 */
#if !defined(MX8MP_SPI_IRQ_PRIORITY) || defined(__DOXYGEN__)
#define MX8MP_SPI_IRQ_PRIORITY              10
#endif

/**
 * @brief   Words in flight (written to the TX FIFO, not yet read back from
 *          the RX FIFO). The FIFOs hold 64 words, this keeps the RX FIFO
 *          from overflowing even if an interrupt is late.
 */
#if !defined(MX8MP_SPI_MAX_INFLIGHT) || defined(__DOXYGEN__)
#define MX8MP_SPI_MAX_INFLIGHT              48U
#endif

/**
 * @brief   Longest transfer, in bytes, of a configuration with the hardware
 *          chip select (@p hwcs). The whole burst is preloaded into the
 *          64 word TX FIFO and its answer fits the 64 word RX FIFO, so the
 *          burst never depends on interrupt latency. Longer transfers are
 *          not started (the RM allows up to 512 bytes per burst, but that
 *          needs refills while SS0 is asserted).
 */
#define MX8MP_SPI_HWCS_MAX_BYTES            256U

/**
 * @brief   Words received before the driver wakes up to refill the TX FIFO
 *          (and the number it asks the RX FIFO to hold for the last
 *          interrupt of a transfer).
 */
#if !defined(MX8MP_SPI_RX_BATCH) || defined(__DOXYGEN__)
#define MX8MP_SPI_RX_BATCH                  24U
#endif
/** @} */

/*===========================================================================*/
/* Derived constants and error checks.                                       */
/*===========================================================================*/

#if !MX8MP_SPI_USE_ECSPI1 && !MX8MP_SPI_USE_ECSPI2 && !MX8MP_SPI_USE_ECSPI3
#error "SPI driver activated but no ECSPI peripheral assigned"
#endif

#if MX8MP_SPI_MAX_INFLIGHT > 60U
#error "MX8MP_SPI_MAX_INFLIGHT must leave room in the 64 word FIFOs"
#endif

#if (MX8MP_SPI_RX_BATCH < 1U) || (MX8MP_SPI_RX_BATCH > MX8MP_SPI_MAX_INFLIGHT)
#error "invalid MX8MP_SPI_RX_BATCH"
#endif

/*===========================================================================*/
/* Driver data structures and types.                                         */
/*===========================================================================*/

/**
 * @brief   Type of a structure representing an SPI driver.
 */
typedef struct hal_spi_driver SPIDriver;

/**
 * @brief   Low level fields of the SPI driver structure.
 */
#define spi_lld_driver_fields                                               \
  /* ECSPI registers base.*/                                                \
  uint32_t                  base;                                           \
  /* Clock root and gate indexes.*/                                         \
  uint8_t                   clk_root;                                       \
  uint8_t                   clk_gate;                                       \
  /* NVIC line.*/                                                           \
  uint8_t                   irq;                                            \
  /* Transfer state: words still to write to the TX FIFO and still to */   \
  /* read from the RX FIFO, current buffer positions (NULL: dummy).*/       \
  size_t                    txleft;                                         \
  size_t                    rxleft;                                         \
  const uint8_t             *txp;                                           \
  uint8_t                   *rxp;                                           \
  /* Bytes of the burst in progress (hardware chip select only).*/          \
  size_t                    hwbytes;                                        \
  /* Debug counters: RX FIFO overflows seen, transfers started.*/           \
  uint32_t                  overflows;                                      \
  uint32_t                  transfers;

/**
 * @brief   Low level fields of the SPI configuration structure.
 */
#define spi_lld_config_fields                                               \
  /* CONREG pre and post divider bits, see MX8MP_ECSPI_DIV().*/             \
  uint32_t                  clkdiv;                                         \
  /* CONFIGREG channel 0 mode bits: MX8MP_ECSPI_CFG_SCLK_POL/PHA (SCLK_CTL */\
  /* follows the polarity by itself).*/                                     \
  uint32_t                  mode;                                           \
  /* Non-zero: the ECSPI drives its SS0 pad (active low, asserted for */    \
  /* the whole transfer), the HAL does not select a GPIO.*/                 \
  uint32_t                  hwcs;

/*===========================================================================*/
/* Driver macros.                                                            */
/*===========================================================================*/

/*===========================================================================*/
/* External declarations.                                                    */
/*===========================================================================*/

#if MX8MP_SPI_USE_ECSPI1 && !defined(__DOXYGEN__)
extern SPIDriver SPID1;
#endif

#if MX8MP_SPI_USE_ECSPI2 && !defined(__DOXYGEN__)
extern SPIDriver SPID2;
#endif

#if MX8MP_SPI_USE_ECSPI3 && !defined(__DOXYGEN__)
extern SPIDriver SPID3;
#endif

#ifdef __cplusplus
extern "C" {
#endif
  void spi_lld_init(void);
  void spi_lld_start(SPIDriver *spip);
  void spi_lld_stop(SPIDriver *spip);
  void spi_lld_ignore(SPIDriver *spip, size_t n);
  void spi_lld_exchange(SPIDriver *spip, size_t n,
                        const void *txbuf, void *rxbuf);
  void spi_lld_send(SPIDriver *spip, size_t n, const void *txbuf);
  void spi_lld_receive(SPIDriver *spip, size_t n, void *rxbuf);
  void spi_lld_abort(SPIDriver *spip);
  uint8_t spi_lld_polled_exchange(SPIDriver *spip, uint8_t frame);
#ifdef __cplusplus
}
#endif

#endif /* HAL_USE_SPI == TRUE */

#endif /* HAL_SPI_LLD_H */

/** @} */
