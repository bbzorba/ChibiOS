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

#include "hal.h"

#define WDOG_WCR    (*(volatile uint16_t *)(BOARD_WDOG3_BASE + 0x0U))
#define WDOG_WSR    (*(volatile uint16_t *)(BOARD_WDOG3_BASE + 0x2U))
#define WDOG_WRSR   (*(volatile uint16_t *)(BOARD_WDOG3_BASE + 0x4U))
#define WDOG_WMCR   (*(volatile uint16_t *)(BOARD_WDOG3_BASE + 0x8U))

#define WCR_WDBG    (1U << 1)
#define WCR_WDE     (1U << 2)
#define WCR_SRS     (1U << 4)
#define WCR_WDA     (1U << 5)
#define WCR_WT(n)   ((uint16_t)(n) << 8)

/**
 * @brief   Early initialization code.
 * @details Runs before .data/.bss are initialized, right after the MPU and
 *          caches (__cpu_init). Only register writes here.
 */
void __early_init(void) {

  mx8mp_clock_init();

  /* A bootloader may have left WDOG3 running with a short timeout: refresh
     it now so the C run-time and HAL start-up cannot trip it.*/
  board_wdog3_pat();
}

/**
 * @brief   Board-specific initialization code.
 */
void boardInit(void) {

  /* UART4 pads: ALT0 (UART4), 0x140 = hysteresis + pull-up enable, and
     the RX daisy chain to the UART4_RXD pad.*/
  mx8mp_iomuxc_set(IOMUXC_SW_MUX_UART4_RXD, 0U,
                   IOMUXC_SW_PAD_UART4_RXD, 0x140U,
                   IOMUXC_UART4_RXD_SELECT, 0x8U);
  mx8mp_iomuxc_set(IOMUXC_SW_MUX_UART4_TXD, 0U,
                   IOMUXC_SW_PAD_UART4_TXD, 0x140U, 0U, 0U);
}

/**
 * @brief   Arms (or re-times) WDOG3.
 * @details The enable bit is write-once: once a bootloader started it, it
 *          can not be stopped, only fed and re-timed. Timeout in 0.5 s
 *          steps, 0.5-128 s. WDBG pauses it while a debugger halts the core.
 */
void board_wdog3_start(uint32_t timeout_ms) {
  uint32_t wt = timeout_ms / 500U;

  if (wt < 1U) {
    wt = 1U;
  }
  if (wt > 256U) {
    wt = 256U;
  }

  mx8mp_clock_enable(MX8MP_ROOT_WDOG, MX8MP_CCGR_WDOG3);
  WDOG_WMCR = 0U;
  WDOG_WCR  = WCR_WT(wt - 1U) | WCR_WDA | WCR_SRS | WCR_WDE | WCR_WDBG;
  board_wdog3_pat();
}

/**
 * @brief   Feeds WDOG3.
 */
void board_wdog3_pat(void) {

  WDOG_WSR = 0x5555U;
  WDOG_WSR = 0xAAAAU;
}

/**
 * @brief   WDOG3 reset status register (bit 1: timeout reset).
 */
uint16_t board_wdog3_reset_cause(void) {

  return WDOG_WRSR;
}
