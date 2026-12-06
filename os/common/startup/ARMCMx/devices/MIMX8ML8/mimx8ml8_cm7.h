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
 * @file    MIMX8ML8/mimx8ml8_cm7.h
 * @brief   Minimal CMSIS device header for the i.MX 8M Plus Cortex-M7.
 * @details Only the core configuration and the interrupt numbers used by
 *          the ChibiOS port. Register blocks are described by the LLD
 *          drivers themselves. Interrupt numbers are from the i.MX 8M Plus
 *          reference manual (IMX8MPRM), chapter "Interrupts and DMA
 *          Events", Cortex-M7 column.
 */

#ifndef MIMX8ML8_CM7_H
#define MIMX8ML8_CM7_H

#ifdef __cplusplus
extern "C" {
#endif

typedef enum IRQn {
  /* Cortex-M7 core exceptions.*/
  NonMaskableInt_IRQn         = -14,
  HardFault_IRQn              = -13,
  MemoryManagement_IRQn       = -12,
  BusFault_IRQn               = -11,
  UsageFault_IRQn             = -10,
  SVCall_IRQn                 = -5,
  DebugMonitor_IRQn           = -4,
  PendSV_IRQn                 = -2,
  SysTick_IRQn                = -1,

  /* i.MX 8M Plus peripheral interrupts (M7 view).*/
  WDOG3_IRQn                  = 10,
  UART1_IRQn                  = 26,
  UART2_IRQn                  = 27,
  UART3_IRQn                  = 28,
  UART4_IRQn                  = 29,
  ECSPI1_IRQn                 = 31,
  ECSPI2_IRQn                 = 32,
  ECSPI3_IRQn                 = 33,
  I2C1_IRQn                   = 35,
  I2C2_IRQn                   = 36,
  I2C3_IRQn                   = 37,
  I2C4_IRQn                   = 38,
  GPT1_IRQn                   = 55,
  GPIO1_Combined_0_15_IRQn    = 64,
  GPIO1_Combined_16_31_IRQn   = 65,
  GPIO2_Combined_0_15_IRQn    = 66,
  GPIO2_Combined_16_31_IRQn   = 67,
  GPIO3_Combined_0_15_IRQn    = 68,
  GPIO3_Combined_16_31_IRQn   = 69,
  GPIO4_Combined_0_15_IRQn    = 70,
  GPIO4_Combined_16_31_IRQn   = 71,
  GPIO5_Combined_0_15_IRQn    = 72,
  GPIO5_Combined_16_31_IRQn   = 73,
  I2C5_IRQn                   = 76,
  I2C6_IRQn                   = 77,
  GPT2_IRQn                   = 54,
  PWM1_IRQn                   = 81,
  PWM2_IRQn                   = 82,
  PWM3_IRQn                   = 83,
  PWM4_IRQn                   = 84,
  MU1_M7_IRQn                 = 97,
  CAN1_IRQn                   = 142,
  CAN1_ERROR_IRQn             = 143,
  CAN2_IRQn                   = 144,
  CAN2_ERROR_IRQn             = 145,
} IRQn_Type;

/* Cortex-M7 core configuration.*/
#define __CM7_REV                 0x0101U
#define __MPU_PRESENT             1
#define __NVIC_PRIO_BITS          4
#define __Vendor_SysTickConfig    0
#define __FPU_PRESENT             1
#define __FPU_DP                  1
#define __ICACHE_PRESENT          1
#define __DCACHE_PRESENT          1
#define __DTCM_PRESENT            1

#include "core_cm7.h"

/* The reset of this core is owned by the SoC's System Reset Controller, so
   the system reset goes through SRC_M7RCR: it resets the M7 only (TCM, DDR
   and Linux on the A53s are left alone), see mx8mp_system_reset() in
   hal_lld.c.*/
#undef NVIC_SystemReset
#define NVIC_SystemReset            mx8mp_system_reset
__NO_RETURN void mx8mp_system_reset(void);

#ifdef __cplusplus
}
#endif

#endif /* MIMX8ML8_CM7_H */
