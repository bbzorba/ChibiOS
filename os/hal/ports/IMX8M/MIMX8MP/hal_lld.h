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
 * @file    MIMX8MP/hal_lld.h
 * @brief   i.MX 8M Plus Cortex-M7 HAL subsystem low level driver header.
 * @details The i.MX 8M Plus is an applications processor: Linux on the
 *          Cortex-A53 cluster owns the PLLs, the bus clocks, the power
 *          domains and most peripherals. This port therefore never touches
 *          PLLs or shared clock roots. It only:
 *          - selects the M7's own clock root,
 *          - enables the clock roots of the peripherals the M7 uses,
 *          - requests their clock gates for the M7's resource domain
 *            (domain 1), so Linux switching off its own request (domain 0)
 *            does not stop them.
 *
 * @addtogroup HAL
 * @{
 */

#ifndef HAL_LLD_H
#define HAL_LLD_H

#include "mx8mp_registry.h"

/*===========================================================================*/
/* Driver constants.                                                         */
/*===========================================================================*/

/**
 * @name    Platform identification
 * @{
 */
#define PLATFORM_NAME           "i.MX 8M Plus Cortex-M7"
/** @} */

/**
 * @name    Fixed clocks
 * @{
 */
#define MX8MP_OSC24M            24000000U
#define MX8MP_SYS_PLL1          800000000U  /**< Owned by Linux/ATF.        */
#define MX8MP_SYS_PLL2          1000000000U /**< Owned by Linux/ATF.        */
/** @} */

/**
 * @name    CCM register helpers
 * @{
 */
#define MX8MP_CCM_BASE          0x30380000U
/* Clock root n: base + 0x8000 + 0x80 * n; SET alias at +4, CLR at +8.*/
#define MX8MP_CCM_ROOT(n)       (*(volatile uint32_t *)(MX8MP_CCM_BASE + 0x8000U + 0x80U * (n)))
#define MX8MP_CCM_ROOT_SET(n)   (*(volatile uint32_t *)(MX8MP_CCM_BASE + 0x8004U + 0x80U * (n)))
/* Clock gate n: base + 0x4000 + 0x10 * n; SET alias at +4.*/
#define MX8MP_CCM_CCGR(n)       (*(volatile uint32_t *)(MX8MP_CCM_BASE + 0x4000U + 0x10U * (n)))
#define MX8MP_CCM_CCGR_SET(n)   (*(volatile uint32_t *)(MX8MP_CCM_BASE + 0x4004U + 0x10U * (n)))
#define MX8MP_CCM_ROOT_ENABLE   (1U << 28)
#define MX8MP_CCM_ROOT_MUX(n)   ((uint32_t)(n) << 24)
#define MX8MP_CCM_ROOT_PRE(n)   ((uint32_t)((n) - 1U) << 16)
#define MX8MP_CCM_ROOT_POST(n)  ((uint32_t)((n) - 1U) << 0)
/* Gate request "needed always" for domain 1 (the M7).*/
#define MX8MP_CCGR_DOMAIN1      (3U << 4)
/** @} */

/**
 * @name    Clock root indexes (IMX8MPRM, CCM clock root table)
 * @{
 */
#define MX8MP_ROOT_ARM_M7       1U
#define MX8MP_ROOT_I2C5         73U
#define MX8MP_ROOT_I2C6         74U
#define MX8MP_ROOT_I2C1         90U
#define MX8MP_ROOT_I2C2         91U
#define MX8MP_ROOT_I2C3         92U
#define MX8MP_ROOT_I2C4         93U
#define MX8MP_ROOT_UART1        94U
#define MX8MP_ROOT_UART2        95U
#define MX8MP_ROOT_UART3        96U
#define MX8MP_ROOT_UART4        97U
#define MX8MP_ROOT_ECSPI1       101U
#define MX8MP_ROOT_ECSPI2       102U
#define MX8MP_ROOT_PWM1         103U
#define MX8MP_ROOT_PWM2         104U
#define MX8MP_ROOT_PWM3         105U
#define MX8MP_ROOT_PWM4         106U
#define MX8MP_ROOT_GPT1         107U
#define MX8MP_ROOT_WDOG         114U
#define MX8MP_ROOT_ECSPI3       131U
/** @} */

/**
 * @name    Clock gate indexes (IMX8MPRM, CCM_CCGRn)
 * @{
 */
#define MX8MP_CCGR_DEBUG        4U
#define MX8MP_CCGR_ECSPI1       7U
#define MX8MP_CCGR_ECSPI2       8U
#define MX8MP_CCGR_ECSPI3       9U
#define MX8MP_CCGR_GPIO1        11U
#define MX8MP_CCGR_GPIO2        12U
#define MX8MP_CCGR_GPIO3        13U
#define MX8MP_CCGR_GPIO4        14U
#define MX8MP_CCGR_GPIO5        15U
#define MX8MP_CCGR_GPT1         16U
#define MX8MP_CCGR_I2C1         23U
#define MX8MP_CCGR_I2C2         24U
#define MX8MP_CCGR_I2C3         25U
#define MX8MP_CCGR_I2C4         26U
#define MX8MP_CCGR_IOMUX        27U
#define MX8MP_CCGR_IPMUX1       28U
#define MX8MP_CCGR_IPMUX2       29U
#define MX8MP_CCGR_IPMUX3       30U
#define MX8MP_CCGR_MU           33U
#define MX8MP_CCGR_OCOTP        34U
#define MX8MP_CCGR_OCRAM        35U
#define MX8MP_CCGR_PWM1         40U
#define MX8MP_CCGR_PWM2         41U
#define MX8MP_CCGR_PWM3         42U
#define MX8MP_CCGR_PWM4         43U
#define MX8MP_CCGR_RDC          49U
#define MX8MP_CCGR_SEC_DEBUG    60U
#define MX8MP_CCGR_SIM_M        65U
#define MX8MP_CCGR_SIM_MAIN     66U
#define MX8MP_CCGR_SIM_S        67U
#define MX8MP_CCGR_SIM_WAKEUP   68U
#define MX8MP_CCGR_UART1        73U
#define MX8MP_CCGR_UART2        74U
#define MX8MP_CCGR_UART3        75U
#define MX8MP_CCGR_UART4        76U
#define MX8MP_CCGR_I2C5         51U
#define MX8MP_CCGR_I2C6         52U
#define MX8MP_CCGR_WDOG3        85U
/** @} */

/*===========================================================================*/
/* Driver pre-compile time settings.                                         */
/*===========================================================================*/

/**
 * @brief   Disables the M7 clock root and gate configuration.
 * @note    Set to @p TRUE when a previous stage (bootloader, remoteproc)
 *          already configured the clocks the way they must stay.
 */
#if !defined(MX8MP_NO_INIT) || defined(__DOXYGEN__)
#define MX8MP_NO_INIT                       FALSE
#endif

/**
 * @brief   M7 core clock root source (mux index of ARM_M7_CLK_ROOT).
 * @details 0 = 24 MHz oscillator, 1 = SYS_PLL2/5 (200 MHz),
 *          2 = SYS_PLL2/4 (250 MHz), 4 = SYS_PLL1 (800 MHz).
 */
#if !defined(MX8MP_M7CLK_MUX) || defined(__DOXYGEN__)
#define MX8MP_M7CLK_MUX                     4U
#endif

/**
 * @brief   M7 core clock frequency resulting from @p MX8MP_M7CLK_MUX.
 */
#if !defined(MX8MP_M7CLK) || defined(__DOXYGEN__)
#define MX8MP_M7CLK                         800000000U
#endif

/**
 * @brief   Non-cacheable shared memory window (RPMsg vrings and buffers).
 * @note    Set the size to zero to disable the MPU region.
 */
#if !defined(MX8MP_SHMEM_BASE) || defined(__DOXYGEN__)
#define MX8MP_SHMEM_BASE                    0x55000000U
#endif
#if !defined(MX8MP_SHMEM_SIZE) || defined(__DOXYGEN__)
#define MX8MP_SHMEM_SIZE                    (16U * 1024U * 1024U)
#endif

/**
 * @brief   Cacheable DDR window the image executes from.
 */
#if !defined(MX8MP_DDR_BASE) || defined(__DOXYGEN__)
#define MX8MP_DDR_BASE                      0x80000000U
#endif
#if !defined(MX8MP_DDR_SIZE) || defined(__DOXYGEN__)
#define MX8MP_DDR_SIZE                      (16U * 1024U * 1024U)
#endif

/*===========================================================================*/
/* Derived constants and error checks.                                       */
/*===========================================================================*/

#if (MX8MP_M7CLK_MUX == 0U) && (MX8MP_M7CLK != MX8MP_OSC24M)
#error "MX8MP_M7CLK does not match MX8MP_M7CLK_MUX"
#endif
#if (MX8MP_M7CLK_MUX == 4U) && (MX8MP_M7CLK != MX8MP_SYS_PLL1)
#error "MX8MP_M7CLK does not match MX8MP_M7CLK_MUX"
#endif

/**
 * @brief   Core clock, as used by the generic ARMCMx code.
 */
#define MX8MP_CORE_CK                       MX8MP_M7CLK

/**
 * @brief   CMSIS core clock variable, a constant on this port.
 */
#define SystemCoreClock                     MX8MP_CORE_CK

/**
 * @brief   Peripheral reference clock used for UART, GPT, ECSPI, I2C, PWM:
 *          all their roots are left on the 24 MHz oscillator.
 */
#define MX8MP_PERCLK                        MX8MP_OSC24M

/**
 * @name    Clock points
 * @{
 */
#define CLK_CORE                            0U
#define CLK_PERCLK                          1U
#define CLK_ARRAY_SIZE                      2U
/** @} */

/*===========================================================================*/
/* Driver data structures and types.                                         */
/*===========================================================================*/

/*===========================================================================*/
/* Driver macros.                                                            */
/*===========================================================================*/

/**
 * @brief   Returns the frequency of a clock point in Hz.
 */
#define hal_lld_get_clock_point(clkpt)                                      \
  ((clkpt) == CLK_CORE ? (halfreq_t)MX8MP_CORE_CK :                         \
   (clkpt) == CLK_PERCLK ? (halfreq_t)MX8MP_PERCLK : (halfreq_t)0)

/**
 * @brief   Enables a peripheral clock root (24 MHz oscillator, /1) and
 *          requests its gate for the M7 domain.
 */
#define mx8mp_clock_enable(root, ccgr) do {                                 \
  MX8MP_CCM_ROOT(root) = MX8MP_CCM_ROOT_ENABLE | MX8MP_CCM_ROOT_MUX(0) |    \
                         MX8MP_CCM_ROOT_PRE(1) | MX8MP_CCM_ROOT_POST(1);    \
  MX8MP_CCM_CCGR_SET(ccgr) = MX8MP_CCGR_DOMAIN1;                            \
} while (false)

/**
 * @brief   Value of the M7 core clock root register set by
 *          @p mx8mp_clock_init(): enabled, selected source, no division.
 */
#define MX8MP_M7_ROOT_VALUE                                                 \
  (MX8MP_CCM_ROOT_ENABLE | MX8MP_CCM_ROOT_MUX(MX8MP_M7CLK_MUX) |            \
   MX8MP_CCM_ROOT_PRE(1) | MX8MP_CCM_ROOT_POST(1))

/**
 * @name    System Reset Controller
 * @{
 */
#define MX8MP_SRC_M7RCR             (*(volatile uint32_t *)0x3039000CU)
#define MX8MP_SRC_M7RCR_SW_M7C_RST  (1U << 1)
/** @} */

/*===========================================================================*/
/* External declarations.                                                    */
/*===========================================================================*/

/* Various helpers.*/
#include "nvic.h"
#include "cache.h"
#include "mpu_v7m.h"

#ifdef __cplusplus
extern "C" {
#endif
  void hal_lld_init(void);
  void mx8mp_clock_init(void);
  void mx8mp_clock_check(void);
  void mx8mp_mpu_init(void);
#ifdef __cplusplus
}
#endif

#endif /* HAL_LLD_H */

/** @} */
