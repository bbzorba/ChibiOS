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
 * @file    ECSPIv1/hal_spi_lld.c
 * @brief   i.MX 8M ECSPI SPI driver low level source.
 * @details Master mode, channel 0, 8-bit frames, interrupt driven FIFO
 *          exchange, no DMA.
 *
 *          GPIO chip select (config hwcs = 0): every frame is its own
 *          8-bit burst: CONREG.SMC = 1 starts a burst as soon as a word is
 *          written to the TX FIFO and BURST_LENGTH = 7 shifts out the 8 low
 *          bits of it. The SS pad is not used (the HAL drives the chip
 *          select as a GPIO; the board code must keep the SS0 pad away
 *          from the ECSPI then), so the gaps the controller may leave
 *          between bursts only stop SCLK for a moment, which SPI slaves do
 *          not mind.
 *
 *          Hardware chip select (hwcs != 0): the whole transfer of n bytes
 *          is ONE burst, BURST_LENGTH = 8 * n - 1, so SS0 stays asserted
 *          for all of it (RM 10.1.2.4.1: SS remains asserted until all bits
 *          of a burst are shifted out). SMC = 0 and the burst is started
 *          with XCH after the TX FIFO has been filled (SS_CTL, which
 *          selects one burst, is ignored when SMC = 1); SS_POL = 0 is
 *          active low, SS_CTL = 0 is a single burst. The bytes are packed
 *          MSB first into 32-bit words, and when 8 * n is not a multiple
 *          of 32 the first word carries the remainder (n % 4 bytes, in its
 *          least significant bits; RM: BURST_LENGTH "contains the 1 LSB in
 *          first word and all 32 bits in second word"). The RX words come
 *          back in the same layout. n is limited to 256 bytes: the TX FIFO
 *          is filled completely before XCH is set and the 64 word RX FIFO
 *          takes the whole answer, with a single interrupt when the last
 *          word has arrived (RX threshold = words - 1).
 *
 *          The driver keeps at most @p MX8MP_SPI_MAX_INFLIGHT words in
 *          flight. The RX FIFO interrupt (RDREN) is armed with a
 *          threshold such that it fires when
 *          min(words in flight, MX8MP_SPI_RX_BATCH) words have arrived,
 *          so the last interrupt of a transfer comes exactly when the last
 *          word arrived. The TC status bit is not used: the reference
 *          manual says it is not a reliable end of transfer indication.
 * @note    Pad multiplexing is done by the board code.
 *
 * @addtogroup SPI
 * @{
 */

#include "hal.h"

#if (HAL_USE_SPI == TRUE) || defined(__DOXYGEN__)

/*===========================================================================*/
/* Driver local definitions.                                                 */
/*===========================================================================*/

/* Vector table offset 0x40 + 4 * IRQ.*/
#define MX8MP_ECSPI1_HANDLER                VectorBC    /* IRQ 31 */
#define MX8MP_ECSPI2_HANDLER                VectorC0    /* IRQ 32 */
#define MX8MP_ECSPI3_HANDLER                VectorC4    /* IRQ 33 */

#define REG(spip, off)  (*(volatile uint32_t *)((spip)->base + (off)))

/* Frame length of one burst, in bits, minus one.*/
#define ECSPI_BURST_8BIT                    (7U << MX8MP_ECSPI_CON_BURST_SHIFT)

/* BURST_LENGTH field for a hardware chip select burst of n bytes.*/
#define ECSPI_BURST_BYTES(n)                (((uint32_t)(n) * 8U - 1U) << \
                                             MX8MP_ECSPI_CON_BURST_SHIFT)

/* Value sent for the frames of receive-only and ignore transfers.*/
#define ECSPI_DUMMY_TX                      0xFFU

/*===========================================================================*/
/* Driver exported variables.                                                */
/*===========================================================================*/

#if MX8MP_SPI_USE_ECSPI1 || defined(__DOXYGEN__)
SPIDriver SPID1;
#endif
#if MX8MP_SPI_USE_ECSPI2 || defined(__DOXYGEN__)
SPIDriver SPID2;
#endif
#if MX8MP_SPI_USE_ECSPI3 || defined(__DOXYGEN__)
SPIDriver SPID3;
#endif

/*===========================================================================*/
/* Driver local variables and types.                                         */
/*===========================================================================*/

/*===========================================================================*/
/* Driver local functions.                                                   */
/*===========================================================================*/

/**
 * @brief   Programs the block from the current configuration.
 * @details Disabling the block resets it, flushes both FIFOs and clears
 *          INTREG and DMAREG. All registers except CONREG read as zero and
 *          ignore writes while the block is disabled, so it is enabled
 *          first.
 */
static void ecspi_configure(SPIDriver *spip) {
  const SPIConfig *cfg = spip->config;
  uint32_t configreg = cfg->mode;
  unsigned i;

  REG(spip, MX8MP_ECSPI_CONREG) = 0U;
  REG(spip, MX8MP_ECSPI_CONREG) = MX8MP_ECSPI_CON_EN;

  /* Master on channel 0. GPIO chip select: burst per frame (SMC), 8 bit
     frames. Hardware chip select: bursts are started with XCH and their
     length is set per transfer.*/
  REG(spip, MX8MP_ECSPI_CONREG) = MX8MP_ECSPI_CON_EN |
                                  MX8MP_ECSPI_CON_CH0_MASTER |
                                  ((cfg->hwcs != 0U) ? 0U :
                                                       MX8MP_ECSPI_CON_SMC) |
                                  ECSPI_BURST_8BIT |
                                  (cfg->clkdiv & 0x0000FF00U);

  /* The inactive SCLK level follows the clock polarity, data idles high.
     SS_POL = 0 (active low) and SS_CTL = 0 (one burst per XCH) are kept at
     their reset value.*/
  if ((configreg & MX8MP_ECSPI_CFG_SCLK_POL) != 0U) {
    configreg |= MX8MP_ECSPI_CFG_SCLK_CTL;
  }
  REG(spip, MX8MP_ECSPI_CONFIGREG) = configreg & (MX8MP_ECSPI_CFG_SCLK_PHA |
                                                  MX8MP_ECSPI_CFG_SCLK_POL |
                                                  MX8MP_ECSPI_CFG_SCLK_CTL);
  REG(spip, MX8MP_ECSPI_PERIODREG) = 0U;
  REG(spip, MX8MP_ECSPI_INTREG)    = 0U;
  REG(spip, MX8MP_ECSPI_DMAREG)    = 0U;

  /* Let the SCLK output settle at its inactive level (a few reference
     clock periods) before the HAL asserts the chip select.*/
  for (i = 0U; i < 32U; i++) {
    (void)REG(spip, MX8MP_ECSPI_STATREG);
  }
}

/**
 * @brief   Moves data between the FIFOs and the buffers.
 * @details Reads what arrived, refills the TX FIFO up to the in flight
 *          limit and arms the RX interrupt for the next wake-up.
 * @return              @p true when the last word has been received.
 */
static bool ecspi_pump(SPIDriver *spip) {
  size_t inflight;
  uint32_t batch;

  /* Receive.*/
  while ((spip->rxleft > 0U) &&
         ((REG(spip, MX8MP_ECSPI_STATREG) & MX8MP_ECSPI_STAT_RR) != 0U)) {
    uint32_t w = REG(spip, MX8MP_ECSPI_RXDATA);

    if (spip->rxp != NULL) {
      *spip->rxp++ = (uint8_t)w;
    }
    spip->rxleft--;
  }

  /* Transmit, as much as the in flight limit allows.*/
  inflight = spip->rxleft - spip->txleft;
  while ((spip->txleft > 0U) && (inflight < MX8MP_SPI_MAX_INFLIGHT)) {
    uint32_t w = ECSPI_DUMMY_TX;

    if (spip->txp != NULL) {
      w = *spip->txp++;
    }
    REG(spip, MX8MP_ECSPI_TXDATA) = w;
    spip->txleft--;
    inflight++;
  }

  if (spip->rxleft == 0U) {
    if ((REG(spip, MX8MP_ECSPI_STATREG) & MX8MP_ECSPI_STAT_RO) != 0U) {
      REG(spip, MX8MP_ECSPI_STATREG) = MX8MP_ECSPI_STAT_RO;
      spip->overflows++;
    }
    return true;
  }

  /* Interrupt when "batch" words are in the RX FIFO: the request is raised
     when the FIFO holds more than RX_THRESHOLD entries.*/
  batch = (inflight < MX8MP_SPI_RX_BATCH) ? (uint32_t)inflight :
                                            MX8MP_SPI_RX_BATCH;
  REG(spip, MX8MP_ECSPI_DMAREG) = MX8MP_ECSPI_DMA_RX_THRESHOLD(batch - 1U);
  return false;
}

/**
 * @brief   Starts a transfer of @p n bytes as ONE burst (hardware chip
 *          select). Transfers of 0 bytes or more than
 *          @p MX8MP_SPI_HWCS_MAX_BYTES are not started.
 */
static void ecspi_hw_start(SPIDriver *spip, size_t n,
                           const uint8_t *txbuf, uint8_t *rxbuf) {
  uint32_t conreg;
  size_t words, first, i, w;

  spip->transfers++;
  osalDbgAssert((n > 0U) && (n <= MX8MP_SPI_HWCS_MAX_BYTES),
                "invalid hardware chip select transfer size");
  if ((n == 0U) || (n > MX8MP_SPI_HWCS_MAX_BYTES)) {
    return;
  }

  words        = (n + 3U) >> 2;
  first        = ((n & 3U) != 0U) ? (n & 3U) : 4U;
  spip->rxp    = rxbuf;
  spip->hwbytes = n;

  conreg = (REG(spip, MX8MP_ECSPI_CONREG) & ~MX8MP_ECSPI_CON_BURST_MASK) |
           ECSPI_BURST_BYTES(n);
  REG(spip, MX8MP_ECSPI_CONREG) = conreg;

  /* Preload the whole burst, first word = the n % 4 leading bytes.*/
  i = 0U;
  for (w = 0U; w < words; w++) {
    size_t cnt = (w == 0U) ? first : 4U;
    uint32_t v = 0U;

    while (cnt-- > 0U) {
      v = (v << 8) | ((txbuf != NULL) ? txbuf[i] : ECSPI_DUMMY_TX);
      i++;
    }
    REG(spip, MX8MP_ECSPI_TXDATA) = v;
  }

  /* One interrupt, when the last word is in the RX FIFO (it signals when
     more than RX_THRESHOLD entries are there).*/
  REG(spip, MX8MP_ECSPI_DMAREG) = MX8MP_ECSPI_DMA_RX_THRESHOLD(words - 1U);
  REG(spip, MX8MP_ECSPI_INTREG) = MX8MP_ECSPI_INT_RDREN;
  REG(spip, MX8MP_ECSPI_CONREG) = conreg | MX8MP_ECSPI_CON_XCH;
}

/**
 * @brief   Completes a hardware chip select burst: unpacks the RX words.
 */
static void ecspi_hw_finish(SPIDriver *spip) {
  size_t words = (spip->hwbytes + 3U) >> 2;
  size_t first = ((spip->hwbytes & 3U) != 0U) ? (spip->hwbytes & 3U) : 4U;
  size_t w;
  uint32_t timeout = 1000U;

  for (w = 0U; w < words; w++) {
    size_t cnt = (w == 0U) ? first : 4U;
    uint32_t v = REG(spip, MX8MP_ECSPI_RXDATA);

    while (cnt-- > 0U) {
      if (spip->rxp != NULL) {
        *spip->rxp++ = (uint8_t)(v >> (8U * cnt));
      }
    }
  }

  /* The last word is in the FIFO when the last SCLK edge is done, SS0 is
     negated a moment later: wait for XCH to clear, so that the next
     transfer (or a restart of the block) cannot cut the deselect short.*/
  while (((REG(spip, MX8MP_ECSPI_CONREG) & MX8MP_ECSPI_CON_XCH) != 0U) &&
         (--timeout > 0U)) {
  }
  if ((REG(spip, MX8MP_ECSPI_STATREG) & MX8MP_ECSPI_STAT_RO) != 0U) {
    REG(spip, MX8MP_ECSPI_STATREG) = MX8MP_ECSPI_STAT_RO;
    spip->overflows++;
  }
}

/**
 * @brief   Starts a transfer of @p n frames. NULL buffers mean dummy data
 *          out and/or discarded data in.
 */
static void ecspi_start(SPIDriver *spip, size_t n,
                        const uint8_t *txbuf, uint8_t *rxbuf) {

  if (spip->config->hwcs != 0U) {
    ecspi_hw_start(spip, n, txbuf, rxbuf);
    return;
  }

  spip->txp      = txbuf;
  spip->rxp      = rxbuf;
  spip->txleft   = n;
  spip->rxleft   = n;
  spip->transfers++;

  (void)ecspi_pump(spip);     /* n > 0: cannot complete here.*/
  REG(spip, MX8MP_ECSPI_INTREG) = MX8MP_ECSPI_INT_RDREN;
}

/**
 * @brief   Common interrupt service routine.
 */
static void ecspi_serve_interrupt(SPIDriver *spip) {

  if (spip->state != SPI_ACTIVE) {
    /* Stray: make sure it stays quiet.*/
    REG(spip, MX8MP_ECSPI_INTREG) = 0U;
    return;
  }

  if (spip->config->hwcs != 0U) {
    /* The only interrupt of a burst: everything has arrived.*/
    REG(spip, MX8MP_ECSPI_INTREG) = 0U;
    ecspi_hw_finish(spip);
    _spi_isr_code(spip);
    return;
  }

  if (ecspi_pump(spip)) {
    REG(spip, MX8MP_ECSPI_INTREG) = 0U;
    _spi_isr_code(spip);
  }
}

/*===========================================================================*/
/* Driver interrupt handlers.                                                */
/*===========================================================================*/

#if MX8MP_SPI_USE_ECSPI1 || defined(__DOXYGEN__)
OSAL_IRQ_HANDLER(MX8MP_ECSPI1_HANDLER) {
  OSAL_IRQ_PROLOGUE();
  ecspi_serve_interrupt(&SPID1);
  OSAL_IRQ_EPILOGUE();
}
#endif

#if MX8MP_SPI_USE_ECSPI2 || defined(__DOXYGEN__)
OSAL_IRQ_HANDLER(MX8MP_ECSPI2_HANDLER) {
  OSAL_IRQ_PROLOGUE();
  ecspi_serve_interrupt(&SPID2);
  OSAL_IRQ_EPILOGUE();
}
#endif

#if MX8MP_SPI_USE_ECSPI3 || defined(__DOXYGEN__)
OSAL_IRQ_HANDLER(MX8MP_ECSPI3_HANDLER) {
  OSAL_IRQ_PROLOGUE();
  ecspi_serve_interrupt(&SPID3);
  OSAL_IRQ_EPILOGUE();
}
#endif

/*===========================================================================*/
/* Driver exported functions.                                                */
/*===========================================================================*/

/**
 * @brief   Low level SPI driver initialization.
 * @details The clock root and gate are enabled in @p spi_lld_start() so a
 *          driver that is never started leaves its ECSPI alone.
 *
 * @notapi
 */
void spi_lld_init(void) {

#if MX8MP_SPI_USE_ECSPI1 == TRUE
  spiObjectInit(&SPID1);
  SPID1.base     = MX8MP_ECSPI1_BASE;
  SPID1.clk_root = MX8MP_ROOT_ECSPI1;
  SPID1.clk_gate = MX8MP_CCGR_ECSPI1;
  SPID1.irq      = ECSPI1_IRQn;
#endif
#if MX8MP_SPI_USE_ECSPI2 == TRUE
  spiObjectInit(&SPID2);
  SPID2.base     = MX8MP_ECSPI2_BASE;
  SPID2.clk_root = MX8MP_ROOT_ECSPI2;
  SPID2.clk_gate = MX8MP_CCGR_ECSPI2;
  SPID2.irq      = ECSPI2_IRQn;
#endif
#if MX8MP_SPI_USE_ECSPI3 == TRUE
  spiObjectInit(&SPID3);
  SPID3.base     = MX8MP_ECSPI3_BASE;
  SPID3.clk_root = MX8MP_ROOT_ECSPI3;
  SPID3.clk_gate = MX8MP_CCGR_ECSPI3;
  SPID3.irq      = ECSPI3_IRQn;
#endif
}

/**
 * @brief   Configures and activates the SPI peripheral.
 *
 * @param[in] spip      pointer to the @p SPIDriver object
 *
 * @notapi
 */
void spi_lld_start(SPIDriver *spip) {

  if (spip->state == SPI_STOP) {
    /* 24 MHz root, gate requested for the M7 domain. Idempotent, and the
       ECSPI block itself is only enabled by ecspi_configure().*/
    mx8mp_clock_enable(spip->clk_root, spip->clk_gate);
    nvicEnableVector(spip->irq, MX8MP_SPI_IRQ_PRIORITY);
  }
  ecspi_configure(spip);
}

/**
 * @brief   Deactivates the SPI peripheral.
 * @details Disabling the block resets it and gates its internal clocks. The
 *          clock root and gate stay on, so that restarting is cheap (the
 *          HAL restarts the driver for every bus ownership change).
 *
 * @param[in] spip      pointer to the @p SPIDriver object
 *
 * @notapi
 */
void spi_lld_stop(SPIDriver *spip) {

  if (spip->state == SPI_READY) {
    REG(spip, MX8MP_ECSPI_INTREG) = 0U;
    REG(spip, MX8MP_ECSPI_CONREG) = 0U;
    nvicDisableVector(spip->irq);
  }
}

/**
 * @brief   Ignores data on the SPI bus.
 * @details Sends 0xFF frames and discards what comes back.
 *
 * @param[in] spip      pointer to the @p SPIDriver object
 * @param[in] n         number of data frames to ignore
 *
 * @notapi
 */
void spi_lld_ignore(SPIDriver *spip, size_t n) {

  ecspi_start(spip, n, NULL, NULL);
}

/**
 * @brief   Exchanges data on the SPI bus.
 *
 * @param[in] spip      pointer to the @p SPIDriver object
 * @param[in] n         number of data frames to send/receive
 * @param[in] txbuf     the pointer to the transmit buffer
 * @param[out] rxbuf    the pointer to the receive buffer
 *
 * @notapi
 */
void spi_lld_exchange(SPIDriver *spip, size_t n,
                      const void *txbuf, void *rxbuf) {

  ecspi_start(spip, n, (const uint8_t *)txbuf, (uint8_t *)rxbuf);
}

/**
 * @brief   Sends data over the SPI bus.
 *
 * @param[in] spip      pointer to the @p SPIDriver object
 * @param[in] n         number of data frames to send
 * @param[in] txbuf     the pointer to the transmit buffer
 *
 * @notapi
 */
void spi_lld_send(SPIDriver *spip, size_t n, const void *txbuf) {

  ecspi_start(spip, n, (const uint8_t *)txbuf, NULL);
}

/**
 * @brief   Receives data from the SPI bus.
 * @details Sends 0xFF frames.
 *
 * @param[in] spip      pointer to the @p SPIDriver object
 * @param[in] n         number of data frames to receive
 * @param[out] rxbuf    the pointer to the receive buffer
 *
 * @notapi
 */
void spi_lld_receive(SPIDriver *spip, size_t n, void *rxbuf) {

  ecspi_start(spip, n, NULL, (uint8_t *)rxbuf);
}

/**
 * @brief   Aborts the ongoing transfer.
 * @details The block is reset (this flushes both FIFOs, even if a burst is
 *          in progress, which is cut short) and programmed again, so the
 *          driver stays usable.
 *
 * @param[in] spip      pointer to the @p SPIDriver object
 *
 * @notapi
 */
void spi_lld_abort(SPIDriver *spip) {

  REG(spip, MX8MP_ECSPI_INTREG) = 0U;
  spip->txleft = 0U;
  spip->rxleft = 0U;
  spip->hwbytes = 0U;
  ecspi_configure(spip);
}

/**
 * @brief   Exchanges one frame using a polled wait.
 * @details Must not be used while an interrupt driven transfer is active.
 *          Gives up and returns 0xFF if no frame arrives (about a
 *          millisecond), instead of hanging.
 *
 * @param[in] spip      pointer to the @p SPIDriver object
 * @param[in] frame     the data frame to send over the SPI bus
 * @return              The received data frame from the SPI bus.
 */
uint8_t spi_lld_polled_exchange(SPIDriver *spip, uint8_t frame) {

  uint32_t timeout = 100000U;

  if (spip->config->hwcs != 0U) {
    /* One 8 bit burst, started by XCH.*/
    uint32_t conreg = (REG(spip, MX8MP_ECSPI_CONREG) &
                       ~MX8MP_ECSPI_CON_BURST_MASK) | ECSPI_BURST_8BIT;

    REG(spip, MX8MP_ECSPI_CONREG) = conreg;
    REG(spip, MX8MP_ECSPI_TXDATA) = frame;
    REG(spip, MX8MP_ECSPI_CONREG) = conreg | MX8MP_ECSPI_CON_XCH;
  }
  else {
    REG(spip, MX8MP_ECSPI_TXDATA) = frame;
  }
  while ((REG(spip, MX8MP_ECSPI_STATREG) & MX8MP_ECSPI_STAT_RR) == 0U) {
    if (--timeout == 0U) {
      /* Block not enabled or clock off: do not hang.*/
      return 0xFFU;
    }
  }
  return (uint8_t)REG(spip, MX8MP_ECSPI_RXDATA);
}

#endif /* HAL_USE_SPI == TRUE */

/** @} */
