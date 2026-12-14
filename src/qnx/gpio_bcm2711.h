/* Direct BCM2711 (Raspberry Pi 4) GPIO register access on QNX 8.
 * Needs I/O privity (ThreadCtl _NTO_TCTL_IO) and the PROCMGR_AID_IO and
 * PROCMGR_AID_MEM_PHYS abilities (run as root, or grant them via secpol). */
#ifndef EDDY_GPIO_BCM2711_H
#define EDDY_GPIO_BCM2711_H

#include <stdint.h>

#define BCM2711_GPIO_BASE 0xFE200000ull /* ARM physical address, low-peripheral mode */
#define BCM2711_GPIO_LEN 0x1000

enum { GPIO_PULL_NONE = 0, GPIO_PULL_UP = 1, GPIO_PULL_DOWN = 2 };

int gpio_open(void);                 /* 0 on success; maps the registers once */
void gpio_mode(int pin, int out);    /* out = 1 output, 0 input */
void gpio_pull(int pin, int up_down);
void gpio_set(int pin);
void gpio_clr(int pin);
int gpio_get(int pin);
int gpio_func(int pin);               /* 0 input, 1 output, else an alternate function */
int gpio_pull_get(int pin);           /* current GPIO_PULL_* setting */

/* Clock one HX710B frame: waits up to timeout_ms for DATA low (ready), then sends
 * `pulses` clock pulses (25 = differential input at 10 Hz). Each high phase runs
 * with interrupts disabled and is timed with ClockCycles(). Returns 0 on success,
 * -1 if the chip never became ready. *max_high_ns = longest high phase seen. */
int hx_read_frame(int clk, int data, int pulses, int timeout_ms, uint32_t *raw, uint32_t *max_high_ns);

/* Same timing loop with no hardware access, for checking scheduling on any target. */
int hx_read_frame_dry(int pulses, uint32_t *max_high_ns);

#endif
