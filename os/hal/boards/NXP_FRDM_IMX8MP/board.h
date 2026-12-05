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

/*
 * NXP FRDM-IMX8MPLUS, Cortex-M7 side.
 *
 * Linux on the Cortex-A53s owns almost everything. The M7 owns UART4 (the
 * second port of the CH342F USB serial bridge on J19), WDOG3 and GPT1.
 * The image runs from the DDR window 0x80000000-0x80FFFFFF, started by a
 * TCM bootloader (bbz-m7-boot) that has already armed WDOG3: the
 * application must keep feeding it (board_wdog3_pat()).
 */

#ifndef BOARD_H
#define BOARD_H

/*===========================================================================*/
/* Driver constants.                                                         */
/*===========================================================================*/

/*
 * Board identifier.
 */
#define BOARD_NXP_FRDM_IMX8MP
#define BOARD_NAME                  "NXP FRDM-IMX8MPLUS (Cortex-M7)"

/*
 * IOMUXC offsets of the UART4 pads (console, J19 port 2).
 */
#define IOMUXC_SW_MUX_UART4_RXD     0x238U
#define IOMUXC_SW_MUX_UART4_TXD     0x23CU
#define IOMUXC_SW_PAD_UART4_RXD     0x498U
#define IOMUXC_SW_PAD_UART4_TXD     0x49CU
#define IOMUXC_UART4_RXD_SELECT     0x600U

/*
 * WDOG3, the M7-only watchdog (SRC_M7RCR.WDOG3_RST_OPTION = 0).
 */
#define BOARD_WDOG3_BASE            0x302A0000U

#if !defined(_FROM_ASM_)
#ifdef __cplusplus
extern "C" {
#endif
  void boardInit(void);
  void board_wdog3_start(uint32_t timeout_ms);
  void board_wdog3_pat(void);
  uint16_t board_wdog3_reset_cause(void);
#ifdef __cplusplus
}
#endif
#endif /* _FROM_ASM_ */

#endif /* BOARD_H */
