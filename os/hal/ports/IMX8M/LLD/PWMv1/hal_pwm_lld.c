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
 * @file    PWMv1/hal_pwm_lld.c
 * @brief   i.MX 8M PWM subsystem low level driver source.
 * @details Each block runs from its root clock (24 MHz oscillator) through
 *          the prescaler. The output is set at the start of a period and
 *          cleared when the counter reaches the sample (duty) value; a
 *          sample of 0 keeps the output at its idle level (low for
 *          PWM_OUTPUT_ACTIVE_HIGH). A block is started with sample 0, so
 *          nothing is output until a width is written.
 *
 *          Duty values go through the block's 4-word sample FIFO, which
 *          loads one word per period. To keep the latency at one period a
 *          new value is written only when the FIFO is (nearly) empty
 *          (MX8MP_PWM_FIFO_LEVEL) and only when it differs from the last
 *          written one; a value that could not be written is kept and
 *          written by the next call.
 * @note    Pad multiplexing is done by the board code.
 *
 * @addtogroup PWM
 * @{
 */

#include "hal.h"

#if (HAL_USE_PWM == TRUE) || defined(__DOXYGEN__)

/*===========================================================================*/
/* Driver local definitions.                                                 */
/*===========================================================================*/

#define REG(pwmp, off)  (*(volatile uint32_t *)((pwmp)->base + (off)))

/* Longest period: PWMPR = 0xFFFE (0xFFFF means the same).*/
#define PWM_MAX_PERIOD                      65536U

/*===========================================================================*/
/* Driver exported variables.                                                */
/*===========================================================================*/

#if MX8MP_PWM_USE_PWM1 || defined(__DOXYGEN__)
PWMDriver PWMD1;
#endif
#if MX8MP_PWM_USE_PWM2 || defined(__DOXYGEN__)
PWMDriver PWMD2;
#endif
#if MX8MP_PWM_USE_PWM3 || defined(__DOXYGEN__)
PWMDriver PWMD3;
#endif
#if MX8MP_PWM_USE_PWM4 || defined(__DOXYGEN__)
PWMDriver PWMD4;
#endif

/*===========================================================================*/
/* Driver local variables and types.                                         */
/*===========================================================================*/

/*===========================================================================*/
/* Driver local functions.                                                   */
/*===========================================================================*/

/**
 * @brief   Period register value of a period in counter clocks.
 */
static uint32_t pwm_period_reg(pwmcnt_t period) {

  if (period < 2U) {
    period = 2U;
  }
  else if (period > PWM_MAX_PERIOD) {
    period = PWM_MAX_PERIOD;
  }
  return (uint32_t)period - 2U;
}

/**
 * @brief   Writes the wanted duty cycle to the sample FIFO if it is due.
 */
static void pwm_push_sample(PWMDriver *pwmp) {

  if (pwmp->want == pwmp->have) {
    return;
  }
  if ((REG(pwmp, MX8MP_PWM_PWMSR) & MX8MP_PWMSR_FIFOAV_MASK) >
      MX8MP_PWM_FIFO_LEVEL) {
    return;
  }
  REG(pwmp, MX8MP_PWM_PWMSAR) = pwmp->want;
  pwmp->have = pwmp->want;
}

/**
 * @brief   Sets up a driver structure.
 */
static void pwm_object_init(PWMDriver *pwmp, uint32_t base,
                            uint8_t root, uint8_t gate) {

  pwmObjectInit(pwmp);
  pwmp->channels = PWM_CHANNELS;
  pwmp->clock    = MX8MP_PERCLK;
  pwmp->base     = base;
  pwmp->clk_root = root;
  pwmp->clk_gate = gate;
}

/*===========================================================================*/
/* Driver interrupt handlers.                                                */
/*===========================================================================*/

/*===========================================================================*/
/* Driver exported functions.                                                */
/*===========================================================================*/

/**
 * @brief   Low level PWM driver initialization.
 *
 * @notapi
 */
void pwm_lld_init(void) {

#if MX8MP_PWM_USE_PWM1
  pwm_object_init(&PWMD1, MX8MP_PWM1_BASE, MX8MP_ROOT_PWM1, MX8MP_CCGR_PWM1);
#endif
#if MX8MP_PWM_USE_PWM2
  pwm_object_init(&PWMD2, MX8MP_PWM2_BASE, MX8MP_ROOT_PWM2, MX8MP_CCGR_PWM2);
#endif
#if MX8MP_PWM_USE_PWM3
  pwm_object_init(&PWMD3, MX8MP_PWM3_BASE, MX8MP_ROOT_PWM3, MX8MP_CCGR_PWM3);
#endif
#if MX8MP_PWM_USE_PWM4
  pwm_object_init(&PWMD4, MX8MP_PWM4_BASE, MX8MP_ROOT_PWM4, MX8MP_CCGR_PWM4);
#endif
}

/**
 * @brief   Configures and activates the PWM peripheral.
 * @details The block is reset, started with a duty of 0 and the period of
 *          the configuration.
 *
 * @param[in] pwmp      pointer to the @p PWMDriver object
 *
 * @notapi
 */
void pwm_lld_start(PWMDriver *pwmp) {
  const PWMConfig *cfg = pwmp->config;
  uint32_t div, cr;
  unsigned n;

  mx8mp_clock_enable(pwmp->clk_root, pwmp->clk_gate);

  /* Prescaler: nearest integer divider of the clock, 1..4096.*/
  osalDbgAssert(cfg->frequency > 0U, "invalid frequency");
  div = (pwmp->clock + cfg->frequency / 2U) / cfg->frequency;
  if (div < 1U) {
    div = 1U;
  }
  else if (div > 4096U) {
    div = 4096U;
  }

  /* Software reset (also empties the FIFO), self clearing.*/
  REG(pwmp, MX8MP_PWM_PWMCR) = 0U;
  REG(pwmp, MX8MP_PWM_PWMCR) = MX8MP_PWMCR_SWR;
  for (n = 0U; n < 1000U; n++) {
    if ((REG(pwmp, MX8MP_PWM_PWMCR) & MX8MP_PWMCR_SWR) == 0U) {
      break;
    }
  }

  /* The pin idles at the inactive level when the sample is 0.*/
  cr = MX8MP_PWMCR_CLKSRC_IPG_HIGHFREQ | MX8MP_PWMCR_PRESCALER(div) |
       MX8MP_PWMCR_STOPEN | MX8MP_PWMCR_DOZEN | MX8MP_PWMCR_WAITEN;
  if (cfg->channels[0].mode == PWM_OUTPUT_ACTIVE_LOW) {
    cr |= MX8MP_PWMCR_POUTC_CLR_ON_ROLLOVER;
  }
  REG(pwmp, MX8MP_PWM_PWMCR) = cr;
  REG(pwmp, MX8MP_PWM_PWMIR) = 0U;
  REG(pwmp, MX8MP_PWM_PWMSR) = MX8MP_PWMSR_FWE | MX8MP_PWMSR_CMP |
                               MX8MP_PWMSR_ROV;
  REG(pwmp, MX8MP_PWM_PWMSAR) = 0U;
  pwmp->want = 0U;
  pwmp->have = 0U;
  REG(pwmp, MX8MP_PWM_PWMPR) = pwm_period_reg(cfg->period);
  REG(pwmp, MX8MP_PWM_PWMCR) = cr | MX8MP_PWMCR_EN;
}

/**
 * @brief   Deactivates the PWM peripheral.
 * @details The block is reset: counter stopped, output at its idle level.
 *
 * @param[in] pwmp      pointer to the @p PWMDriver object
 *
 * @notapi
 */
void pwm_lld_stop(PWMDriver *pwmp) {

  if (pwmp->state == PWM_READY) {
    REG(pwmp, MX8MP_PWM_PWMCR) = 0U;
    REG(pwmp, MX8MP_PWM_PWMCR) = MX8MP_PWMCR_SWR;
  }
}

/**
 * @brief   Changes the period the PWM peripheral.
 * @note    A write to the period register restarts the counter.
 *
 * @param[in] pwmp      pointer to a @p PWMDriver object
 * @param[in] period    new cycle time in ticks
 *
 * @notapi
 */
void pwm_lld_change_period(PWMDriver *pwmp, pwmcnt_t period) {

  REG(pwmp, MX8MP_PWM_PWMPR) = pwm_period_reg(period);
}

/**
 * @brief   Enables a PWM channel.
 * @details Only channel 0 exists. The new width takes effect in the next
 *          period at the earliest.
 *
 * @param[in] pwmp      pointer to a @p PWMDriver object
 * @param[in] channel   PWM channel identifier
 * @param[in] width     PWM pulse width as clock pulses number
 *
 * @notapi
 */
void pwm_lld_enable_channel(PWMDriver *pwmp,
                            pwmchannel_t channel,
                            pwmcnt_t width) {

  if (channel != 0U) {
    return;
  }
  /* A width of the whole period or more is a constant active level.*/
  if (width > 0xFFFFU) {
    width = 0xFFFFU;
  }
  pwmp->want = (uint16_t)width;
  pwm_push_sample(pwmp);
}

/**
 * @brief   Disables a PWM channel: the output returns to its idle level.
 *
 * @param[in] pwmp      pointer to a @p PWMDriver object
 * @param[in] channel   PWM channel identifier
 *
 * @notapi
 */
void pwm_lld_disable_channel(PWMDriver *pwmp, pwmchannel_t channel) {

  if (channel != 0U) {
    return;
  }
  pwmp->want = 0U;
  pwm_push_sample(pwmp);
}

#endif /* HAL_USE_PWM == TRUE */

/** @} */
