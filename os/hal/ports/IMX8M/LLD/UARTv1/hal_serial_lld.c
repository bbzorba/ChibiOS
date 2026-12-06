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
 * @file    UARTv1/hal_serial_lld.c
 * @brief   i.MX 8M UART serial subsystem low level driver source.
 * @details Interrupt driven, 32-byte hardware FIFOs. The UART clock roots
 *          are set to the 24 MHz oscillator; with UBIR = 15 the bit rate
 *          is 24 MHz / (UBMR + 1), up to 1.5 Mbit/s.
 * @note    Pad multiplexing is done by the board code.
 *
 * @addtogroup SERIAL
 * @{
 */

#include "hal.h"

#if (HAL_USE_SERIAL == TRUE) || defined(__DOXYGEN__)

#if MX8MP_SERIAL_USE_RPMSG1
#include "mx8mp_rpmsg.h"
#endif

/*===========================================================================*/
/* Driver local definitions.                                                 */
/*===========================================================================*/

/* Vector table offset 0x40 + 4 * IRQ.*/
#define MX8MP_UART1_HANDLER                 VectorA8    /* IRQ 26 */
#define MX8MP_UART2_HANDLER                 VectorAC    /* IRQ 27 */
#define MX8MP_UART3_HANDLER                 VectorB0    /* IRQ 28 */
#define MX8MP_UART4_HANDLER                 VectorB4    /* IRQ 29 */

#define REG(sdp, off)   (*(volatile uint32_t *)((sdp)->base + (off)))

/*===========================================================================*/
/* Driver exported variables.                                                */
/*===========================================================================*/

#if MX8MP_SERIAL_USE_UART1 || defined(__DOXYGEN__)
SerialDriver SD1;
#endif
#if MX8MP_SERIAL_USE_UART2 || defined(__DOXYGEN__)
SerialDriver SD2;
#endif
#if MX8MP_SERIAL_USE_UART3 || defined(__DOXYGEN__)
SerialDriver SD3;
#endif
#if MX8MP_SERIAL_USE_UART4 || defined(__DOXYGEN__)
SerialDriver SD4;
#endif
#if MX8MP_SERIAL_USE_RPMSG1 || defined(__DOXYGEN__)
SerialDriver SDR1;
#endif

/*===========================================================================*/
/* Driver local variables and types.                                         */
/*===========================================================================*/

/**
 * @brief   Driver default configuration.
 */
static const SerialConfig default_config = {
  SERIAL_DEFAULT_BITRATE,
  0U,
  0U,
  0U,
  NULL,
  NULL
};

/*===========================================================================*/
/* Driver local functions.                                                   */
/*===========================================================================*/

/**
 * @brief   Output queue notification: starts the transmitter interrupt.
 */
static void notify(io_queue_t *qp) {
  SerialDriver *sdp = (SerialDriver *)qp->q_link;

  REG(sdp, MX8MP_UART_UCR1) |= MX8MP_UCR1_TRDYEN;
}

#if MX8MP_SERIAL_USE_RPMSG1
/**
 * @brief   Output queue notification of the RPMsg instance.
 */
static void rpmsg_notify(io_queue_t *qp) {

  (void)qp;
  mx8mp_rpmsg_notify();
}
#endif

static void serial_object_init(SerialDriver *sdp, uint32_t base,
                               uint8_t root, uint8_t gate, uint8_t irq) {

#if !defined(SERIAL_ADVANCED_BUFFERING_SUPPORT) ||                          \
    (SERIAL_ADVANCED_BUFFERING_SUPPORT == FALSE)
  sdObjectInit(sdp, NULL, notify);
#else
  sdObjectInit(sdp);
  sdp->oqueue.q_notify = notify;
#endif
  sdp->oqueue.q_link = sdp;
  sdp->config   = NULL;
  sdp->base     = base;
  sdp->clk_root = root;
  sdp->clk_gate = gate;
  sdp->irq      = irq;
}

/*===========================================================================*/
/* Driver interrupt handlers.                                                */
/*===========================================================================*/

#if MX8MP_SERIAL_USE_UART1 || defined(__DOXYGEN__)
OSAL_IRQ_HANDLER(MX8MP_UART1_HANDLER) {
  OSAL_IRQ_PROLOGUE();
  sd_lld_serve_interrupt(&SD1);
  OSAL_IRQ_EPILOGUE();
}
#endif

#if MX8MP_SERIAL_USE_UART2 || defined(__DOXYGEN__)
OSAL_IRQ_HANDLER(MX8MP_UART2_HANDLER) {
  OSAL_IRQ_PROLOGUE();
  sd_lld_serve_interrupt(&SD2);
  OSAL_IRQ_EPILOGUE();
}
#endif

#if MX8MP_SERIAL_USE_UART3 || defined(__DOXYGEN__)
OSAL_IRQ_HANDLER(MX8MP_UART3_HANDLER) {
  OSAL_IRQ_PROLOGUE();
  sd_lld_serve_interrupt(&SD3);
  OSAL_IRQ_EPILOGUE();
}
#endif

#if MX8MP_SERIAL_USE_UART4 || defined(__DOXYGEN__)
OSAL_IRQ_HANDLER(MX8MP_UART4_HANDLER) {
  OSAL_IRQ_PROLOGUE();
  sd_lld_serve_interrupt(&SD4);
  OSAL_IRQ_EPILOGUE();
}
#endif

/*===========================================================================*/
/* Driver exported functions.                                                */
/*===========================================================================*/

/**
 * @brief   Low level serial driver initialization.
 *
 * @notapi
 */
void sd_lld_init(void) {

#if MX8MP_SERIAL_USE_UART1 == TRUE
  serial_object_init(&SD1, MX8MP_UART1_BASE, MX8MP_ROOT_UART1,
                     MX8MP_CCGR_UART1, UART1_IRQn);
#endif
#if MX8MP_SERIAL_USE_UART2 == TRUE
  serial_object_init(&SD2, MX8MP_UART2_BASE, MX8MP_ROOT_UART2,
                     MX8MP_CCGR_UART2, UART2_IRQn);
#endif
#if MX8MP_SERIAL_USE_UART3 == TRUE
  serial_object_init(&SD3, MX8MP_UART3_BASE, MX8MP_ROOT_UART3,
                     MX8MP_CCGR_UART3, UART3_IRQn);
#endif
#if MX8MP_SERIAL_USE_UART4 == TRUE
  serial_object_init(&SD4, MX8MP_UART4_BASE, MX8MP_ROOT_UART4,
                     MX8MP_CCGR_UART4, UART4_IRQn);
#endif
#if MX8MP_SERIAL_USE_RPMSG1 == TRUE
  /* No registers, clocks or interrupt: the link is polled by a thread.*/
  serial_object_init(&SDR1, 0U, 0U, 0U, 0U);
  SDR1.oqueue.q_notify = rpmsg_notify;
  mx8mp_rpmsg_init();
#endif
}

/**
 * @brief   Low level serial driver configuration and (re)start.
 *
 * @param[in] sdp       pointer to a @p SerialDriver object
 * @param[in] config    the architecture-dependent serial driver configuration.
 *                      If this parameter is set to @p NULL then a default
 *                      configuration is used.
 *
 * @notapi
 */
void sd_lld_start(SerialDriver *sdp, const SerialConfig *config) {
  uint32_t ubmr, ucr2 = 0U, ucr3 = 0U, ucr4 = 0U;

#if MX8MP_SERIAL_USE_RPMSG1
  if (sdp == &SDR1) {
    /* Speed and line options mean nothing here.*/
    mx8mp_rpmsg_start(sdp);
    return;
  }
#endif

  if (config == NULL) {
    config = &default_config;
  }

  if (sdp->state == SD_STOP) {
    mx8mp_clock_enable(sdp->clk_root, sdp->clk_gate);
  }
  sdp->config = config;

  osalDbgAssert((config->speed > 0U) &&
                (config->speed <= (MX8MP_PERCLK / 16U)), "invalid speed");

  /* Wait for any pending output to leave before reprogramming (the UART
     may be a console a bootloader just printed on).*/
  if ((REG(sdp, MX8MP_UART_UCR1) & MX8MP_UCR1_UARTEN) != 0U) {
    while ((REG(sdp, MX8MP_UART_USR2) & MX8MP_USR2_TXDC) == 0U) {
    }
  }

  REG(sdp, MX8MP_UART_UCR1) = 0U;
  REG(sdp, MX8MP_UART_UCR2) = 0U;
  while ((REG(sdp, MX8MP_UART_UCR2) & MX8MP_UCR2_SRST) == 0U) {
  }

  /* Line options from the STM32 compatible option words.*/
  if ((config->cr1 & USART_CR1_PCE) != 0U) {
    ucr2 |= MX8MP_UCR2_PREN;
    if ((config->cr1 & USART_CR1_PS) != 0U) {
      ucr2 |= MX8MP_UCR2_PROE;
    }
  }
  if ((config->cr2 & USART_CR2_STOP2_BITS) != 0U) {
    ucr2 |= MX8MP_UCR2_STPB;
  }
  if ((config->cr2 & USART_CR2_TXINV) != 0U) {
    ucr3 |= MX8MP_UCR3_INVT;
  }
  if ((config->cr2 & USART_CR2_RXINV) != 0U) {
    ucr4 |= MX8MP_UCR4_INVR;
  }

  /* Rounded divider: bit rate = 24 MHz / (UBMR + 1) with UBIR = 15.*/
  ubmr = (MX8MP_PERCLK + (config->speed / 2U)) / config->speed - 1U;

  REG(sdp, MX8MP_UART_UCR3) = MX8MP_UCR3_RXDMUXSEL | ucr3;
  REG(sdp, MX8MP_UART_UCR4) = MX8MP_UCR4_DREN | MX8MP_UCR4_OREN | ucr4;
  REG(sdp, MX8MP_UART_UFCR) = MX8MP_UFCR_RXTL(1) | MX8MP_UFCR_RFDIV_1 |
                              MX8MP_UFCR_TXTL(8);
  REG(sdp, MX8MP_UART_UBIR) = 15U;
  REG(sdp, MX8MP_UART_UBMR) = ubmr;
  REG(sdp, MX8MP_UART_UCR2) = MX8MP_UCR2_SRST | MX8MP_UCR2_RXEN |
                              MX8MP_UCR2_TXEN | MX8MP_UCR2_WS |
                              MX8MP_UCR2_IRTS | ucr2;
  REG(sdp, MX8MP_UART_UCR1) = MX8MP_UCR1_UARTEN;

  nvicEnableVector(sdp->irq, MX8MP_SERIAL_UART_IRQ_PRIORITY);
}

/**
 * @brief   Low level serial driver stop.
 * @details De-initializes the UART, stops the associated clock, resets the
 *          interrupt vector.
 *
 * @param[in] sdp       pointer to a @p SerialDriver object
 *
 * @notapi
 */
void sd_lld_stop(SerialDriver *sdp) {

#if MX8MP_SERIAL_USE_RPMSG1
  if (sdp == &SDR1) {
    mx8mp_rpmsg_stop(sdp);
    return;
  }
#endif

  if (sdp->state == SD_READY) {
    nvicDisableVector(sdp->irq);
    REG(sdp, MX8MP_UART_UCR1) = 0U;
    REG(sdp, MX8MP_UART_UCR4) = 0U;
    sdp->config = NULL;
  }
}

/**
 * @brief   Common IRQ handler.
 *
 * @param[in] sdp       communication channel associated to the UART
 */
void sd_lld_serve_interrupt(SerialDriver *sdp) {
  uint32_t ucr1;

  if ((sdp->config != NULL) && (sdp->config->irq_cb != NULL)) {
    sdp->config->irq_cb(sdp->config->ctx);
  }

  /* Receiver: drain the FIFO.*/
  osalSysLockFromISR();
  while ((REG(sdp, MX8MP_UART_USR2) & MX8MP_USR2_RDR) != 0U) {
    uint32_t rx = REG(sdp, MX8MP_UART_URXD);
    eventflags_t sts = 0U;

    if ((rx & MX8MP_URXD_ERR) != 0U) {
      if ((rx & MX8MP_URXD_OVRRUN) != 0U) {
        sts |= SD_OVERRUN_ERROR;
      }
      if ((rx & MX8MP_URXD_FRMERR) != 0U) {
        sts |= SD_FRAMING_ERROR;
      }
      if ((rx & MX8MP_URXD_PRERR) != 0U) {
        sts |= SD_PARITY_ERROR;
      }
      if ((rx & MX8MP_URXD_BRK) != 0U) {
        sts |= SD_BREAK_DETECTED;
      }
      chnAddFlagsI(sdp, sts);
    }
    sdIncomingDataI(sdp, (uint8_t)rx);
  }
  if ((REG(sdp, MX8MP_UART_USR2) & MX8MP_USR2_ORE) != 0U) {
    REG(sdp, MX8MP_UART_USR2) = MX8MP_USR2_ORE;
    chnAddFlagsI(sdp, SD_OVERRUN_ERROR);
  }

  /* Transmitter: refill the FIFO while there is data and room.*/
  ucr1 = REG(sdp, MX8MP_UART_UCR1);
  if ((ucr1 & MX8MP_UCR1_TRDYEN) != 0U) {
    while ((REG(sdp, MX8MP_UART_UTS) & MX8MP_UTS_TXFULL) == 0U) {
      msg_t b = oqGetI(&sdp->oqueue);
      if (b < MSG_OK) {
        chnAddFlagsI(sdp, CHN_OUTPUT_EMPTY);
        ucr1 = (ucr1 & ~MX8MP_UCR1_TRDYEN) | MX8MP_UCR1_TXMPTYEN;
        REG(sdp, MX8MP_UART_UCR1) = ucr1;
        break;
      }
      REG(sdp, MX8MP_UART_UTXD) = (uint32_t)b;
    }
  }

  /* Transmission end.*/
  if (((ucr1 & MX8MP_UCR1_TXMPTYEN) != 0U) &&
      ((REG(sdp, MX8MP_UART_USR2) & MX8MP_USR2_TXFE) != 0U)) {
    if (oqIsEmptyI(&sdp->oqueue)) {
      chnAddFlagsI(sdp, CHN_TRANSMISSION_END);
    }
    REG(sdp, MX8MP_UART_UCR1) = ucr1 & ~MX8MP_UCR1_TXMPTYEN;
  }
  osalSysUnlockFromISR();
}

#endif /* HAL_USE_SERIAL == TRUE */

/** @} */
