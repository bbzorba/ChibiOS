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
 * @file    RPMSGv1/mx8mp_rpmsg.h
 * @brief   i.MX 8M RPMsg (virtio) link to Linux, header.
 * @details The M7 is the virtio device of an RPMsg vdev that Linux attaches
 *          to (remoteproc "attach" mode). The link carries a byte stream for
 *          a serial driver instance; on Linux it shows up as /dev/ttyRPMSG*
 *          (imx_rpmsg_tty).
 *
 * @addtogroup SERIAL
 * @{
 */

#ifndef MX8MP_RPMSG_H
#define MX8MP_RPMSG_H

#if (HAL_USE_SERIAL == TRUE) || defined(__DOXYGEN__)

/*===========================================================================*/
/* Driver constants.                                                         */
/*===========================================================================*/

/**
 * @name    Shared memory layout (inside the MX8MP_SHMEM window)
 * @{
 */
#define MX8MP_RPMSG_VRING0_BASE             0x55000000U /**< Linux RX.      */
#define MX8MP_RPMSG_VRING1_BASE             0x55008000U /**< Linux TX.      */
#define MX8MP_RPMSG_RSC_TABLE_BASE          0x550FF000U
#define MX8MP_RPMSG_BUF_BASE                0x55400000U
#define MX8MP_RPMSG_BUF_SIZE                0x00100000U
/** @} */

/**
 * @name    Virtio and RPMsg constants
 * @{
 */
#define MX8MP_RPMSG_VRING_NUM               256U
#define MX8MP_RPMSG_VRING_ALIGN             0x1000U
#define MX8MP_RPMSG_MSG_SIZE                512U
#define MX8MP_RPMSG_HDR_SIZE                16U
#define MX8MP_RPMSG_MAX_PAYLOAD             (MX8MP_RPMSG_MSG_SIZE -         \
                                             MX8MP_RPMSG_HDR_SIZE)
#define MX8MP_RPMSG_NS_ADDR                 53U
#define MX8MP_RPMSG_ENDPOINT                30U
/** @} */

/*===========================================================================*/
/* Driver pre-compile time settings.                                         */
/*===========================================================================*/

/**
 * @brief   Name of the RPMsg channel announced to Linux.
 * @note    imx_rpmsg_tty binds to "rpmsg-virtual-tty-channel-1".
 */
#if !defined(MX8MP_RPMSG_CHANNEL_NAME) || defined(__DOXYGEN__)
#define MX8MP_RPMSG_CHANNEL_NAME            "rpmsg-virtual-tty-channel-1"
#endif

/**
 * @brief   Priority of the RPMsg polling thread.
 */
#if !defined(MX8MP_RPMSG_THREAD_PRIORITY) || defined(__DOXYGEN__)
#define MX8MP_RPMSG_THREAD_PRIORITY         (NORMALPRIO + 20)
#endif

/**
 * @brief   Polling period of the RPMsg thread when nothing wakes it earlier.
 */
#if !defined(MX8MP_RPMSG_POLL_US) || defined(__DOXYGEN__)
#define MX8MP_RPMSG_POLL_US                 1000
#endif

/*===========================================================================*/
/* Driver data structures and types.                                         */
/*===========================================================================*/

/**
 * @brief   Link statistics, free running 32 bit counters since boot.
 * @note    Written by the RPMsg thread only; read-only for everybody else.
 */
typedef struct {
  uint32_t rx_msgs;             /**< Messages from Linux put into the queue.*/
  uint32_t rx_bytes;            /**< Payload bytes of those messages.       */
  uint32_t tx_msgs;             /**< Messages sent to Linux (no NS).        */
  uint32_t tx_bytes;            /**< Payload bytes of those messages.       */
  uint32_t kicks;               /**< Doorbells sent to Linux.               */
  uint32_t mu_rx;               /**< Doorbells received from Linux.         */
  uint32_t tx_ring_full;        /**< Output data waiting, no free buffer.   */
  uint32_t rx_queue_full;       /**< Input queue had no room for a message. */
} mx8mp_rpmsg_stats_t;

/*===========================================================================*/
/* External declarations.                                                    */
/*===========================================================================*/

#ifdef __cplusplus
extern "C" {
#endif
  void mx8mp_rpmsg_init(void);
  void mx8mp_rpmsg_start(SerialDriver *sdp);
  void mx8mp_rpmsg_stop(SerialDriver *sdp);
  void mx8mp_rpmsg_notify(void);
  void mx8mp_rpmsg_get_stats(mx8mp_rpmsg_stats_t *sp);
#ifdef __cplusplus
}
#endif

#endif /* HAL_USE_SERIAL == TRUE */

#endif /* MX8MP_RPMSG_H */

/** @} */
