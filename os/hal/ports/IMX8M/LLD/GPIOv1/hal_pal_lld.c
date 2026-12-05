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
 * @file    GPIOv1/hal_pal_lld.c
 * @brief   PAL subsystem low level driver code for the i.MX 8M GPIO.
 *
 * @addtogroup PAL
 * @{
 */

#include "hal.h"

#if (HAL_USE_PAL == TRUE) || defined(__DOXYGEN__)

/*===========================================================================*/
/* Driver exported variables.                                                */
/*===========================================================================*/

#if (PAL_USE_CALLBACKS == TRUE) || (PAL_USE_WAIT == TRUE) || defined(__DOXYGEN__)
/**
 * @brief   Event records for the 5 x 32 GPIO pads.
 */
palevent_t _pal_events[MX8MP_NUM_GPIO_PORTS * 32U];

/*===========================================================================*/
/* Driver local variables.                                                   */
/*===========================================================================*/

/* Pads whose interrupt the M7 enabled, per bank. The banks and their
   combined interrupt lines are shared with Linux: only these bits are
   served and acknowledged here, Linux's own pending bits are left alone.*/
static uint32_t pal_m7_mask[MX8MP_NUM_GPIO_PORTS];

/*===========================================================================*/
/* Driver interrupt handlers.                                                */
/*===========================================================================*/

static void pal_serve_bank(unsigned bank, uint32_t half) {
  mx8mp_gpio_t *gp = (mx8mp_gpio_t *)(MX8MP_GPIO1_BASE + (bank << 16U));
  uint32_t isr = gp->ISR & pal_m7_mask[bank] & half;

  gp->ISR = isr;
  while (isr != 0U) {
    unsigned pad = (unsigned)__builtin_ctz(isr);
    isr &= ~(1U << pad);
    _pal_isr_code(bank * 32U + pad);
  }
}

#define PAL_BANK_HANDLER(vec, bank, half)                                   \
OSAL_IRQ_HANDLER(vec) {                                                     \
  OSAL_IRQ_PROLOGUE();                                                      \
  pal_serve_bank(bank, half);                                               \
  OSAL_IRQ_EPILOGUE();                                                      \
}

/* GPIOn combined 0-15 / 16-31: IRQ 64..73, vector 0x40 + 4 * IRQ.*/
PAL_BANK_HANDLER(Vector140, 0U, 0x0000FFFFU)
PAL_BANK_HANDLER(Vector144, 0U, 0xFFFF0000U)
PAL_BANK_HANDLER(Vector148, 1U, 0x0000FFFFU)
PAL_BANK_HANDLER(Vector14C, 1U, 0xFFFF0000U)
PAL_BANK_HANDLER(Vector150, 2U, 0x0000FFFFU)
PAL_BANK_HANDLER(Vector154, 2U, 0xFFFF0000U)
PAL_BANK_HANDLER(Vector158, 3U, 0x0000FFFFU)
PAL_BANK_HANDLER(Vector15C, 3U, 0xFFFF0000U)
PAL_BANK_HANDLER(Vector160, 4U, 0x0000FFFFU)
PAL_BANK_HANDLER(Vector164, 4U, 0xFFFF0000U)
#endif /* PAL_USE_CALLBACKS || PAL_USE_WAIT */

/*===========================================================================*/
/* Driver exported functions.                                                */
/*===========================================================================*/

/**
 * @brief   PAL driver initialization.
 * @details Nothing is reset: the banks are shared with Linux. The GPIO
 *          clock gates are requested for the M7 by @p mx8mp_clock_init().
 *          Interrupt masks are not touched either (no PAL events).
 *
 * @notapi
 */
void __pal_lld_init(void) {
}

/**
 * @brief   Read-modify-write of a port output latch.
 * @note    Atomic with respect to the M7 only, see the header.
 *
 * @notapi
 */
void _pal_lld_modifyport(ioportid_t port, ioportmask_t clear,
                         ioportmask_t set) {
  syssts_t sts = osalSysGetStatusAndLockX();

  port->DR = (port->DR & ~clear) | set;
  osalSysRestoreStatusX(sts);
}

/**
 * @brief   Toggles bits of a port output latch.
 *
 * @notapi
 */
void _pal_lld_toggleport(ioportid_t port, ioportmask_t bits) {
  syssts_t sts = osalSysGetStatusAndLockX();

  port->DR ^= bits;
  osalSysRestoreStatusX(sts);
}

/**
 * @brief   Pads mode setup: GPIO direction only.
 *
 * @param[in] port      the port identifier
 * @param[in] mask      the group mask
 * @param[in] mode      the mode
 *
 * @notapi
 */
void _pal_lld_setgroupmode(ioportid_t port, ioportmask_t mask,
                           iomode_t mode) {
  syssts_t sts = osalSysGetStatusAndLockX();

  switch (mode) {
  case PAL_MODE_OUTPUT_PUSHPULL:
  case PAL_MODE_OUTPUT_OPENDRAIN:
    port->GDIR |= mask;
    break;
  default:
    port->GDIR &= ~mask;
    break;
  }
  osalSysRestoreStatusX(sts);
}

/**
 * @brief   Programs one pad of the IOMUXC.
 *
 * @param[in] mux_off   offset of the pad's mux register
 * @param[in] mux_mode  ALT function (bits 2:0) and SION (bit 4)
 * @param[in] pad_off   offset of the pad's control register
 * @param[in] pad_ctl   drive strength, pulls, slew, hysteresis
 * @param[in] sel_off   offset of the daisy-chain input select register,
 *                      zero if the function needs none
 * @param[in] sel_val   input select value
 */
void mx8mp_iomuxc_set(uint32_t mux_off, uint32_t mux_mode,
                      uint32_t pad_off, uint32_t pad_ctl,
                      uint32_t sel_off, uint32_t sel_val) {

  *(volatile uint32_t *)(MX8MP_IOMUXC_BASE + mux_off) = mux_mode;
  *(volatile uint32_t *)(MX8MP_IOMUXC_BASE + pad_off) = pad_ctl;
  if (sel_off != 0U) {
    *(volatile uint32_t *)(MX8MP_IOMUXC_BASE + sel_off) = sel_val;
  }
}

#if (PAL_USE_CALLBACKS == TRUE) || (PAL_USE_WAIT == TRUE) || defined(__DOXYGEN__)
/**
 * @brief   Enables an edge interrupt on a pad.
 * @details Both edges use EDGE_SEL, single edges ICR (2 = rising,
 *          3 = falling). The bank's combined NVIC line is enabled.
 *
 * @notapi
 */
void _pal_lld_enablepadevent(ioportid_t port, iopadid_t pad,
                             iopadevent_t mode) {
  unsigned bank = MX8MP_GPIO_INDEX(port);
  volatile uint32_t *icr = (pad < 16U) ? &port->ICR1 : &port->ICR2;
  uint32_t shift = (pad & 15U) * 2U;
  uint32_t edges = mode & PAL_EVENT_MODE_EDGES_MASK;

  port->IMR &= ~(1U << pad);
  if (edges == PAL_EVENT_MODE_BOTH_EDGES) {
    port->EDGE_SEL |= (1U << pad);
  }
  else {
    port->EDGE_SEL &= ~(1U << pad);
    *icr = (*icr & ~(3U << shift)) |
           ((edges == PAL_EVENT_MODE_RISING_EDGE ? 2U : 3U) << shift);
  }
  port->ISR = (1U << pad);
  pal_m7_mask[bank] |= (1U << pad);
  port->IMR |= (1U << pad);

  nvicEnableVector(GPIO1_Combined_0_15_IRQn + (bank * 2U) + (pad >= 16U ? 1U : 0U),
                   MX8MP_PAL_IRQ_PRIORITY);
}

/**
 * @brief   Disables a pad interrupt.
 *
 * @notapi
 */
void _pal_lld_disablepadevent(ioportid_t port, iopadid_t pad) {
  unsigned bank = MX8MP_GPIO_INDEX(port);

  if ((pal_m7_mask[bank] & (1U << pad)) == 0U) {
    return;
  }
  port->IMR &= ~(1U << pad);
  port->ISR = (1U << pad);
  pal_m7_mask[bank] &= ~(1U << pad);
  if ((pal_m7_mask[bank] & (pad < 16U ? 0x0000FFFFU : 0xFFFF0000U)) == 0U) {
    nvicDisableVector(GPIO1_Combined_0_15_IRQn + (bank * 2U) + (pad >= 16U ? 1U : 0U));
  }
#if PAL_USE_CALLBACKS || PAL_USE_WAIT
  _pal_clear_event(bank * 32U + pad);
#endif
}
#endif /* PAL_USE_CALLBACKS || PAL_USE_WAIT */

#endif /* HAL_USE_PAL == TRUE */

/** @} */
