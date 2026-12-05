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
 * @file    UARTv1/hal_serial_lld.h
 * @brief   i.MX 8M UART serial subsystem low level driver header.
 *
 * @addtogroup SERIAL
 * @{
 */

#ifndef HAL_SERIAL_LLD_H
#define HAL_SERIAL_LLD_H

#if (HAL_USE_SERIAL == TRUE) || defined(__DOXYGEN__)

/*===========================================================================*/
/* Driver constants.                                                         */
/*===========================================================================*/

/**
 * @name    UART registers and bits
 * @{
 */
#define MX8MP_UART_URXD                     0x00U
#define MX8MP_UART_UTXD                     0x40U
#define MX8MP_UART_UCR1                     0x80U
#define MX8MP_UART_UCR2                     0x84U
#define MX8MP_UART_UCR3                     0x88U
#define MX8MP_UART_UCR4                     0x8CU
#define MX8MP_UART_UFCR                     0x90U
#define MX8MP_UART_USR1                     0x94U
#define MX8MP_UART_USR2                     0x98U
#define MX8MP_UART_UBIR                     0xA4U
#define MX8MP_UART_UBMR                     0xA8U
#define MX8MP_UART_UTS                      0xB4U

#define MX8MP_URXD_ERR                      (1U << 14)
#define MX8MP_URXD_OVRRUN                   (1U << 13)
#define MX8MP_URXD_FRMERR                   (1U << 12)
#define MX8MP_URXD_BRK                      (1U << 11)
#define MX8MP_URXD_PRERR                    (1U << 10)

#define MX8MP_UCR1_UARTEN                   (1U << 0)
#define MX8MP_UCR1_TXMPTYEN                 (1U << 6)
#define MX8MP_UCR1_TRDYEN                   (1U << 13)

#define MX8MP_UCR2_SRST                     (1U << 0)
#define MX8MP_UCR2_RXEN                     (1U << 1)
#define MX8MP_UCR2_TXEN                     (1U << 2)
#define MX8MP_UCR2_WS                       (1U << 5)
#define MX8MP_UCR2_STPB                     (1U << 6)
#define MX8MP_UCR2_PROE                     (1U << 7)
#define MX8MP_UCR2_PREN                     (1U << 8)
#define MX8MP_UCR2_IRTS                     (1U << 14)

#define MX8MP_UCR3_RXDMUXSEL                (1U << 2)

#define MX8MP_UCR4_DREN                     (1U << 0)
#define MX8MP_UCR4_OREN                     (1U << 1)

#define MX8MP_UFCR_RXTL(n)                  ((uint32_t)(n) << 0)
#define MX8MP_UFCR_RFDIV_1                  (5U << 7)
#define MX8MP_UFCR_TXTL(n)                  ((uint32_t)(n) << 10)

#define MX8MP_USR1_TRDY                     (1U << 13)
#define MX8MP_USR2_RDR                      (1U << 0)
#define MX8MP_USR2_ORE                      (1U << 1)
#define MX8MP_USR2_TXDC                     (1U << 3)
#define MX8MP_USR2_TXFE                     (1U << 14)

#define MX8MP_UTS_TXFULL                    (1U << 4)
#define MX8MP_UTS_RXEMPTY                   (1U << 5)
/** @} */

/*===========================================================================*/
/* Driver pre-compile time settings.                                         */
/*===========================================================================*/

/**
 * @name    Configuration options
 * @{
 */
#if !defined(MX8MP_SERIAL_USE_UART1) || defined(__DOXYGEN__)
#define MX8MP_SERIAL_USE_UART1              FALSE
#endif
#if !defined(MX8MP_SERIAL_USE_UART2) || defined(__DOXYGEN__)
#define MX8MP_SERIAL_USE_UART2              FALSE
#endif
#if !defined(MX8MP_SERIAL_USE_UART3) || defined(__DOXYGEN__)
#define MX8MP_SERIAL_USE_UART3              FALSE
#endif
#if !defined(MX8MP_SERIAL_USE_UART4) || defined(__DOXYGEN__)
#define MX8MP_SERIAL_USE_UART4              FALSE
#endif

#if !defined(MX8MP_SERIAL_UART_IRQ_PRIORITY) || defined(__DOXYGEN__)
#define MX8MP_SERIAL_UART_IRQ_PRIORITY      12
#endif
/** @} */

/*===========================================================================*/
/* Derived constants and error checks.                                       */
/*===========================================================================*/

#if !MX8MP_SERIAL_USE_UART1 && !MX8MP_SERIAL_USE_UART2 &&                    \
    !MX8MP_SERIAL_USE_UART3 && !MX8MP_SERIAL_USE_UART4
#error "SERIAL driver activated but no UART peripheral assigned"
#endif

/*===========================================================================*/
/* Driver data structures and types.                                         */
/*===========================================================================*/

/**
 * @brief   i.MX 8M Serial Driver configuration structure.
 */
typedef struct hal_serial_config {
  /**
   * @brief Bit rate.
   */
  uint32_t                  speed;
  /* End of the mandatory fields.*/
  /**
   * @brief Extra UCR2 bits: @p MX8MP_UCR2_STPB (2 stop bits),
   *        @p MX8MP_UCR2_PREN (parity), @p MX8MP_UCR2_PROE (odd parity).
   */
  uint32_t                  ucr2;
} SerialConfig;

/**
 * @brief   @p SerialDriver specific data.
 */
#define _serial_driver_data                                                 \
  _base_asynchronous_channel_data                                           \
  /* Driver state.*/                                                        \
  sdstate_t                 state;                                          \
  /* Input queue.*/                                                         \
  input_queue_t             iqueue;                                         \
  /* Output queue.*/                                                        \
  output_queue_t            oqueue;                                         \
  /* Input circular buffer.*/                                               \
  uint8_t                   ib[SERIAL_BUFFERS_SIZE];                        \
  /* Output circular buffer.*/                                              \
  uint8_t                   ob[SERIAL_BUFFERS_SIZE];                        \
  /* End of the mandatory fields.*/                                         \
  /* UART registers base.*/                                                 \
  uint32_t                  base;                                           \
  /* Clock root and gate indexes.*/                                         \
  uint8_t                   clk_root;                                       \
  uint8_t                   clk_gate;                                       \
  /* NVIC line.*/                                                           \
  uint8_t                   irq;

/*===========================================================================*/
/* Driver macros.                                                            */
/*===========================================================================*/

/*===========================================================================*/
/* External declarations.                                                    */
/*===========================================================================*/

#if MX8MP_SERIAL_USE_UART1 && !defined(__DOXYGEN__)
extern SerialDriver SD1;
#endif
#if MX8MP_SERIAL_USE_UART2 && !defined(__DOXYGEN__)
extern SerialDriver SD2;
#endif
#if MX8MP_SERIAL_USE_UART3 && !defined(__DOXYGEN__)
extern SerialDriver SD3;
#endif
#if MX8MP_SERIAL_USE_UART4 && !defined(__DOXYGEN__)
extern SerialDriver SD4;
#endif

#ifdef __cplusplus
extern "C" {
#endif
  void sd_lld_init(void);
  void sd_lld_start(SerialDriver *sdp, const SerialConfig *config);
  void sd_lld_stop(SerialDriver *sdp);
  void sd_lld_serve_interrupt(SerialDriver *sdp);
#ifdef __cplusplus
}
#endif

#endif /* HAL_USE_SERIAL == TRUE */

#endif /* HAL_SERIAL_LLD_H */

/** @} */
