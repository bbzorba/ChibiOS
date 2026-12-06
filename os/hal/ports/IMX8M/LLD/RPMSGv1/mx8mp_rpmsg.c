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
 * @file    RPMSGv1/mx8mp_rpmsg.c
 * @brief   i.MX 8M RPMsg (virtio) link to Linux, source.
 * @details Polled implementation, no interrupt is used. One thread wakes up
 *          every millisecond, or when the serial output queue signals, and
 *          - follows the vdev status Linux writes into the resource table,
 *          - empties the Messaging Unit receive register (a doorbell from
 *            Linux; it must be read or Linux's mailbox transmit blocks),
 *          - moves the messages Linux put in vring1 into the serial input
 *            queue,
 *          - sends the serial output queue through vring0,
 *          - rings the doorbell only when it filled a used ring.
 *
 *          vring0 is Linux's receive queue, vring1 its transmit queue; the
 *          M7 is the virtio device on both. The shared window is Normal
 *          non-cacheable in the MPU, so only barriers are needed.
 *
 * @addtogroup SERIAL
 * @{
 */

#include "hal.h"

#if (HAL_USE_SERIAL == TRUE) || defined(__DOXYGEN__)

#if MX8MP_SERIAL_USE_RPMSG1 || defined(__DOXYGEN__)

#include <string.h>
#include "mx8mp_rpmsg.h"

/*===========================================================================*/
/* Driver local definitions.                                                 */
/*===========================================================================*/

/* Messaging Unit 1, side B (the M7).*/
#define MU_TR(n)                (*(volatile uint32_t *)(MX8MP_MU1_B_BASE + 4U * (n)))
#define MU_RR(n)                (*(volatile uint32_t *)(MX8MP_MU1_B_BASE + 0x10U + 4U * (n)))
#define MU_SR                   (*(volatile uint32_t *)(MX8MP_MU1_B_BASE + 0x20U))
#define MU_SR_RF(n)             (1U << (27U - (n)))
#define MU_SR_TE(n)             (1U << (23U - (n)))
#define MU_CHANNEL              1U

/* Resource table (remoteproc), layout as in the NXP SDK.*/
#define RSC_VDEV                3U
#define VIRTIO_ID_RPMSG         7U
#define VIRTIO_RPMSG_F_NS       1U
#define RSC_VDEV_NOTIFYID       2U

#define VIRTIO_STATUS_DRIVER_OK 0x04U

typedef struct {
  uint32_t da;
  uint32_t align;
  uint32_t num;
  uint32_t notifyid;
  uint32_t reserved;
} rsc_vring_t;

typedef struct {
  uint32_t ver;
  uint32_t num;
  uint32_t reserved[2];
  uint32_t offset[1];
  /* fw_rsc_vdev, with its type.*/
  uint32_t type;
  uint32_t id;
  uint32_t notifyid;
  uint32_t dfeatures;
  uint32_t gfeatures;
  uint32_t config_len;
  uint8_t  status;
  uint8_t  num_of_vrings;
  uint8_t  reserved2[2];
  rsc_vring_t vring[2];
} rsc_table_t;

/* The learned Linux endpoint address survives an M7 restart.*/
#define PEER_MAGIC              0x52504D47U
typedef struct {
  uint32_t magic;
  uint32_t addr;
} peer_t;

/* Virtio split ring, legacy layout.*/
typedef struct {
  uint64_t addr;
  uint32_t len;
  uint16_t flags;
  uint16_t next;
} vring_desc_t;

typedef struct {
  uint32_t id;
  uint32_t len;
} vring_used_elem_t;

typedef struct {
  volatile vring_desc_t       *desc;
  volatile uint16_t           *avail_idx;
  volatile uint16_t           *avail_ring;
  volatile uint16_t           *used_idx;
  volatile vring_used_elem_t  *used_ring;
} vring_t;

/* RPMsg message header and name service message.*/
typedef struct {
  uint32_t src;
  uint32_t dst;
  uint32_t reserved;
  uint16_t len;
  uint16_t flags;
} rpmsg_hdr_t;

typedef struct {
  char     name[32];
  uint32_t addr;
  uint32_t flags;
} rpmsg_ns_msg_t;

#define RSC_TABLE               ((volatile rsc_table_t *)MX8MP_RPMSG_RSC_TABLE_BASE)
#define PEER                    ((volatile peer_t *)(MX8MP_RPMSG_RSC_TABLE_BASE + 0x80U))
/* Counts up while this firmware runs. U-Boot's preboot reads it twice: if it
   moves, the M7 is running and U-Boot does not load and restart it (Linux
   reboots on its own then). Outside the 256 bytes U-Boot clears.*/
#define ALIVE                   (*(volatile uint32_t *)(MX8MP_RPMSG_RSC_TABLE_BASE + 0x100U))

#define NUM                     MX8MP_RPMSG_VRING_NUM
#define RPMSG_THREAD_STACK      2048U

/*===========================================================================*/
/* Driver exported variables.                                                */
/*===========================================================================*/

/*===========================================================================*/
/* Driver local variables and types.                                         */
/*===========================================================================*/

static THD_WORKING_AREA(rpmsg_wa, RPMSG_THREAD_STACK);
static thread_t *rpmsg_thread;
static SerialDriver *rpmsg_sdp;

static vring_t vring[2];
/* Used ring indexes. The M7 puts every buffer it takes straight into the
   used ring, so they are also the next avail ring entries to look at.*/
static uint16_t used_idx[2];
static bool ready;              /* vdev is DRIVER_OK and rings are synced.  */
static bool ns_pending;
static uint8_t kick_pending;    /* bit n: vring n needs a doorbell.         */
static uint8_t tx_buf[MX8MP_RPMSG_MAX_PAYLOAD];
static mx8mp_rpmsg_stats_t stats;

/*===========================================================================*/
/* Driver local functions.                                                   */
/*===========================================================================*/

static void vring_setup(vring_t *vr, uint32_t base) {

  vr->desc       = (volatile vring_desc_t *)base;
  vr->avail_idx  = (volatile uint16_t *)(base + NUM * 16U + 2U);
  vr->avail_ring = (volatile uint16_t *)(base + NUM * 16U + 4U);
  /* The used ring starts at the next alignment boundary after the avail
     ring (flags, idx, ring[], used_event).*/
  base += (NUM * 16U + 4U + NUM * 2U + 2U + MX8MP_RPMSG_VRING_ALIGN - 1U) &
          ~(MX8MP_RPMSG_VRING_ALIGN - 1U);
  vr->used_idx   = (volatile uint16_t *)(base + 2U);
  vr->used_ring  = (volatile vring_used_elem_t *)(base + 4U);
}

static bool table_is_valid(void) {
  volatile rsc_table_t *t = RSC_TABLE;

  return (t->ver == 1U) && (t->num == 1U) &&
         (t->offset[0] == offsetof(rsc_table_t, type)) &&
         (t->type == RSC_VDEV) && (t->id == VIRTIO_ID_RPMSG);
}

static void table_write(void) {
  volatile rsc_table_t *t = RSC_TABLE;
  unsigned i;

  PEER->magic = 0U;
  t->ver           = 1U;
  t->num           = 1U;
  t->reserved[0]   = 0U;
  t->reserved[1]   = 0U;
  t->offset[0]     = offsetof(rsc_table_t, type);
  t->type          = RSC_VDEV;
  t->id            = VIRTIO_ID_RPMSG;
  t->notifyid      = RSC_VDEV_NOTIFYID;
  t->dfeatures     = VIRTIO_RPMSG_F_NS;
  t->gfeatures     = 0U;
  t->config_len    = 0U;
  t->status        = 0U;
  t->num_of_vrings = 2U;
  t->reserved2[0]  = 0U;
  t->reserved2[1]  = 0U;
  for (i = 0U; i < 2U; i++) {
    t->vring[i].da       = (i == 0U) ? MX8MP_RPMSG_VRING0_BASE :
                                       MX8MP_RPMSG_VRING1_BASE;
    t->vring[i].align    = MX8MP_RPMSG_VRING_ALIGN;
    t->vring[i].num      = NUM;
    t->vring[i].notifyid = i;
    t->vring[i].reserved = 0U;
  }
  __DSB();
}

static bool peer_valid(void) {

  return PEER->magic == PEER_MAGIC;
}

static void peer_set(uint32_t addr) {

  PEER->magic = 0U;
  PEER->addr  = addr;
  __DMB();
  PEER->magic = PEER_MAGIC;
}

/**
 * @brief   Checks a buffer address given by Linux.
 * @details The M7 only maps the shared window as non-cacheable, so a buffer
 *          anywhere else would be stale or corrupt.
 */
static bool buffer_ok(const volatile vring_desc_t *d, uint32_t min_len) {

  uint64_t addr = d->addr;
  uint32_t len = d->len;

  return (addr >= MX8MP_SHMEM_BASE) && (len >= min_len) &&
         (len <= MX8MP_SHMEM_SIZE) &&
         (addr - MX8MP_SHMEM_BASE <= MX8MP_SHMEM_SIZE - len);
}

/**
 * @brief   Returns the buffer at the head of the avail ring to the device
 *          side used ring.
 */
static void ring_return(unsigned q, uint16_t head, uint32_t len) {
  vring_t *vr = &vring[q];
  volatile vring_used_elem_t *e = &vr->used_ring[used_idx[q] % NUM];

  e->id  = head;
  e->len = len;
  __DMB();
  used_idx[q]++;
  *vr->used_idx = used_idx[q];
  __DMB();
}

/**
 * @brief   Number of buffers Linux made available and the M7 did not take.
 */
static uint16_t ring_pending(unsigned q) {
  uint16_t n = (uint16_t)(*vring[q].avail_idx - used_idx[q]);

  __DMB();
  if (n > NUM) {
    /* Not a ring state Linux can produce: forget what is there.*/
    used_idx[q] = *vring[q].avail_idx;
    *vring[q].used_idx = used_idx[q];
    n = 0U;
  }
  return n;
}

static void rpmsg_send(uint32_t dst, const uint8_t *data, uint32_t n) {
  volatile vring_desc_t *d;
  volatile rpmsg_hdr_t *h;
  uint16_t head = vring[0].avail_ring[used_idx[0] % NUM];

  /* Called with a buffer pending; checked by the caller.*/
  d = &vring[0].desc[head % NUM];
  if ((head >= NUM) || !buffer_ok(d, MX8MP_RPMSG_HDR_SIZE + n)) {
    ring_return(0U, head, 0U);
    return;
  }
  h = (volatile rpmsg_hdr_t *)(uint32_t)d->addr;
  memcpy((void *)((uint32_t)d->addr + MX8MP_RPMSG_HDR_SIZE), data, n);
  h->src      = MX8MP_RPMSG_ENDPOINT;
  h->dst      = dst;
  h->reserved = 0U;
  h->len      = (uint16_t)n;
  h->flags    = 0U;
  ring_return(0U, head, MX8MP_RPMSG_HDR_SIZE + n);
  if (dst != MX8MP_RPMSG_NS_ADDR) {
    stats.tx_msgs++;
    stats.tx_bytes += n;
  }
  kick_pending |= 1U;
}

static void announce(void) {
  rpmsg_ns_msg_t ns;

  if (ring_pending(0U) == 0U) {
    return;
  }
  memset(&ns, 0, sizeof ns);
  strncpy(ns.name, MX8MP_RPMSG_CHANNEL_NAME, sizeof ns.name - 1U);
  ns.addr  = MX8MP_RPMSG_ENDPOINT;
  ns.flags = 0U;                /* RPMSG_NS_CREATE */
  rpmsg_send(MX8MP_RPMSG_NS_ADDR, (const uint8_t *)&ns, sizeof ns);
  ns_pending = false;
}

/**
 * @brief   Takes one message Linux sent into the serial input queue.
 * @return  false if the input queue has no room for it yet.
 */
static bool rx_message(volatile vring_desc_t *d) {
  volatile rpmsg_hdr_t *h = (volatile rpmsg_hdr_t *)(uint32_t)d->addr;
  const volatile uint8_t *p = (const volatile uint8_t *)((uint32_t)d->addr +
                                                         MX8MP_RPMSG_HDR_SIZE);
  uint32_t n = h->len;
  uint32_t src = h->src;
  bool hello;

  if (h->dst != MX8MP_RPMSG_ENDPOINT) {
    return true;
  }
  if (n > d->len - MX8MP_RPMSG_HDR_SIZE) {
    n = d->len - MX8MP_RPMSG_HDR_SIZE;
  }
  if (n > MX8MP_RPMSG_MAX_PAYLOAD) {
    n = MX8MP_RPMSG_MAX_PAYLOAD;
  }

  /* imx_rpmsg_tty says "hello world!" when it probes: that gives us its
     address, and it is not serial data.*/
  hello = (n >= 12U) && (n <= 13U) && (memcmp((const void *)p, "hello world!", 12U) == 0);
  if (!peer_valid() || hello) {
    peer_set(src);
    return true;
  }
  if (src != PEER->addr) {
    return true;
  }

  osalSysLock();
  if (n > qSizeX(&rpmsg_sdp->iqueue)) {
    /* Would never fit: keep what the queue can hold instead of stalling.*/
    n = qSizeX(&rpmsg_sdp->iqueue);
  }
  if (iqGetEmptyI(&rpmsg_sdp->iqueue) < n) {
    osalSysUnlock();
    stats.rx_queue_full++;
    return false;
  }
  for (uint32_t i = 0U; i < n; i++) {
    sdIncomingDataI(rpmsg_sdp, p[i]);
  }
  /* A reader woken above may outrank this thread.*/
  osalOsRescheduleS();
  osalSysUnlock();
  stats.rx_msgs++;
  stats.rx_bytes += n;
  return true;
}

static void process_rx(void) {
  uint16_t pending = ring_pending(1U);

  while (pending > 0U) {
    uint16_t head = vring[1].avail_ring[used_idx[1] % NUM];
    volatile vring_desc_t *d = &vring[1].desc[head % NUM];

    if ((head < NUM) && buffer_ok(d, MX8MP_RPMSG_HDR_SIZE) &&
        !rx_message(d)) {
      /* Input queue full: leave the buffer to Linux's flow control and
         try again later.*/
      break;
    }
    ring_return(1U, head, 0U);
    kick_pending |= 2U;
    pending--;
  }
}

/**
 * @brief   Takes up to one message of bytes from the serial output queue.
 */
static uint32_t tx_take(void) {
  uint32_t n = 0U;

  osalSysLock();
  while (n < sizeof tx_buf) {
    msg_t b = oqGetI(&rpmsg_sdp->oqueue);
    if (b < MSG_OK) {
      break;
    }
    tx_buf[n++] = (uint8_t)b;
  }
  if ((n > 0U) && oqIsEmptyI(&rpmsg_sdp->oqueue)) {
    chnAddFlagsI(rpmsg_sdp, CHN_OUTPUT_EMPTY | CHN_TRANSMISSION_END);
  }
  /* oqGetI() may have woken a writer that outranks this thread.*/
  osalOsRescheduleS();
  osalSysUnlock();
  return n;
}

static void process_tx(void) {

  if (!peer_valid()) {
    /* Nobody to send to yet: drop.*/
    while (tx_take() > 0U) {
    }
    return;
  }
  while (ring_pending(0U) > 0U) {
    uint32_t n = tx_take();

    if (n == 0U) {
      break;
    }
    rpmsg_send(PEER->addr, tx_buf, n);
  }
  if (ring_pending(0U) == 0U) {
    bool more;

    osalSysLock();
    more = !oqIsEmptyI(&rpmsg_sdp->oqueue);
    osalSysUnlock();
    if (more) {
      stats.tx_ring_full++;
    }
  }
}

static void poll(void) {
  uint8_t status;

  /* Linux's doorbell: reading RR clears RF and lets its mailbox send again.*/
  if ((MU_SR & MU_SR_RF(MU_CHANNEL)) != 0U) {
    (void)MU_RR(MU_CHANNEL);
    stats.mu_rx++;
  }

  if (rpmsg_sdp->state != SD_READY) {
    return;
  }

  status = RSC_TABLE->status;
  __DMB();
  if ((status & VIRTIO_STATUS_DRIVER_OK) == 0U) {
    if (ready) {
      /* Linux reset the device (or rebooted): forget everything.*/
      ready = false;
      PEER->magic = 0U;
      kick_pending = 0U;
    }
    while (tx_take() > 0U) {
    }
    return;
  }

  if (!ready) {
    /* Continue from where the rings are: after an M7 restart the used
       indexes say what was already taken, after a Linux (re)start the
       rings are empty.*/
    used_idx[0] = *vring[0].used_idx;
    used_idx[1] = *vring[1].used_idx;
    ns_pending = !peer_valid();
    ready = true;
  }

  if (ns_pending) {
    announce();
  }
  process_rx();
  process_tx();

  if ((kick_pending != 0U) && ((MU_SR & MU_SR_TE(MU_CHANNEL)) != 0U)) {
    uint32_t vqid = ((kick_pending & 1U) != 0U) ? 0U : 1U;

    kick_pending &= (uint8_t)~(1U << vqid);
    __DSB();
    MU_TR(MU_CHANNEL) = vqid << 16;
    stats.kicks++;
  }
}

static THD_FUNCTION(rpmsg_thread_fn, arg) {

  (void)arg;
  chRegSetThreadName("rpmsg");
  while (true) {
    chEvtWaitAnyTimeout(ALL_EVENTS, TIME_US2I(MX8MP_RPMSG_POLL_US));
    ALIVE++;
    poll();
  }
}

/*===========================================================================*/
/* Driver exported functions.                                                */
/*===========================================================================*/

/**
 * @brief   Prepares the shared memory: the resource table Linux reads when
 *          it attaches.
 * @details A table that is already there (M7 restart while Linux runs) is
 *          left alone, Linux's vdev status in it is still valid.
 */
void mx8mp_rpmsg_init(void) {

  vring_setup(&vring[0], MX8MP_RPMSG_VRING0_BASE);
  vring_setup(&vring[1], MX8MP_RPMSG_VRING1_BASE);
  if (!table_is_valid()) {
    table_write();
  }
}

/**
 * @brief   Starts the polling thread (once).
 * @note    Called with the system locked, from @p sd_lld_start().
 */
void mx8mp_rpmsg_start(SerialDriver *sdp) {

  rpmsg_sdp = sdp;
  /* The M7 domain's request for the Messaging Unit clock gate.*/
  MX8MP_CCM_CCGR_SET(MX8MP_CCGR_MU) = MX8MP_CCGR_DOMAIN1;

  if (rpmsg_thread == NULL) {
    thread_descriptor_t td = {
      "rpmsg", THD_WORKING_AREA_BASE(rpmsg_wa), THD_WORKING_AREA_END(rpmsg_wa),
      MX8MP_RPMSG_THREAD_PRIORITY, rpmsg_thread_fn, NULL
    };
#if CH_DBG_FILL_THREADS == TRUE
    /* chThdCreateI() does not fill the stack (only chThdCreate() does): fill
       it here, or stack checkers that count the fill pattern (ArduPilot's
       stack_free(), @SYS/threads.txt) report 0 bytes free.*/
    for (size_t i = 0U; i < sizeof (rpmsg_wa); i++) {
      ((uint8_t *)rpmsg_wa)[i] = CH_DBG_STACK_FILL_VALUE;
    }
#endif
    rpmsg_thread = chThdCreateI(&td);
    /* The new thread may outrank the caller: reschedule before sdStart()
       unlocks, or chSysUnlock() halts with the kernel checks enabled.*/
    osalOsRescheduleS();
  }
}

/**
 * @brief   Stops serving the link; the thread idles.
 */
void mx8mp_rpmsg_stop(SerialDriver *sdp) {

  (void)sdp;
  ready = false;
}

/**
 * @brief   Copies the link statistics.
 * @note    Not atomic across fields; the counters are informational.
 */
void mx8mp_rpmsg_get_stats(mx8mp_rpmsg_stats_t *sp) {

  *sp = stats;
}

/**
 * @brief   Output queue notification: wakes the thread.
 * @details Called by the queue code inside the writer's locked section. The
 *          RPMsg thread usually outranks the writer: from a thread, switch to
 *          it now (also required by the kernel checks: chSysUnlock() halts
 *          if a higher-priority thread is left ready). From an ISR the IRQ
 *          epilogue reschedules.
 * @iclass
 */
void mx8mp_rpmsg_notify(void) {

  if (rpmsg_thread != NULL) {
    chEvtSignalI(rpmsg_thread, 1U);
    if (!port_is_isr_context()) {
      osalOsRescheduleS();
    }
  }
}

#endif /* MX8MP_SERIAL_USE_RPMSG1 */

#endif /* HAL_USE_SERIAL == TRUE */

/** @} */
