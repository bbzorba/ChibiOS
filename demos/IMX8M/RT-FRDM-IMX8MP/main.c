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

/*
 * Bring-up test for the i.MX 8M Plus Cortex-M7 port, on UART4 (J19 port 2,
 * 115200 8N1):
 *  - banner, clocks and WDOG3 reset cause
 *  - a high-priority thread feeds WDOG3 every 100 ms (armed for 2 s)
 *  - 't' measures the core clock against the system timer (GPT1 at 1 MHz)
 *    with the DWT cycle counter: both assumptions are checked at once
 *  - 'l' measures how late thread sleeps wake up (GPT1 alarm + interrupt latency)
 *  - 'r' runs the ChibiOS RT test suite, 'o' the OS library one
 *  - 'h' help, any other key is echoed
 */

#include "ch.h"
#include "hal.h"
#include "chprintf.h"
#include "rt_test_root.h"
#include "oslib_test_root.h"

static BaseSequentialStream *const con = (BaseSequentialStream *)&SD4;

static THD_WORKING_AREA(waWdog, 256);
static THD_FUNCTION(thdWdog, arg) {

  (void)arg;
  chRegSetThreadName("wdog3");
  while (true) {
    board_wdog3_pat();
    chThdSleepMilliseconds(100);
  }
}

static THD_WORKING_AREA(waAlive, 512);
static THD_FUNCTION(thdAlive, arg) {
  unsigned n = 0U;

  (void)arg;
  chRegSetThreadName("alive");
  while (true) {
    chThdSleepSeconds(10);
    chprintf(con, "[%u s] alive\r\n", ++n * 10U);
  }
}

static void clock_check(void) {
  uint32_t c0, c1;
  systime_t t0, t1;

  CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
  DWT->LAR = 0xC5ACCE55U;
  DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;

  chThdSleepMilliseconds(1);
  chSysLock();
  t0 = chVTGetSystemTimeX();
  c0 = DWT->CYCCNT;
  chSysUnlock();
  chThdSleepMilliseconds(1000);
  chSysLock();
  t1 = chVTGetSystemTimeX();
  c1 = DWT->CYCCNT;
  chSysUnlock();

  chprintf(con, "1000 ms sleep: %u system ticks (expected ~1000000), "
                "%u core cycles -> core %u MHz (expected %u)\r\n",
           (unsigned)chTimeDiffX(t0, t1), (unsigned)(c1 - c0),
           (unsigned)((c1 - c0) / (uint32_t)chTimeDiffX(t0, t1)),
           (unsigned)(MX8MP_CORE_CK / 1000000U));
}

static void sleep_latency(void) {
  static const sysinterval_t req[] = {1, 2, 3, 5, 10, 100, 1000, 10000};
  unsigned i, n;

  chThdSleepMilliseconds(20);   /* let the console drain */
  for (i = 0U; i < sizeof(req) / sizeof(req[0]); i++) {
    int32_t lo = 0x7fffffff, hi = -0x7fffffff;
    for (n = 0U; n < 50U; n++) {
      systime_t t0 = chVTGetSystemTimeX();
      chThdSleep(req[i]);
      int32_t late = (int32_t)chTimeDiffX(t0, chVTGetSystemTimeX()) - (int32_t)req[i];
      if (late < lo) lo = late;
      if (late > hi) hi = late;
    }
    chprintf(con, "sleep %5u us: wake-up late by %d..%d us (50 runs)\r\n",
             (unsigned)req[i], (int)lo, (int)hi);
    chThdSleepMilliseconds(20);
  }
}

static void help(void) {

  chprintf(con, "keys: t clock check, l sleep latency, r RT test suite, o OSLIB test suite, "
                "h help\r\n");
}

int main(void) {
  uint16_t wrsr = board_wdog3_reset_cause();

  halInit();
  chSysInit();

  /* WDOG3 may be running already (started by the bootloader).*/
  board_wdog3_start(2000);
  chThdCreateStatic(waWdog, sizeof(waWdog), HIGHPRIO, thdWdog, NULL);

  sdStart(&SD4, NULL);
  chprintf(con, "\r\n\r\n=== ChibiOS/RT %s on %s ===\r\n",
           CH_KERNEL_VERSION, BOARD_NAME);
  chprintf(con, "platform %s, core %u MHz, system timer GPT1 %u Hz, "
                "VTOR 0x%08x\r\n",
           PLATFORM_NAME, (unsigned)(MX8MP_CORE_CK / 1000000U),
           (unsigned)CH_CFG_ST_FREQUENCY, (unsigned)SCB->VTOR);
  chprintf(con, "WDOG3 WRSR 0x%04x%s\r\n", wrsr,
           (wrsr & 0x2U) ? " (last M7 reset: WDOG3 timeout)" : "");
  help();

  chThdCreateStatic(waAlive, sizeof(waAlive), NORMALPRIO, thdAlive, NULL);

  while (true) {
    msg_t c = sdGet(&SD4);

    switch (c) {
    case 't':
      clock_check();
      break;
    case 'l':
      sleep_latency();
      break;
    case 'r':
      test_execute(con, &rt_test_suite);
      break;
    case 'o':
      test_execute(con, &oslib_test_suite);
      break;
    case 'h':
      help();
      break;
    default:
      streamPut(con, (uint8_t)c);
      break;
    }
  }
}
