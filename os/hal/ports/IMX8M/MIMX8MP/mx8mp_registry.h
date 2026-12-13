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
 * @file    MIMX8MP/mx8mp_registry.h
 * @brief   i.MX 8M Plus Cortex-M7 capabilities registry.
 *
 * @addtogroup HAL
 * @{
 */

#ifndef MX8MP_REGISTRY_H
#define MX8MP_REGISTRY_H

/**
 * @name    Peripheral base addresses (A53 and M7 see them at the same place)
 * @{
 */
#define MX8MP_GPIO1_BASE        0x30200000U
#define MX8MP_GPIO2_BASE        0x30210000U
#define MX8MP_GPIO3_BASE        0x30220000U
#define MX8MP_GPIO4_BASE        0x30230000U
#define MX8MP_GPIO5_BASE        0x30240000U
#define MX8MP_WDOG3_BASE        0x302A0000U
#define MX8MP_GPT1_BASE         0x302D0000U
#define MX8MP_IOMUXC_BASE       0x30330000U
#define MX8MP_SRC_BASE          0x30390000U
#define MX8MP_ECSPI1_BASE       0x30820000U
#define MX8MP_ECSPI2_BASE       0x30830000U
#define MX8MP_ECSPI3_BASE       0x30840000U
#define MX8MP_I2C1_BASE         0x30A20000U
#define MX8MP_I2C2_BASE         0x30A30000U
#define MX8MP_I2C3_BASE         0x30A40000U
#define MX8MP_I2C4_BASE         0x30A50000U
#define MX8MP_UART1_BASE        0x30860000U
#define MX8MP_UART3_BASE        0x30880000U
#define MX8MP_UART2_BASE        0x30890000U
#define MX8MP_UART4_BASE        0x30A60000U
#define MX8MP_MU1_B_BASE        0x30AB0000U
/** @} */

/**
 * @name    i.MX 8M Plus capabilities
 * @{
 */
/* GPT attributes.*/
#define MX8MP_HAS_GPT1          TRUE

/* UART attributes.*/
#define MX8MP_HAS_UART1         TRUE
#define MX8MP_HAS_UART2         TRUE
#define MX8MP_HAS_UART3         TRUE
#define MX8MP_HAS_UART4         TRUE

/* ECSPI attributes.*/
#define MX8MP_HAS_ECSPI1        TRUE
#define MX8MP_HAS_ECSPI2        TRUE
#define MX8MP_HAS_ECSPI3        TRUE

/* I2C attributes (I2C5 and I2C6 exist but are not supported).*/
#define MX8MP_HAS_I2C1          TRUE
#define MX8MP_HAS_I2C2          TRUE
#define MX8MP_HAS_I2C3          TRUE
#define MX8MP_HAS_I2C4          TRUE

/* GPIO attributes.*/
#define MX8MP_NUM_GPIO_PORTS    5U
/** @} */

#endif /* MX8MP_REGISTRY_H */

/** @} */
