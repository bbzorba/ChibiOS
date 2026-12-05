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

#ifndef MCUCONF_H
#define MCUCONF_H

/*
 * i.MX 8M Plus Cortex-M7 drivers configuration.
 * Priorities: 0 is the highest, 15 the lowest.
 */
#define MIMX8MP_MCUCONF

/*
 * HAL driver system settings.
 */
#define MX8MP_NO_INIT                       FALSE
#define MX8MP_M7CLK_MUX                     4U
#define MX8MP_M7CLK                         800000000U

/*
 * ST driver system settings.
 */
#define MX8MP_ST_IRQ_PRIORITY               8

/*
 * SERIAL driver system settings.
 */
#define MX8MP_SERIAL_USE_UART1              FALSE
#define MX8MP_SERIAL_USE_UART2              FALSE
#define MX8MP_SERIAL_USE_UART3              FALSE
#define MX8MP_SERIAL_USE_UART4              TRUE
#define MX8MP_SERIAL_UART_IRQ_PRIORITY      12

#endif /* MCUCONF_H */
