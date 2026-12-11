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
 * @file    PWMv1/hal_pwm_lld.h
 * @brief   i.MX 8M PWM subsystem low level driver header.
 * @details PWMD1..PWMD4 are the PWM1..PWM4 blocks. Each block is a 16-bit
 *          counter with ONE output, so a driver has a single usable channel
 *          (channel 0); PWM_CHANNELS is 4 only so that portable code written
 *          for the STM32 timers (ArduPilot: 4 channel groups) compiles. The
 *          other channels must be configured PWM_OUTPUT_DISABLED, enabling
 *          one is ignored.
 *
 *          The counter runs from the block's root clock (24 MHz oscillator),
 *          divided by the 12-bit prescaler to PWMConfig.frequency. A period
 *          of N clocks is PWMPR = N - 2, so 2..65537 clocks are possible.
 *          No callbacks and no interrupts: the notification functions of the
 *          generic driver do nothing.
 *
 * @addtogroup PWM
 * @{
 */

#ifndef HAL_PWM_LLD_H
#define HAL_PWM_LLD_H

#if (HAL_USE_PWM == TRUE) || defined(__DOXYGEN__)

/*===========================================================================*/
/* Driver constants.                                                         */
/*===========================================================================*/

/**
 * @name    PWM registers and bits
 * @{
 */
#define MX8MP_PWM_PWMCR                     0x00U
#define MX8MP_PWM_PWMSR                     0x04U
#define MX8MP_PWM_PWMIR                     0x08U
#define MX8MP_PWM_PWMSAR                    0x0CU
#define MX8MP_PWM_PWMPR                     0x10U
#define MX8MP_PWM_PWMCNR                    0x14U

#define MX8MP_PWMCR_EN                      (1U << 0)
#define MX8MP_PWMCR_SWR                     (1U << 3)
#define MX8MP_PWMCR_PRESCALER(n)            (((uint32_t)(n) - 1U) << 4)
#define MX8MP_PWMCR_POUTC_SET_ON_ROLLOVER   (0U << 18)
#define MX8MP_PWMCR_POUTC_CLR_ON_ROLLOVER   (1U << 18)
#define MX8MP_PWMCR_CLKSRC_IPG_HIGHFREQ     (2U << 16)
#define MX8MP_PWMCR_WAITEN                  (1U << 23)
#define MX8MP_PWMCR_DOZEN                   (1U << 24)
#define MX8MP_PWMCR_STOPEN                  (1U << 25)

#define MX8MP_PWMSR_FIFOAV_MASK             0x7U
#define MX8MP_PWMSR_FWE                     (1U << 6)
#define MX8MP_PWMSR_CMP                     (1U << 5)
#define MX8MP_PWMSR_ROV                     (1U << 4)
/** @} */

/**
 * @name    Complementary outputs (STM32 timers): not available here, the
 *          constants only let portable code compile.
 * @{
 */
#define PWM_COMPLEMENTARY_OUTPUT_MASK       0xF0U
#define PWM_COMPLEMENTARY_OUTPUT_DISABLED   0x00U
#define PWM_COMPLEMENTARY_OUTPUT_ACTIVE_HIGH 0x10U
#define PWM_COMPLEMENTARY_OUTPUT_ACTIVE_LOW 0x20U
/** @} */

/**
 * @brief   Number of channels of a PWM driver (see the file comment).
 */
#define PWM_CHANNELS                        4

/*===========================================================================*/
/* Driver pre-compile time settings.                                         */
/*===========================================================================*/

/**
 * @name    Configuration options
 * @{
 */
#if !defined(MX8MP_PWM_USE_PWM1) || defined(__DOXYGEN__)
#define MX8MP_PWM_USE_PWM1                  FALSE
#endif
#if !defined(MX8MP_PWM_USE_PWM2) || defined(__DOXYGEN__)
#define MX8MP_PWM_USE_PWM2                  FALSE
#endif
#if !defined(MX8MP_PWM_USE_PWM3) || defined(__DOXYGEN__)
#define MX8MP_PWM_USE_PWM3                  FALSE
#endif
#if !defined(MX8MP_PWM_USE_PWM4) || defined(__DOXYGEN__)
#define MX8MP_PWM_USE_PWM4                  FALSE
#endif

/**
 * @brief   Highest FIFO level at which a new duty cycle is written to the
 *          4-word sample FIFO. The FIFO feeds one sample per period, so
 *          every queued word is a period of extra latency: new values are
 *          only written when at most this many words are waiting, otherwise
 *          the driver keeps the newest one and writes it on a later call.
 */
#if !defined(MX8MP_PWM_FIFO_LEVEL) || defined(__DOXYGEN__)
#define MX8MP_PWM_FIFO_LEVEL                0U
#endif
/** @} */

/*===========================================================================*/
/* Derived constants and error checks.                                       */
/*===========================================================================*/

#if !MX8MP_PWM_USE_PWM1 && !MX8MP_PWM_USE_PWM2 &&                          \
    !MX8MP_PWM_USE_PWM3 && !MX8MP_PWM_USE_PWM4
#error "PWM driver activated but no PWM peripheral assigned"
#endif

#if MX8MP_PWM_FIFO_LEVEL > 3U
#error "invalid MX8MP_PWM_FIFO_LEVEL"
#endif

/*===========================================================================*/
/* Driver data structures and types.                                         */
/*===========================================================================*/

/**
 * @brief   PWM mode type.
 */
typedef uint32_t pwmmode_t;

/**
 * @brief   PWM channel type.
 */
typedef uint8_t pwmchannel_t;

/**
 * @brief   PWM counter type (periods and widths, in counter clocks).
 */
typedef uint32_t pwmcnt_t;

/**
 * @brief   PWM channels mask type.
 */
typedef uint32_t pwmchnmsk_t;

/**
 * @brief   Driver channel configuration structure.
 */
typedef struct {
  /**
   * @brief   Channel active logic level: PWM_OUTPUT_DISABLED,
   *          PWM_OUTPUT_ACTIVE_HIGH or PWM_OUTPUT_ACTIVE_LOW.
   */
  pwmmode_t                 mode;
  /**
   * @brief   Channel callback pointer (not used by this driver).
   */
  pwmcallback_t             callback;
} PWMChannelConfig;

/**
 * @brief   Driver configuration structure.
 */
typedef struct {
  /**
   * @brief   Counter frequency in Hz: the 24 MHz root clock divided by an
   *          integer 1..4096 (24, 12, 8, 6, 4, 3, 2, 1 MHz, ...).
   */
  uint32_t                  frequency;
  /**
   * @brief   Period in counter clocks, 2..65537.
   */
  pwmcnt_t                  period;
  /**
   * @brief   Periodic callback pointer (not used by this driver).
   */
  pwmcallback_t             callback;
  /**
   * @brief   Channels configurations; only channel 0 exists.
   */
  PWMChannelConfig          channels[PWM_CHANNELS];
} PWMConfig;

/**
 * @brief   Structure representing a PWM driver.
 */
struct PWMDriver {
  /**
   * @brief   Driver state.
   */
  pwmstate_t                state;
  /**
   * @brief   Current driver configuration data.
   */
  const PWMConfig           *config;
  /**
   * @brief   Current PWM period in ticks.
   */
  pwmcnt_t                  period;
  /**
   * @brief   Mask of the enabled channels.
   */
  pwmchnmsk_t               enabled;
  /**
   * @brief   Number of channels in this instance.
   */
  pwmchannel_t              channels;
  /* End of the mandatory fields.*/
  /**
   * @brief   Clock the prescaler divides, in Hz.
   */
  uint32_t                  clock;
  /**
   * @brief   PWM registers base.
   */
  uint32_t                  base;
  /**
   * @brief   Clock root and gate indexes.
   */
  uint8_t                   clk_root;
  uint8_t                   clk_gate;
  /**
   * @brief   Duty cycle the application asked for (clocks) and the one
   *          last written to the sample FIFO.
   */
  uint16_t                  want;
  uint16_t                  have;
};

/*===========================================================================*/
/* Driver macros.                                                            */
/*===========================================================================*/

/**
 * @brief   Notifications are not supported (no interrupts, no callbacks):
 *          enabling or disabling them does nothing.
 * @{
 */
#define pwm_lld_enable_periodic_notification(pwmp) (void)(pwmp)
#define pwm_lld_disable_periodic_notification(pwmp) (void)(pwmp)
#define pwm_lld_enable_channel_notification(pwmp, channel) (void)(pwmp)
#define pwm_lld_disable_channel_notification(pwmp, channel) (void)(pwmp)
/** @} */

/*===========================================================================*/
/* External declarations.                                                    */
/*===========================================================================*/

#if MX8MP_PWM_USE_PWM1 && !defined(__DOXYGEN__)
extern PWMDriver PWMD1;
#endif

#if MX8MP_PWM_USE_PWM2 && !defined(__DOXYGEN__)
extern PWMDriver PWMD2;
#endif

#if MX8MP_PWM_USE_PWM3 && !defined(__DOXYGEN__)
extern PWMDriver PWMD3;
#endif

#if MX8MP_PWM_USE_PWM4 && !defined(__DOXYGEN__)
extern PWMDriver PWMD4;
#endif

#ifdef __cplusplus
extern "C" {
#endif
  void pwm_lld_init(void);
  void pwm_lld_start(PWMDriver *pwmp);
  void pwm_lld_stop(PWMDriver *pwmp);
  void pwm_lld_change_period(PWMDriver *pwmp, pwmcnt_t period);
  void pwm_lld_enable_channel(PWMDriver *pwmp,
                              pwmchannel_t channel,
                              pwmcnt_t width);
  void pwm_lld_disable_channel(PWMDriver *pwmp, pwmchannel_t channel);
#ifdef __cplusplus
}
#endif

#endif /* HAL_USE_PWM == TRUE */

#endif /* HAL_PWM_LLD_H */

/** @} */
