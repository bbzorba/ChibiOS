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
 * @file    MIMX8MP/hal_lld.c
 * @brief   i.MX 8M Plus Cortex-M7 HAL Driver subsystem low level driver code.
 *
 * @addtogroup HAL
 * @{
 */

#include "hal.h"

/*===========================================================================*/
/* Driver local definitions.                                                 */
/*===========================================================================*/

/* Gates the M7 always needs, whatever Linux does with its own requests:
   pad mux, bus fabric while the A53 cluster sleeps, OCRAM/RDC, debug, the
   Messaging Unit (doorbells to Linux) and OCOTP (unique ID). Without the
   domain-1 request an M7 access to a gate Linux switched off never
   completes and stalls the whole SoC.*/
static const uint8_t mx8mp_m7_gates[] = {
  MX8MP_CCGR_IOMUX, MX8MP_CCGR_IPMUX1, MX8MP_CCGR_IPMUX2, MX8MP_CCGR_IPMUX3,
  MX8MP_CCGR_OCRAM, MX8MP_CCGR_RDC,
  MX8MP_CCGR_SIM_M, MX8MP_CCGR_SIM_MAIN, MX8MP_CCGR_SIM_S,
  MX8MP_CCGR_SIM_WAKEUP,
  MX8MP_CCGR_DEBUG, MX8MP_CCGR_SEC_DEBUG,
  MX8MP_CCGR_MU, MX8MP_CCGR_OCOTP,
  MX8MP_CCGR_GPIO1, MX8MP_CCGR_GPIO2, MX8MP_CCGR_GPIO3, MX8MP_CCGR_GPIO4,
  MX8MP_CCGR_GPIO5,
};

/*===========================================================================*/
/* Driver exported variables.                                                */
/*===========================================================================*/

/*===========================================================================*/
/* Driver local variables and types.                                         */
/*===========================================================================*/

/*===========================================================================*/
/* Driver local functions.                                                   */
/*===========================================================================*/

/*===========================================================================*/
/* Driver interrupt handlers.                                                */
/*===========================================================================*/

/*===========================================================================*/
/* Driver exported functions.                                                */
/*===========================================================================*/

/**
 * @brief   MPU setup for an M7 image running next to Linux.
 * @details Called from @p __cpu_init(), before the caches are enabled and
 *          before .data/.bss are touched. Region numbers grow with priority.
 *          - 0: the whole 4 GB no access, XN (background). The default
 *               memory map treats large parts of the address space as
 *               Normal memory (0x00000000-0x3FFFFFFF, 0x60000000-0x9FFFFFFF)
 *               and the M7 may read Normal memory speculatively, e.g.
 *               through a register that holds a timestamp. On this SoC some
 *               of those addresses have nothing behind them that answers: a
 *               speculative read there never completes and the core stalls
 *               on the bus with no fault (seen when the microsecond clock
 *               passed 0x08000000 at 134.2 s, FlexSPI window, and
 *               0x28800000 at 679.5 s). The MPU suppresses speculative
 *               accesses to a no-access region, so only the windows below
 *               are reachable at all.
 *          - 1: peripheral space 0x30000000-0x3FFFFFFF as Device, XN. The
 *               M7's speculative reads into this space otherwise disturb
 *               other bus masters (seen as eMMC errors under U-Boot).
 *          - 2: the shared memory window (RPMsg) Normal, non-cacheable, XN:
 *               the M7 caches are not coherent with the A53s.
 *          - 3: the M7's DDR window Normal, write-back cacheable,
 *               executable.
 *          The system space (0xE0000000-0xE00FFFFF: NVIC, SCB, MPU) is
 *          always reachable, the MPU does not apply to it.
 */
void mx8mp_mpu_init(void) {

  mpuDisable();

  mpuConfigureRegion(MPU_REGION_0, 0x00000000U,
                     MPU_RASR_ATTR_AP_NA_NA | MPU_RASR_ATTR_XN |
                     MPU_RASR_SIZE_4G | MPU_RASR_ENABLE);

  mpuConfigureRegion(MPU_REGION_1, 0x30000000U,
                     MPU_RASR_ATTR_AP_RW_RW | MPU_RASR_ATTR_SHARED_DEVICE |
                     MPU_RASR_ATTR_XN | MPU_RASR_SIZE_256M | MPU_RASR_ENABLE);

#if MX8MP_SHMEM_SIZE > 0U
  mpuConfigureRegion(MPU_REGION_2, MX8MP_SHMEM_BASE,
                     MPU_RASR_ATTR_AP_RW_RW | MPU_RASR_ATTR_NON_CACHEABLE |
                     MPU_RASR_ATTR_S | MPU_RASR_ATTR_XN |
                     MPU_RASR_SIZE(__builtin_ctz(MX8MP_SHMEM_SIZE) - 1U) |
                     MPU_RASR_ENABLE);
#else
  mpuConfigureRegion(MPU_REGION_2, 0U, 0U);
#endif

  mpuConfigureRegion(MPU_REGION_3, MX8MP_DDR_BASE,
                     MPU_RASR_ATTR_AP_RW_RW | MPU_RASR_ATTR_CACHEABLE_WB_WA |
                     MPU_RASR_SIZE(__builtin_ctz(MX8MP_DDR_SIZE) - 1U) |
                     MPU_RASR_ENABLE);

  /* Regions possibly left behind by a bootloader (the M7 has 8 or 16).*/
  for (uint32_t r = 4U; r < ((MPU->TYPE >> 8U) & 0xFFU); r++) {
    mpuConfigureRegion(r, 0U, 0U);
  }

  mpuEnable(MPU_CTRL_PRIVDEFENA);
}

/**
 * @brief   M7 clock setup.
 * @details Selects the M7 core clock root and requests the gates the M7
 *          needs for its own domain. PLLs, bus roots and power domains are
 *          left to Linux/ATF.
 * @note    Peripheral drivers enable their own roots and gates with
 *          @p mx8mp_clock_enable().
 */
void mx8mp_clock_init(void) {

#if MX8MP_NO_INIT == FALSE
  /* Core clock root: the selected source, no division.*/
  MX8MP_CCM_ROOT(MX8MP_ROOT_ARM_M7) = MX8MP_M7_ROOT_VALUE;

  for (unsigned i = 0U; i < sizeof(mx8mp_m7_gates); i++) {
    MX8MP_CCM_CCGR_SET(mx8mp_m7_gates[i]) = MX8MP_CCGR_DOMAIN1;
  }
#endif
}

/**
 * @brief   Restores the M7 core clock root if something changed it.
 * @details A Linux reboot (A53 only) runs the boot ROM and U-Boot SPL
 *          again, which sets this root back to its reset value (200 MHz)
 *          while the M7 keeps running. Called from the system timer
 *          interrupt, about once per millisecond: one register read.
 */
void mx8mp_clock_check(void) {

#if MX8MP_NO_INIT == FALSE
  if (MX8MP_CCM_ROOT(MX8MP_ROOT_ARM_M7) != MX8MP_M7_ROOT_VALUE) {
    MX8MP_CCM_ROOT(MX8MP_ROOT_ARM_M7) = MX8MP_M7_ROOT_VALUE;
  }
#endif
}

/**
 * @brief   Low level HAL driver initialization.
 *
 * @notapi
 */
void hal_lld_init(void) {

  /* Clocks are already set up from __early_init().*/
}

/**
 * @brief   Resets the M7 core, nothing else.
 * @details Sets SRC_M7RCR.SW_M7C_RST. Dirty data cache lines are written
 *          back first, so DDR words that must survive the reset (reboot
 *          flags, persistent data) reach the memory. Execution restarts at
 *          the TCM vector table, the loader that U-Boot started.
 */
void mx8mp_system_reset(void) {

  __disable_irq();
  SCB_CleanDCache();
  __DSB();
  MX8MP_SRC_M7RCR |= MX8MP_SRC_M7RCR_SW_M7C_RST;
  __DSB();
  while (true) {
  }
}

/**
 * @brief   Core initialization hook, replaces the weak one in crt1.c.
 * @details The MPU must be programmed before the caches are switched on,
 *          the shared window below 0x80000000 would otherwise be cached.
 */
void __cpu_init(void) {

  mx8mp_mpu_init();
  SCB_EnableICache();
  SCB_EnableDCache();
}

/** @} */
