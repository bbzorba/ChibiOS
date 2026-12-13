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
 * @file    I2Cv1/hal_i2c_lld.c
 * @brief   i.MX 8M I2C driver low level source.
 * @details Master mode, 7 bit addresses, interrupt driven, no DMA. The
 *          sequence follows the reference manual (17.1.4, figures 17-4 and
 *          17-5):
 *          - start: IEN, IIEN, MSTA and MTX are set, the driver waits for
 *            IBB, then the address byte is written to I2DR;
 *          - every byte (address, data) ends with an interrupt (ICF, IIF),
 *            where the ISR clears IIF, checks IAL and RXAK and starts the
 *            next byte;
 *          - a write followed by a read uses a repeated start (RSTA, then
 *            the address with the read bit);
 *          - receive: after the address of a read MTX is cleared and I2DR
 *            is read once (dummy read) to clock in the first byte; TXAK is
 *            set before the second last byte is read (one byte transfers:
 *            before the dummy read) and MSTA is cleared (stop) before the
 *            last byte is read from I2DR;
 *          - after a stop the thread that waited for the transfer polls
 *            IBB until the bus is idle again.
 *          Registers are accessed as bytes, as Linux does, they are all in
 *          the low byte of the 16 bit registers. The clock root is the
 *          24 MHz oscillator and the SCL divider is selected from the
 *          divider table of the reference manual (IFDR, table 17-1).
 * @note    Pad multiplexing (including SION, which the pads need to feed
 *          the input path of an I2C function) is done by the board code.
 *
 * @addtogroup I2C
 * @{
 */

#include "hal.h"

#if (HAL_USE_I2C == TRUE) || defined(__DOXYGEN__)

/*===========================================================================*/
/* Driver local definitions.                                                 */
/*===========================================================================*/

/* Vector table offset 0x40 + 4 * IRQ.*/
#define MX8MP_I2C1_HANDLER                  VectorCC    /* IRQ 35 */
#define MX8MP_I2C2_HANDLER                  VectorD0    /* IRQ 36 */
#define MX8MP_I2C3_HANDLER                  VectorD4    /* IRQ 37 */
#define MX8MP_I2C4_HANDLER                  VectorD8    /* IRQ 38 */

#define REG8(i2cp, off) (*(volatile uint8_t *)((i2cp)->base + (off)))

/* Transfer phases.*/
#define PH_IDLE                             0U
#define PH_ADDR_W                           1U  /* write address sent       */
#define PH_TX                               2U  /* data byte sent           */
#define PH_ADDR_R                           3U  /* read address sent        */
#define PH_RX                               4U  /* data byte received       */
#define PH_DONE                             5U  /* transfer finished        */

/* Default SCL frequency when the configuration has none.*/
#define I2C_DEFAULT_SPEED                   100000U

#define I2CR_ON                             (MX8MP_I2C_I2CR_IEN |           \
                                             MX8MP_I2C_I2CR_IIEN)

/*===========================================================================*/
/* Driver exported variables.                                                */
/*===========================================================================*/

#if MX8MP_I2C_USE_I2C1 || defined(__DOXYGEN__)
I2CDriver I2CD1;
#endif
#if MX8MP_I2C_USE_I2C2 || defined(__DOXYGEN__)
I2CDriver I2CD2;
#endif
#if MX8MP_I2C_USE_I2C3 || defined(__DOXYGEN__)
I2CDriver I2CD3;
#endif
#if MX8MP_I2C_USE_I2C4 || defined(__DOXYGEN__)
I2CDriver I2CD4;
#endif

/*===========================================================================*/
/* Driver local variables and types.                                         */
/*===========================================================================*/

/* IFDR.IC value and divider (RM table 17-1).*/
static const struct {
  uint16_t  divider;
  uint8_t   ic;
} i2c_dividers[] = {
  {30, 0x00},   {32, 0x01},   {36, 0x02},   {42, 0x03},
  {48, 0x04},   {52, 0x05},   {60, 0x06},   {72, 0x07},
  {80, 0x08},   {88, 0x09},   {104, 0x0A},  {128, 0x0B},
  {144, 0x0C},  {160, 0x0D},  {192, 0x0E},  {240, 0x0F},
  {288, 0x10},  {320, 0x11},  {384, 0x12},  {480, 0x13},
  {576, 0x14},  {640, 0x15},  {768, 0x16},  {960, 0x17},
  {1152, 0x18}, {1280, 0x19}, {1536, 0x1A}, {1920, 0x1B},
  {2304, 0x1C}, {2560, 0x1D}, {3072, 0x1E}, {3840, 0x1F},
  {22, 0x20},   {24, 0x21},   {26, 0x22},   {28, 0x23},
  {32, 0x24},   {36, 0x25},   {40, 0x26},   {44, 0x27},
  {48, 0x28},   {56, 0x29},   {64, 0x2A},   {72, 0x2B},
  {80, 0x2C},   {96, 0x2D},   {112, 0x2E},  {128, 0x2F},
  {160, 0x30},  {192, 0x31},  {224, 0x32},  {256, 0x33},
  {320, 0x34},  {384, 0x35},  {448, 0x36},  {512, 0x37},
  {640, 0x38},  {768, 0x39},  {896, 0x3A},  {1024, 0x3B},
  {1280, 0x3C}, {1536, 0x3D}, {1792, 0x3E}, {2048, 0x3F},
};

/*===========================================================================*/
/* Driver local functions.                                                   */
/*===========================================================================*/

/**
 * @brief   Selects the IFDR value for the requested SCL frequency.
 * @details The smallest divider that gives @p speed or less from the
 *          24 MHz root; the slowest one if none does.
 */
static void i2c_select_divider(I2CDriver *i2cp, uint32_t speed) {
  unsigned i, best = 0U;
  bool found = false;

  if (speed == 0U) {
    speed = I2C_DEFAULT_SPEED;
  }
  for (i = 0U; i < sizeof(i2c_dividers) / sizeof(i2c_dividers[0]); i++) {
    uint32_t d = i2c_dividers[i].divider;

    if ((MX8MP_PERCLK / d) <= speed) {
      if (!found || (d < i2c_dividers[best].divider)) {
        best  = i;
        found = true;
      }
    }
  }
  if (!found) {
    /* Slower than anything the block can do: the largest divider.*/
    for (i = 0U; i < sizeof(i2c_dividers) / sizeof(i2c_dividers[0]); i++) {
      if (i2c_dividers[i].divider > i2c_dividers[best].divider) {
        best = i;
      }
    }
  }
  i2cp->ifdr    = i2c_dividers[best].ic;
  i2cp->divider = i2c_dividers[best].divider;
}

/**
 * @brief   Polls until IBB has the wanted value.
 * @details Bounded by 10 SCL periods plus 100 microseconds, which also
 *          covers a Stop condition and some clock stretching.
 * @return              @p true if IBB reached the wanted value.
 */
static bool i2c_wait_ibb(I2CDriver *i2cp, bool busy) {
  systime_t start = osalOsGetSystemTimeX();
  sysinterval_t limit = OSAL_US2I(100U + (10U * (uint32_t)i2cp->divider) /
                                         (MX8MP_PERCLK / 1000000U));

  do {
    bool ibb = (REG8(i2cp, MX8MP_I2C_I2SR) & MX8MP_I2C_I2SR_IBB) != 0U;

    if (ibb == busy) {
      return true;
    }
  } while ((osalOsGetSystemTimeX() - start) < limit);

  return false;
}

/**
 * @brief   Resets the block and leaves it enabled and idle.
 * @details Disabling IEN resets the block (and drops the bus, a master in
 *          the middle of a byte is cut short), then IFDR is written and the
 *          block is enabled again, without interrupts.
 */
static void i2c_reset(I2CDriver *i2cp) {

  REG8(i2cp, MX8MP_I2C_I2CR) = 0U;
  REG8(i2cp, MX8MP_I2C_IFDR) = i2cp->ifdr;
  REG8(i2cp, MX8MP_I2C_I2SR) = 0U;               /* IIF, IAL: write 0.   */
  REG8(i2cp, MX8MP_I2C_I2CR) = MX8MP_I2C_I2CR_IEN;
  i2cp->phase = PH_IDLE;
}

/**
 * @brief   Ends the transfer from the ISR and wakes up the thread.
 */
static void i2c_finish_isr(I2CDriver *i2cp, bool ok) {

  i2cp->phase = PH_DONE;
  if (ok) {
    _i2c_wakeup_isr(i2cp);
  }
  else {
    _i2c_wakeup_error_isr(i2cp);
  }
}

/**
 * @brief   Generates a Stop condition (MSTA and MTX cleared) from the ISR.
 */
static void i2c_stop_isr(I2CDriver *i2cp) {

  REG8(i2cp, MX8MP_I2C_I2CR) = I2CR_ON;
}

/**
 * @brief   Common interrupt service routine, one interrupt per byte.
 */
static void i2c_serve_interrupt(I2CDriver *i2cp) {
  uint8_t sr = REG8(i2cp, MX8MP_I2C_I2SR);

  /* Clear IIF and IAL (write 0 to them).*/
  REG8(i2cp, MX8MP_I2C_I2SR) = (uint8_t)(sr & ~(MX8MP_I2C_I2SR_IIF |
                                                MX8MP_I2C_I2SR_IAL));

  if ((i2cp->phase == PH_IDLE) || (i2cp->phase == PH_DONE) ||
      ((sr & (MX8MP_I2C_I2SR_IIF | MX8MP_I2C_I2SR_IAL)) == 0U)) {
    /* Stray (a transfer that timed out): nothing to do.*/
    if (i2cp->phase == PH_IDLE) {
      REG8(i2cp, MX8MP_I2C_I2CR) &= (uint8_t)~MX8MP_I2C_I2CR_IIEN;
    }
    return;
  }

  if ((sr & MX8MP_I2C_I2SR_IAL) != 0U) {
    /* Arbitration lost: the hardware cleared MSTA already.*/
    i2cp->errors |= I2C_ARBITRATION_LOST;
    i2c_stop_isr(i2cp);
    i2c_finish_isr(i2cp, false);
    return;
  }

  switch (i2cp->phase) {
  case PH_ADDR_W:
  case PH_TX:
    if ((sr & MX8MP_I2C_I2SR_RXAK) != 0U) {
      /* No acknowledge from the slave (address or data).*/
      i2cp->errors |= I2C_ACK_FAILURE;
      i2c_stop_isr(i2cp);
      i2c_finish_isr(i2cp, false);
    }
    else if (i2cp->txidx < i2cp->txbytes) {
      i2cp->phase = PH_TX;
      REG8(i2cp, MX8MP_I2C_I2DR) = i2cp->txbuf[i2cp->txidx++];
    }
    else if (i2cp->rxbytes > 0U) {
      /* Repeated start, then the address with the read bit.*/
      REG8(i2cp, MX8MP_I2C_I2CR) = I2CR_ON | MX8MP_I2C_I2CR_MSTA |
                                   MX8MP_I2C_I2CR_MTX | MX8MP_I2C_I2CR_RSTA;
      i2cp->phase = PH_ADDR_R;
      REG8(i2cp, MX8MP_I2C_I2DR) = (uint8_t)(i2cp->addr | 1U);
    }
    else {
      i2c_stop_isr(i2cp);
      i2c_finish_isr(i2cp, true);
    }
    break;

  case PH_ADDR_R:
    if ((sr & MX8MP_I2C_I2SR_RXAK) != 0U) {
      i2cp->errors |= I2C_ACK_FAILURE;
      i2c_stop_isr(i2cp);
      i2c_finish_isr(i2cp, false);
    }
    else {
      /* Receive mode, no ACK from us when only one byte is wanted, then a
         dummy read of I2DR starts the first byte.*/
      REG8(i2cp, MX8MP_I2C_I2CR) = I2CR_ON | MX8MP_I2C_I2CR_MSTA |
                                   ((i2cp->rxbytes == 1U) ?
                                    MX8MP_I2C_I2CR_TXAK : 0U);
      i2cp->phase = PH_RX;
      (void)REG8(i2cp, MX8MP_I2C_I2DR);
    }
    break;

  case PH_RX:
    if (i2cp->rxidx == (i2cp->rxbytes - 1U)) {
      /* Last byte: Stop (clear MSTA) before reading it.*/
      i2c_stop_isr(i2cp);
      i2cp->rxbuf[i2cp->rxidx++] = REG8(i2cp, MX8MP_I2C_I2DR);
      i2c_finish_isr(i2cp, true);
    }
    else {
      if (i2cp->rxidx == (i2cp->rxbytes - 2U)) {
        /* Second last byte: NACK the last one.*/
        REG8(i2cp, MX8MP_I2C_I2CR) = I2CR_ON | MX8MP_I2C_I2CR_MSTA |
                                     MX8MP_I2C_I2CR_TXAK;
      }
      i2cp->rxbuf[i2cp->rxidx++] = REG8(i2cp, MX8MP_I2C_I2DR);
    }
    break;

  default:
    break;
  }
}

/**
 * @brief   Starts a transfer and waits for its end.
 * @details Called with the system locked. A write of @p txbytes bytes
 *          (zero: none) is followed by a read of @p rxbytes bytes (zero:
 *          none) after a repeated start.
 */
static msg_t i2c_transfer(I2CDriver *i2cp, i2caddr_t addr,
                          const uint8_t *txbuf, size_t txbytes,
                          uint8_t *rxbuf, size_t rxbytes,
                          sysinterval_t timeout) {
  msg_t msg;
  uint8_t sr;

  osalDbgCheck((txbytes > 0U) || (rxbytes > 0U));

  i2cp->addr    = (uint8_t)(addr << 1);
  i2cp->txbuf   = txbuf;
  i2cp->txbytes = txbytes;
  i2cp->txidx   = 0U;
  i2cp->rxbuf   = rxbuf;
  i2cp->rxbytes = rxbytes;
  i2cp->rxidx   = 0U;

  /* Clear flags left by an earlier transfer, then Start. MSTA 0 -> 1 on a
     busy bus is an arbitration loss, reported by IAL.*/
  REG8(i2cp, MX8MP_I2C_I2SR) = 0U;
  i2cp->phase = (txbytes > 0U) ? PH_ADDR_W : PH_ADDR_R;
  REG8(i2cp, MX8MP_I2C_I2CR) = I2CR_ON | MX8MP_I2C_I2CR_MSTA |
                               MX8MP_I2C_I2CR_MTX;
  if (!i2c_wait_ibb(i2cp, true)) {
    sr = REG8(i2cp, MX8MP_I2C_I2SR);
    if ((sr & MX8MP_I2C_I2SR_IAL) != 0U) {
      i2cp->errors |= I2C_ARBITRATION_LOST;
      msg = MSG_RESET;
    }
    else {
      msg = MSG_TIMEOUT;
    }
    i2cp->phase = PH_IDLE;
    goto abort;
  }

  /* The address byte (and the direction bit) starts the transfer.*/
  REG8(i2cp, MX8MP_I2C_I2DR) = (uint8_t)(i2cp->addr |
                                         ((txbytes > 0U) ? 0U : 1U));

  msg = osalThreadSuspendTimeoutS(&i2cp->thread, timeout);

  if (msg == MSG_TIMEOUT) {
    i2cp->phase = PH_IDLE;
    goto abort;
  }

  /* The ISR issued a Stop (or lost the bus): wait for the bus to go idle.
     After an arbitration loss the other master owns it, do not wait.*/
  if ((i2cp->errors & I2C_ARBITRATION_LOST) == 0U) {
    (void)i2c_wait_ibb(i2cp, false);
  }
  i2cp->phase = PH_IDLE;
  return msg;

abort:
  /* Timeout or start failure: try to stop, then reset the block (IEN low
     and high again), so that the next transfer works.*/
  REG8(i2cp, MX8MP_I2C_I2CR) = MX8MP_I2C_I2CR_IEN;
  (void)i2c_wait_ibb(i2cp, false);
  i2c_reset(i2cp);
  return msg;
}

/*===========================================================================*/
/* Driver interrupt handlers.                                                */
/*===========================================================================*/

#if MX8MP_I2C_USE_I2C1 || defined(__DOXYGEN__)
OSAL_IRQ_HANDLER(MX8MP_I2C1_HANDLER) {
  OSAL_IRQ_PROLOGUE();
  i2c_serve_interrupt(&I2CD1);
  OSAL_IRQ_EPILOGUE();
}
#endif

#if MX8MP_I2C_USE_I2C2 || defined(__DOXYGEN__)
OSAL_IRQ_HANDLER(MX8MP_I2C2_HANDLER) {
  OSAL_IRQ_PROLOGUE();
  i2c_serve_interrupt(&I2CD2);
  OSAL_IRQ_EPILOGUE();
}
#endif

#if MX8MP_I2C_USE_I2C3 || defined(__DOXYGEN__)
OSAL_IRQ_HANDLER(MX8MP_I2C3_HANDLER) {
  OSAL_IRQ_PROLOGUE();
  i2c_serve_interrupt(&I2CD3);
  OSAL_IRQ_EPILOGUE();
}
#endif

#if MX8MP_I2C_USE_I2C4 || defined(__DOXYGEN__)
OSAL_IRQ_HANDLER(MX8MP_I2C4_HANDLER) {
  OSAL_IRQ_PROLOGUE();
  i2c_serve_interrupt(&I2CD4);
  OSAL_IRQ_EPILOGUE();
}
#endif

/*===========================================================================*/
/* Driver exported functions.                                                */
/*===========================================================================*/

/**
 * @brief   Low level I2C driver initialization.
 * @details The clock root and gate are enabled in @p i2c_lld_start().
 *
 * @notapi
 */
void i2c_lld_init(void) {

#if MX8MP_I2C_USE_I2C1 == TRUE
  i2cObjectInit(&I2CD1);
  I2CD1.thread   = NULL;
  I2CD1.base     = MX8MP_I2C1_BASE;
  I2CD1.clk_root = MX8MP_ROOT_I2C1;
  I2CD1.clk_gate = MX8MP_CCGR_I2C1;
  I2CD1.irq      = I2C1_IRQn;
#endif
#if MX8MP_I2C_USE_I2C2 == TRUE
  i2cObjectInit(&I2CD2);
  I2CD2.thread   = NULL;
  I2CD2.base     = MX8MP_I2C2_BASE;
  I2CD2.clk_root = MX8MP_ROOT_I2C2;
  I2CD2.clk_gate = MX8MP_CCGR_I2C2;
  I2CD2.irq      = I2C2_IRQn;
#endif
#if MX8MP_I2C_USE_I2C3 == TRUE
  i2cObjectInit(&I2CD3);
  I2CD3.thread   = NULL;
  I2CD3.base     = MX8MP_I2C3_BASE;
  I2CD3.clk_root = MX8MP_ROOT_I2C3;
  I2CD3.clk_gate = MX8MP_CCGR_I2C3;
  I2CD3.irq      = I2C3_IRQn;
#endif
#if MX8MP_I2C_USE_I2C4 == TRUE
  i2cObjectInit(&I2CD4);
  I2CD4.thread   = NULL;
  I2CD4.base     = MX8MP_I2C4_BASE;
  I2CD4.clk_root = MX8MP_ROOT_I2C4;
  I2CD4.clk_gate = MX8MP_CCGR_I2C4;
  I2CD4.irq      = I2C4_IRQn;
#endif
}

/**
 * @brief   Configures and activates the I2C peripheral.
 * @details Enables the 24 MHz clock root and the gate (for the M7's
 *          resource domain), the NVIC line, programs IFDR and enables the
 *          block. The M7 may start before Linux, so nothing else can be
 *          relied on to have done it.
 *
 * @param[in] i2cp      pointer to the @p I2CDriver object
 *
 * @notapi
 */
void i2c_lld_start(I2CDriver *i2cp) {

  /* Idempotent: the same root value and gate request every time.*/
  mx8mp_clock_enable(i2cp->clk_root, i2cp->clk_gate);
  nvicEnableVector(i2cp->irq, MX8MP_I2C_IRQ_PRIORITY);

  i2c_select_divider(i2cp, i2cp->config->clock_speed);
  i2c_reset(i2cp);
}

/**
 * @brief   Deactivates the I2C peripheral.
 * @details Disabling the block resets it and releases the pads. The clock
 *          root and gate stay on, so restarting is cheap.
 *
 * @param[in] i2cp      pointer to the @p I2CDriver object
 *
 * @notapi
 */
void i2c_lld_stop(I2CDriver *i2cp) {

  if (i2cp->state != I2C_STOP) {
    REG8(i2cp, MX8MP_I2C_I2CR) = 0U;
    i2cp->phase = PH_IDLE;
    nvicDisableVector(i2cp->irq);
  }
}

/**
 * @brief   Like @p i2c_lld_stop(), the block is simply disabled.
 *
 * @param[in] i2cp      pointer to the @p I2CDriver object
 *
 * @notapi
 */
void i2c_lld_soft_stop(I2CDriver *i2cp) {

  i2c_lld_stop(i2cp);
}

/**
 * @brief   Transmits data via the I2C bus as master, optionally followed
 *          by a repeated start and a read.
 *
 * @param[in] i2cp      pointer to the @p I2CDriver object
 * @param[in] addr      slave device address (7 bits) without R/W bit
 * @param[in] txbuf     pointer to transmit buffer
 * @param[in] txbytes   number of bytes to be transmitted
 * @param[out] rxbuf    pointer to receive buffer
 * @param[in] rxbytes   number of bytes to be received, zero for none
 * @param[in] timeout   the number of ticks before the operation timeouts
 * @return              The operation status.
 * @retval MSG_OK       if the function succeeded.
 * @retval MSG_RESET    if one or more I2C errors occurred, the errors can
 *                      be retrieved using @p i2cGetErrors().
 * @retval MSG_TIMEOUT  if a timeout occurred before operation end.
 *
 * @notapi
 */
msg_t i2c_lld_master_transmit_timeout(I2CDriver *i2cp, i2caddr_t addr,
                                      const uint8_t *txbuf, size_t txbytes,
                                      uint8_t *rxbuf, size_t rxbytes,
                                      sysinterval_t timeout) {

  return i2c_transfer(i2cp, addr, txbuf, txbytes, rxbuf, rxbytes, timeout);
}

/**
 * @brief   Receives data from the I2C bus as master.
 *
 * @param[in] i2cp      pointer to the @p I2CDriver object
 * @param[in] addr      slave device address (7 bits) without R/W bit
 * @param[out] rxbuf    pointer to receive buffer
 * @param[in] rxbytes   number of bytes to be received
 * @param[in] timeout   the number of ticks before the operation timeouts
 * @return              The operation status.
 * @retval MSG_OK       if the function succeeded.
 * @retval MSG_RESET    if one or more I2C errors occurred, the errors can
 *                      be retrieved using @p i2cGetErrors().
 * @retval MSG_TIMEOUT  if a timeout occurred before operation end.
 *
 * @notapi
 */
msg_t i2c_lld_master_receive_timeout(I2CDriver *i2cp, i2caddr_t addr,
                                     uint8_t *rxbuf, size_t rxbytes,
                                     sysinterval_t timeout) {

  return i2c_transfer(i2cp, addr, NULL, 0U, rxbuf, rxbytes, timeout);
}

#endif /* HAL_USE_I2C == TRUE */

/** @} */
