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
 * @file    GPTv1/hal_st_lld.c
 * @brief   ST Driver subsystem low level driver code for the i.MX GPT.
 *
 * @addtogroup ST
 * @{
 */

#include "hal.h"

#if (OSAL_ST_MODE != OSAL_ST_MODE_NONE) || defined(__DOXYGEN__)

/*===========================================================================*/
/* Driver local definitions.                                                 */
/*===========================================================================*/

/* GPT1 is IRQ 55: vector table offset 0x40 + 55 * 4 = 0x11C.*/
#define MX8MP_GPT1_HANDLER                  Vector11C

/*===========================================================================*/
/* Driver exported variables.                                                */
/*===========================================================================*/

/*===========================================================================*/
/* Driver local types.                                                       */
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

#if (OSAL_ST_MODE == OSAL_ST_MODE_PERIODIC) || defined(__DOXYGEN__)
/**
 * @brief   System Timer vector (SysTick).
 *
 * @isr
 */
OSAL_IRQ_HANDLER(SysTick_Handler) {

  OSAL_IRQ_PROLOGUE();

  st_lld_serve_interrupt();

  OSAL_IRQ_EPILOGUE();
}
#endif /* OSAL_ST_MODE == OSAL_ST_MODE_PERIODIC */

#if (OSAL_ST_MODE == OSAL_ST_MODE_FREERUNNING) || defined(__DOXYGEN__)
/**
 * @brief   GPT1 interrupt handler.
 *
 * @isr
 */
OSAL_IRQ_HANDLER(MX8MP_GPT1_HANDLER) {

  OSAL_IRQ_PROLOGUE();

  st_lld_serve_interrupt();

  OSAL_IRQ_EPILOGUE();
}
#endif /* OSAL_ST_MODE == OSAL_ST_MODE_FREERUNNING */

/*===========================================================================*/
/* Driver exported functions.                                                */
/*===========================================================================*/

/**
 * @brief   Low level ST driver initialization.
 *
 * @notapi
 */
void st_lld_init(void) {

#if OSAL_ST_MODE == OSAL_ST_MODE_FREERUNNING
  /* Clock root on the 24 MHz oscillator and gate requested for the M7.*/
  mx8mp_clock_enable(MX8MP_ROOT_GPT1, MX8MP_CCGR_GPT1);

  /* Software reset, then free-running from the peripheral clock (the GPT1
     root). DBGEN stays clear: the counter stops while a debugger halts the
     core, so the virtual timers stay in sync.*/
  MX8MP_GPT_REG(MX8MP_GPT_CR) = 0U;
  MX8MP_GPT_REG(MX8MP_GPT_CR) = MX8MP_GPT_CR_SWR;
  while ((MX8MP_GPT_REG(MX8MP_GPT_CR) & MX8MP_GPT_CR_SWR) != 0U) {
  }
  MX8MP_GPT_REG(MX8MP_GPT_IR)   = 0U;
  MX8MP_GPT_REG(MX8MP_GPT_PR)   = (MX8MP_GPT1_CLK / OSAL_ST_FREQUENCY) - 1U;
  MX8MP_GPT_REG(MX8MP_GPT_OCR1) = 0U;
  MX8MP_GPT_REG(MX8MP_GPT_SR)   = 0x3FU;
  MX8MP_GPT_REG(MX8MP_GPT_CR)   = MX8MP_GPT_CR_CLKSRC_PER | MX8MP_GPT_CR_FRR |
                                  MX8MP_GPT_CR_ENMOD;
  MX8MP_GPT_REG(MX8MP_GPT_CR)  |= MX8MP_GPT_CR_EN;

  /* IRQ enabled.*/
  nvicEnableVector(GPT1_IRQn, MX8MP_ST_IRQ_PRIORITY);
#endif /* OSAL_ST_MODE == OSAL_ST_MODE_FREERUNNING */

#if OSAL_ST_MODE == OSAL_ST_MODE_PERIODIC
  /* Periodic systick mode, the Cortex-Mx internal systick timer is used
     in this mode.*/
  SysTick->LOAD = (MX8MP_CORE_CK / OSAL_ST_FREQUENCY) - 1U;
  SysTick->VAL = 0;
  SysTick->CTRL = SysTick_CTRL_CLKSOURCE_Msk |
                  SysTick_CTRL_ENABLE_Msk |
                  SysTick_CTRL_TICKINT_Msk;

  /* IRQ enabled.*/
  nvicSetSystemHandlerPriority(HANDLER_SYSTICK, MX8MP_ST_IRQ_PRIORITY);
#endif /* OSAL_ST_MODE == OSAL_ST_MODE_PERIODIC */
}

/**
 * @brief   IRQ handling code.
 */
void st_lld_serve_interrupt(void) {
#if OSAL_ST_MODE == OSAL_ST_MODE_FREERUNNING
  static uint32_t last_check;
  uint32_t now = MX8MP_GPT_REG(MX8MP_GPT_CNT);
  uint32_t sr = MX8MP_GPT_REG(MX8MP_GPT_SR);

  /* A Linux reboot sets the M7 clock root back to 200 MHz; look about
     every millisecond.*/
  if ((now - last_check) >= (OSAL_ST_FREQUENCY / 1000U)) {
    last_check = now;
    mx8mp_clock_check();
  }

  MX8MP_GPT_REG(MX8MP_GPT_SR) = sr;
  if (((sr & MX8MP_GPT_SR_OF1) != 0U) &&
      ((MX8MP_GPT_REG(MX8MP_GPT_IR) & MX8MP_GPT_IR_OF1IE) != 0U))
#endif
  {
    osalSysLockFromISR();
    osalOsTimerHandlerI();
    osalSysUnlockFromISR();
  }
}

#endif /* OSAL_ST_MODE != OSAL_ST_MODE_NONE */

/** @} */
