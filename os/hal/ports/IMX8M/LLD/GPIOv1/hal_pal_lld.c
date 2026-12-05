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

#endif /* HAL_USE_PAL == TRUE */

/** @} */
