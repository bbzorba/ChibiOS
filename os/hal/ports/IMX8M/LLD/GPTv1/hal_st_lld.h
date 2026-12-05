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
 * @file    GPTv1/hal_st_lld.h
 * @brief   ST Driver subsystem low level driver header for the i.MX GPT.
 * @details Free running (tick-less) mode uses GPT1: a 32-bit up-counter
 *          clocked from the GPT1 clock root (24 MHz oscillator) through
 *          the 12-bit prescaler, with output compare 1 as the alarm.
 *          Periodic mode uses the Cortex-M SysTick.
 *
 * @addtogroup ST
 * @{
 */

#ifndef HAL_ST_LLD_H
#define HAL_ST_LLD_H

#include "mimx8ml8_cm7.h"

/*===========================================================================*/
/* Driver constants.                                                         */
/*===========================================================================*/

#define ST_LLD_NUM_ALARMS                   1U

/**
 * @name    GPT registers
 * @{
 */
#define MX8MP_GPT_CR                        0x00U
#define MX8MP_GPT_PR                        0x04U
#define MX8MP_GPT_SR                        0x08U
#define MX8MP_GPT_IR                        0x0CU
#define MX8MP_GPT_OCR1                      0x10U
#define MX8MP_GPT_CNT                       0x24U

#define MX8MP_GPT_CR_EN                     (1U << 0)
#define MX8MP_GPT_CR_ENMOD                  (1U << 1)
#define MX8MP_GPT_CR_CLKSRC_PER             (1U << 6)
#define MX8MP_GPT_CR_FRR                    (1U << 9)
#define MX8MP_GPT_CR_SWR                    (1U << 15)
#define MX8MP_GPT_SR_OF1                    (1U << 0)
#define MX8MP_GPT_IR_OF1IE                  (1U << 0)

#define MX8MP_GPT_REG(off)                  (*(volatile uint32_t *)(MX8MP_GPT1_BASE + (off)))
/** @} */

/*===========================================================================*/
/* Driver pre-compile time settings.                                         */
/*===========================================================================*/

/**
 * @brief   SysTick interrupt priority level setting (periodic mode).
 */
#if !defined(MX8MP_ST_IRQ_PRIORITY) || defined(__DOXYGEN__)
#define MX8MP_ST_IRQ_PRIORITY               8
#endif

/**
 * @brief   GPT1 input clock (its clock root).
 */
#if !defined(MX8MP_GPT1_CLK) || defined(__DOXYGEN__)
#define MX8MP_GPT1_CLK                      MX8MP_OSC24M
#endif

/*===========================================================================*/
/* Derived constants and error checks.                                       */
/*===========================================================================*/

#if OSAL_ST_MODE == OSAL_ST_MODE_FREERUNNING
#if OSAL_ST_RESOLUTION != 32
#error "GPT1 is a 32-bit timer, OSAL_ST_RESOLUTION must be 32"
#endif
#if (MX8MP_GPT1_CLK % OSAL_ST_FREQUENCY) != 0
#error "the GPT1 clock is not a multiple of OSAL_ST_FREQUENCY"
#endif
#if ((MX8MP_GPT1_CLK / OSAL_ST_FREQUENCY) - 1) > 0xFFF
#error "OSAL_ST_FREQUENCY too low for the GPT1 prescaler"
#endif
#endif

/*===========================================================================*/
/* Driver data structures and types.                                         */
/*===========================================================================*/

/*===========================================================================*/
/* Driver macros.                                                            */
/*===========================================================================*/

/*===========================================================================*/
/* External declarations.                                                    */
/*===========================================================================*/

#ifdef __cplusplus
extern "C" {
#endif
  void st_lld_init(void);
  void st_lld_serve_interrupt(void);
#ifdef __cplusplus
}
#endif

/*===========================================================================*/
/* Driver inline functions.                                                  */
/*===========================================================================*/

#if (OSAL_ST_MODE != OSAL_ST_MODE_NONE) || defined(__DOXYGEN__)

/**
 * @brief   Returns the time counter value.
 *
 * @return              The counter value.
 *
 * @notapi
 */
static inline systime_t st_lld_get_counter(void) {

  return (systime_t)MX8MP_GPT_REG(MX8MP_GPT_CNT);
}

/**
 * @brief   Starts the alarm.
 * @note    Makes sure that no spurious alarms are triggered after
 *          this call.
 *
 * @param[in] abstime   the time to be set for the first alarm
 *
 * @notapi
 */
static inline void st_lld_start_alarm(systime_t abstime) {

  MX8MP_GPT_REG(MX8MP_GPT_OCR1) = (uint32_t)abstime;
  MX8MP_GPT_REG(MX8MP_GPT_SR)   = MX8MP_GPT_SR_OF1;
  MX8MP_GPT_REG(MX8MP_GPT_IR)   = MX8MP_GPT_IR_OF1IE;
}

/**
 * @brief   Stops the alarm interrupt.
 *
 * @notapi
 */
static inline void st_lld_stop_alarm(void) {

  MX8MP_GPT_REG(MX8MP_GPT_IR) = 0U;
}

/**
 * @brief   Sets the alarm time.
 *
 * @param[in] abstime   the time to be set for the next alarm
 *
 * @notapi
 */
static inline void st_lld_set_alarm(systime_t abstime) {

  MX8MP_GPT_REG(MX8MP_GPT_OCR1) = (uint32_t)abstime;
}

/**
 * @brief   Returns the current alarm time.
 *
 * @return              The currently set alarm time.
 *
 * @notapi
 */
static inline systime_t st_lld_get_alarm(void) {

  return (systime_t)MX8MP_GPT_REG(MX8MP_GPT_OCR1);
}

/**
 * @brief   Determines if the alarm is active.
 *
 * @return              The alarm status.
 * @retval false        if the alarm is not active.
 * @retval true         is the alarm is active
 *
 * @notapi
 */
static inline bool st_lld_is_alarm_active(void) {

  return (bool)((MX8MP_GPT_REG(MX8MP_GPT_IR) & MX8MP_GPT_IR_OF1IE) != 0U);
}

#endif /* OSAL_ST_MODE != OSAL_ST_MODE_NONE */

#endif /* HAL_ST_LLD_H */

/** @} */
