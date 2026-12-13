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
 * @file    I2Cv1/hal_i2c_lld.h
 * @brief   i.MX 8M I2C driver low level header.
 * @details I2CD1..I2CD4 are I2C1..I2C4 (I2C5 and I2C6 are not supported),
 *          master mode only, 7 bit addresses, interrupt driven, no DMA.
 *          The block is the "Freescale/NXP I2C" with IADR/IFDR/I2CR/I2SR/
 *          I2DR registers (RM chapter 17.1).
 *
 * @addtogroup I2C
 * @{
 */

#ifndef HAL_I2C_LLD_H
#define HAL_I2C_LLD_H

#if (HAL_USE_I2C == TRUE) || defined(__DOXYGEN__)

/*===========================================================================*/
/* Driver constants.                                                         */
/*===========================================================================*/

/**
 * @name    I2C registers and bits (offsets from the block base)
 * @{
 */
#define MX8MP_I2C_IADR                      0x00U
#define MX8MP_I2C_IFDR                      0x04U
#define MX8MP_I2C_I2CR                      0x08U
#define MX8MP_I2C_I2SR                      0x0CU
#define MX8MP_I2C_I2DR                      0x10U

/* I2CR.*/
#define MX8MP_I2C_I2CR_IEN                  (1U << 7)
#define MX8MP_I2C_I2CR_IIEN                 (1U << 6)
#define MX8MP_I2C_I2CR_MSTA                 (1U << 5)
#define MX8MP_I2C_I2CR_MTX                  (1U << 4)
#define MX8MP_I2C_I2CR_TXAK                 (1U << 3)
#define MX8MP_I2C_I2CR_RSTA                 (1U << 2)
/* I2SR.*/
#define MX8MP_I2C_I2SR_ICF                  (1U << 7)
#define MX8MP_I2C_I2SR_IAAS                 (1U << 6)
#define MX8MP_I2C_I2SR_IBB                  (1U << 5)
#define MX8MP_I2C_I2SR_IAL                  (1U << 4)
#define MX8MP_I2C_I2SR_SRW                  (1U << 2)
#define MX8MP_I2C_I2SR_IIF                  (1U << 1)
#define MX8MP_I2C_I2SR_RXAK                 (1U << 0)
/** @} */

/*===========================================================================*/
/* Driver pre-compile time settings.                                         */
/*===========================================================================*/

/**
 * @name    Configuration options
 * @{
 */
#if !defined(MX8MP_I2C_USE_I2C1) || defined(__DOXYGEN__)
#define MX8MP_I2C_USE_I2C1                  FALSE
#endif
#if !defined(MX8MP_I2C_USE_I2C2) || defined(__DOXYGEN__)
#define MX8MP_I2C_USE_I2C2                  FALSE
#endif
#if !defined(MX8MP_I2C_USE_I2C3) || defined(__DOXYGEN__)
#define MX8MP_I2C_USE_I2C3                  FALSE
#endif
#if !defined(MX8MP_I2C_USE_I2C4) || defined(__DOXYGEN__)
#define MX8MP_I2C_USE_I2C4                  FALSE
#endif

/**
 * @brief   I2C interrupt priority level setting.
 */
#if !defined(MX8MP_I2C_IRQ_PRIORITY) || defined(__DOXYGEN__)
#define MX8MP_I2C_IRQ_PRIORITY              10
#endif
/** @} */

/*===========================================================================*/
/* Derived constants and error checks.                                       */
/*===========================================================================*/

#if !MX8MP_I2C_USE_I2C1 && !MX8MP_I2C_USE_I2C2 &&                          \
    !MX8MP_I2C_USE_I2C3 && !MX8MP_I2C_USE_I2C4
#error "I2C driver activated but no I2C peripheral assigned"
#endif

/*===========================================================================*/
/* Driver data structures and types.                                         */
/*===========================================================================*/

/**
 * @brief   Type representing an I2C address.
 */
typedef uint16_t i2caddr_t;

/**
 * @brief   Type of I2C driver condition flags.
 */
typedef uint32_t i2cflags_t;

/**
 * @brief   Supported modes for the I2C bus.
 * @note    Only here so that portable code written for the STM32 I2C
 *          driver compiles: the block has no SMBus mode, the modes behave
 *          the same.
 */
typedef enum {
  OPMODE_I2C = 1,
  OPMODE_SMBUS_DEVICE = 2,
  OPMODE_SMBUS_HOST = 3,
} i2copmode_t;

/**
 * @brief   Supported duty cycle modes for the I2C bus.
 * @note    Compatibility only, the i.MX I2C has no duty cycle setting.
 */
typedef enum {
  STD_DUTY_CYCLE = 1,
  FAST_DUTY_CYCLE_2 = 2,
  FAST_DUTY_CYCLE_16_9 = 3,
} i2cdutycycle_t;

/**
 * @brief   I2C driver configuration structure.
 */
struct hal_i2c_config {
  /* End of the mandatory fields.*/
  i2copmode_t     op_mode;       /**< @brief Ignored.                       */
  uint32_t        clock_speed;   /**< @brief Requested SCL frequency in Hz,
                                      the IFDR divider chosen gives this
                                      frequency or less (24 MHz root).      */
  i2cdutycycle_t  duty_cycle;    /**< @brief Ignored.                       */
};

/**
 * @brief   Type of a structure representing an I2C configuration.
 */
typedef struct hal_i2c_config I2CConfig;

/**
 * @brief   Type of a structure representing an I2C driver.
 */
typedef struct hal_i2c_driver I2CDriver;

/**
 * @brief   Structure representing an I2C driver.
 */
struct hal_i2c_driver {
  /**
   * @brief   Driver state.
   */
  i2cstate_t                state;
  /**
   * @brief   Current configuration data.
   */
  const I2CConfig           *config;
  /**
   * @brief   Error flags.
   */
  i2cflags_t                errors;
#if I2C_USE_MUTUAL_EXCLUSION || defined(__DOXYGEN__)
  /**
   * @brief   Mutex protecting the bus.
   */
  mutex_t                   mutex;
#endif /* I2C_USE_MUTUAL_EXCLUSION */
#if defined(I2C_DRIVER_EXT_FIELDS)
  I2C_DRIVER_EXT_FIELDS
#endif
  /* End of the mandatory fields.*/
  /**
   * @brief   Thread waiting for I/O completion.
   */
  thread_reference_t        thread;
  /**
   * @brief   Registers base address.
   */
  uint32_t                  base;
  /**
   * @brief   Clock root and gate indexes.
   */
  uint8_t                   clk_root;
  uint8_t                   clk_gate;
  /**
   * @brief   NVIC line.
   */
  uint8_t                   irq;
  /**
   * @brief   Transfer phase of the interrupt state machine.
   */
  uint8_t                   phase;
  /**
   * @brief   IFDR value for the current configuration.
   */
  uint8_t                   ifdr;
  /**
   * @brief   Clock divider selected by IFDR (SCL = 24 MHz / divider at most).
   */
  uint16_t                  divider;
  /**
   * @brief   Slave address byte (7 bit address, R/W bit clear).
   */
  uint8_t                   addr;
  /**
   * @brief   Transfer buffers and positions.
   */
  const uint8_t             *txbuf;
  uint8_t                   *rxbuf;
  size_t                    txbytes;
  size_t                    rxbytes;
  size_t                    txidx;
  size_t                    rxidx;
};

/*===========================================================================*/
/* Driver macros.                                                            */
/*===========================================================================*/

/**
 * @brief   Get errors from I2C driver.
 *
 * @param[in] i2cp      pointer to the @p I2CDriver object
 *
 * @notapi
 */
#define i2c_lld_get_errors(i2cp) ((i2cp)->errors)

/*===========================================================================*/
/* External declarations.                                                    */
/*===========================================================================*/

#if !defined(__DOXYGEN__)
#if MX8MP_I2C_USE_I2C1
extern I2CDriver I2CD1;
#endif
#if MX8MP_I2C_USE_I2C2
extern I2CDriver I2CD2;
#endif
#if MX8MP_I2C_USE_I2C3
extern I2CDriver I2CD3;
#endif
#if MX8MP_I2C_USE_I2C4
extern I2CDriver I2CD4;
#endif
#endif /* !defined(__DOXYGEN__) */

#ifdef __cplusplus
extern "C" {
#endif
  void i2c_lld_init(void);
  void i2c_lld_start(I2CDriver *i2cp);
  void i2c_lld_stop(I2CDriver *i2cp);
  void i2c_lld_soft_stop(I2CDriver *i2cp);
  msg_t i2c_lld_master_transmit_timeout(I2CDriver *i2cp, i2caddr_t addr,
                                        const uint8_t *txbuf, size_t txbytes,
                                        uint8_t *rxbuf, size_t rxbytes,
                                        sysinterval_t timeout);
  msg_t i2c_lld_master_receive_timeout(I2CDriver *i2cp, i2caddr_t addr,
                                       uint8_t *rxbuf, size_t rxbytes,
                                       sysinterval_t timeout);
#ifdef __cplusplus
}
#endif

#endif /* HAL_USE_I2C == TRUE */

#endif /* HAL_I2C_LLD_H */

/** @} */
