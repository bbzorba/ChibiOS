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
 * @file    GPIOv1/hal_pal_lld.h
 * @brief   PAL subsystem low level driver header for the i.MX 8M GPIO.
 * @details Five 32-bit GPIO banks. Pad multiplexing and electrical
 *          settings live in the IOMUXC, one register pair per pad, and
 *          are not expressible as a PAL mode: the board code programs
 *          them (@p mx8mp_iomuxc_set()). PAL modes here only select the
 *          GPIO direction.
 * @warning The banks are shared with Linux on the Cortex-A53s and the
 *          i.MX 8M GPIO block has no atomic set/clear registers: every
 *          write is a read-modify-write of DR/GDIR. Only drive pins of
 *          banks, or pins, that Linux never writes, or the two cores can
 *          lose each other's updates.
 *
 * @addtogroup PAL
 * @{
 */

#ifndef HAL_PAL_LLD_H
#define HAL_PAL_LLD_H

#if (HAL_USE_PAL == TRUE) || defined(__DOXYGEN__)

/*===========================================================================*/
/* Unsupported modes and specific modes                                      */
/*===========================================================================*/

#undef PAL_MODE_INPUT_ANALOG

/**
 * @brief   GPIO combined interrupts priority.
 */
#if !defined(MX8MP_PAL_IRQ_PRIORITY) || defined(__DOXYGEN__)
#define MX8MP_PAL_IRQ_PRIORITY      10
#endif

/* Specifies the new pin modes and the new initialization API.*/
#define PAL_NEW_INIT

/*===========================================================================*/
/* I/O Ports Types and constants.                                            */
/*===========================================================================*/

/**
 * @brief   GPIO bank registers.
 */
typedef struct {
  volatile uint32_t DR;
  volatile uint32_t GDIR;
  volatile uint32_t PSR;
  volatile uint32_t ICR1;
  volatile uint32_t ICR2;
  volatile uint32_t IMR;
  volatile uint32_t ISR;
  volatile uint32_t EDGE_SEL;
} mx8mp_gpio_t;

/**
 * @name    Port related definitions
 * @{
 */
/**
 * @brief   Width, in bits, of an I/O port.
 */
#define PAL_IOPORTS_WIDTH           32U

/**
 * @brief   Whole port mask.
 */
#define PAL_WHOLE_PORT              ((ioportmask_t)0xFFFFFFFFU)
/** @} */

/**
 * @name    Line handling macros
 * @{
 */
/**
 * @brief   Forms a line identifier.
 * @details The bank base address is 64 KB aligned, the pad number goes in
 *          the low 5 bits.
 */
#define PAL_LINE(port, pad)                                                 \
  ((ioline_t)((uint32_t)(port)) | ((uint32_t)(pad)))

/**
 * @brief   Decodes a port identifier from a line identifier.
 */
#define PAL_PORT(line)                                                      \
  ((mx8mp_gpio_t *)(((uint32_t)(line)) & 0xFFFFFFE0U))

/**
 * @brief   Decodes a pad identifier from a line identifier.
 */
#define PAL_PAD(line)                                                       \
  ((uint32_t)((uint32_t)(line) & 0x0000001FU))

/**
 * @brief   Value identifying an invalid line.
 */
#define PAL_NOLINE                  0U
/** @} */

/**
 * @brief   Type of digital I/O port sized unsigned integer.
 */
typedef uint32_t ioportmask_t;

/**
 * @brief   Type of digital I/O modes.
 */
typedef uint32_t iomode_t;

/**
 * @brief   Type of an I/O line.
 */
typedef uint32_t ioline_t;

/**
 * @brief   Type of an event mode.
 */
typedef uint32_t iopadevent_t;

/**
 * @brief   Port Identifier.
 */
typedef mx8mp_gpio_t *ioportid_t;

/**
 * @brief   Type of an pad identifier.
 */
typedef uint32_t iopadid_t;

/*===========================================================================*/
/* I/O Ports Identifiers.                                                    */
/*===========================================================================*/

#define IOPORT1                     ((mx8mp_gpio_t *)MX8MP_GPIO1_BASE)
#define IOPORT2                     ((mx8mp_gpio_t *)MX8MP_GPIO2_BASE)
#define IOPORT3                     ((mx8mp_gpio_t *)MX8MP_GPIO3_BASE)
#define IOPORT4                     ((mx8mp_gpio_t *)MX8MP_GPIO4_BASE)
#define IOPORT5                     ((mx8mp_gpio_t *)MX8MP_GPIO5_BASE)

#define GPIO1                       IOPORT1
#define GPIO2                       IOPORT2
#define GPIO3                       IOPORT3
#define GPIO4                       IOPORT4
#define GPIO5                       IOPORT5

/* Letter aliases (GPIOA = GPIO1 ... GPIOE = GPIO5), so that board
   descriptions written with STM32-style port letters work unchanged.*/
#define GPIOA                       IOPORT1
#define GPIOB                       IOPORT2
#define GPIOC                       IOPORT3
#define GPIOD                       IOPORT4
#define GPIOE                       IOPORT5

/*===========================================================================*/
/* Implementation, some of the following macros could be implemented as      */
/* functions, if so please put them in pal_lld.c.                            */
/*===========================================================================*/

/**
 * @brief   Low level PAL subsystem initialization.
 *
 * @notapi
 */
#define pal_lld_init() __pal_lld_init()

/**
 * @brief   Reads the physical I/O port states.
 *
 * @notapi
 */
#define pal_lld_readport(port) ((ioportmask_t)((port)->PSR))

/**
 * @brief   Reads the output latch.
 *
 * @notapi
 */
#define pal_lld_readlatch(port) ((ioportmask_t)((port)->DR))

/**
 * @brief   Writes a bits mask on a I/O port.
 *
 * @notapi
 */
#define pal_lld_writeport(port, bits) ((port)->DR = (uint32_t)(bits))

/**
 * @brief   Sets a bits mask on a I/O port.
 *
 * @notapi
 */
#define pal_lld_setport(port, bits) _pal_lld_modifyport(port, 0U, bits)

/**
 * @brief   Clears a bits mask on a I/O port.
 *
 * @notapi
 */
#define pal_lld_clearport(port, bits) _pal_lld_modifyport(port, bits, 0U)

/**
 * @brief   Toggles a bits mask on a I/O port.
 *
 * @notapi
 */
#define pal_lld_toggleport(port, bits) _pal_lld_toggleport(port, bits)

/**
 * @brief   Pads group mode setup.
 *
 * @notapi
 */
#define pal_lld_setgroupmode(port, mask, offset, mode)                      \
  _pal_lld_setgroupmode(port, (mask) << (offset), mode)

/**
 * @brief   Reads a logical state from an I/O pad.
 *
 * @notapi
 */
#define pal_lld_readpad(port, pad) (((port)->PSR >> (pad)) & 1U)

/**
 * @brief   Writes a logical state on an output pad.
 *
 * @notapi
 */
#define pal_lld_writepad(port, pad, bit) do {                               \
  if ((bit) != PAL_LOW)                                                     \
    pal_lld_setport(port, 1U << (pad));                                     \
  else                                                                      \
    pal_lld_clearport(port, 1U << (pad));                                   \
} while (false)

/**
 * @brief   Sets a pad logical state to @p PAL_HIGH.
 *
 * @notapi
 */
#define pal_lld_setpad(port, pad) pal_lld_setport(port, 1U << (pad))

/**
 * @brief   Clears a pad logical state to @p PAL_LOW.
 *
 * @notapi
 */
#define pal_lld_clearpad(port, pad) pal_lld_clearport(port, 1U << (pad))

/**
 * @brief   Toggles a pad logical state.
 *
 * @notapi
 */
#define pal_lld_togglepad(port, pad) pal_lld_toggleport(port, 1U << (pad))

/**
 * @brief   Pad mode setup.
 *
 * @notapi
 */
#define pal_lld_setpadmode(port, pad, mode)                                 \
  _pal_lld_setgroupmode(port, 1U << (pad), mode)

#if (PAL_USE_CALLBACKS == TRUE) || (PAL_USE_WAIT == TRUE) ||                 \
    defined(__DOXYGEN__)
/**
 * @brief   Bank index (0..4) of a GPIO port.
 */
#define MX8MP_GPIO_INDEX(port)                                              \
  ((((uint32_t)(port)) - MX8MP_GPIO1_BASE) >> 16U)

/**
 * @brief   Pad event enable.
 */
#define pal_lld_enablepadevent(port, pad, mode)                             \
  _pal_lld_enablepadevent(port, pad, mode)

/**
 * @brief   Pad event disable.
 */
#define pal_lld_disablepadevent(port, pad)                                  \
  _pal_lld_disablepadevent(port, pad)

/**
 * @brief   Returns a PAL event structure associated to a pad.
 */
#define pal_lld_get_pad_event(port, pad)                                    \
  &_pal_events[(MX8MP_GPIO_INDEX(port) * 32U) + (pad)]

/**
 * @brief   Returns a PAL event structure associated to a line.
 */
#define pal_lld_get_line_event(line)                                        \
  &_pal_events[(MX8MP_GPIO_INDEX(PAL_PORT(line)) * 32U) + PAL_PAD(line)]

/**
 * @brief   Pad event enable check.
 */
#define pal_lld_ispadeventenabled(port, pad)                                \
  (((port)->IMR & (1U << (pad))) != 0U)

#if !defined(__DOXYGEN__)
extern palevent_t _pal_events[MX8MP_NUM_GPIO_PORTS * 32U];
#endif
#endif /* PAL_USE_CALLBACKS || PAL_USE_WAIT */

#ifdef __cplusplus
extern "C" {
#endif
  void __pal_lld_init(void);
#if (PAL_USE_CALLBACKS == TRUE) || (PAL_USE_WAIT == TRUE)
  void _pal_lld_enablepadevent(ioportid_t port, iopadid_t pad,
                               iopadevent_t mode);
  void _pal_lld_disablepadevent(ioportid_t port, iopadid_t pad);
#endif
  void _pal_lld_modifyport(ioportid_t port, ioportmask_t clear,
                           ioportmask_t set);
  void _pal_lld_toggleport(ioportid_t port, ioportmask_t bits);
  void _pal_lld_setgroupmode(ioportid_t port, ioportmask_t mask,
                             iomode_t mode);
  void mx8mp_iomuxc_set(uint32_t mux_off, uint32_t mux_mode,
                        uint32_t pad_off, uint32_t pad_ctl,
                        uint32_t sel_off, uint32_t sel_val);
#ifdef __cplusplus
}
#endif

#endif /* HAL_USE_PAL == TRUE */

#endif /* HAL_PAL_LLD_H */

/** @} */
