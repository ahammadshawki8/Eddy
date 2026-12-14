#include "gpio_bcm2711.h"

#include <stdint.h>
#include <sys/mman.h>
#include <sys/neutrino.h>
#include <sys/syspage.h>
#include <time.h>

#define GPFSEL0 0x00
#define GPSET0 0x1C
#define GPCLR0 0x28
#define GPLEV0 0x34
#define GPIO_PUP_PDN_CNTRL_REG0 0xE4

static volatile uint32_t *regs;
static uint64_t cps; /* ClockCycles() per second */

static inline volatile uint32_t *reg(uint32_t off) { return regs + off / 4; }

int gpio_open(void) {
    if (regs) return 0;
    if (ThreadCtl(_NTO_TCTL_IO, 0) == -1) return -1;
    void *p = mmap_device_memory(NULL, BCM2711_GPIO_LEN, PROT_READ | PROT_WRITE | PROT_NOCACHE, 0,
                                 BCM2711_GPIO_BASE);
    if (p == MAP_FAILED) return -1;
    regs = (volatile uint32_t *)p;
    cps = SYSPAGE_ENTRY(qtime)->cycles_per_sec;
    return 0;
}

void gpio_mode(int pin, int out) {
    volatile uint32_t *r = reg(GPFSEL0 + 4u * (pin / 10));
    int shift = (pin % 10) * 3;
    *r = (*r & ~(7u << shift)) | ((out ? 1u : 0u) << shift);
}

void gpio_pull(int pin, int up_down) {
    volatile uint32_t *r = reg(GPIO_PUP_PDN_CNTRL_REG0 + 4u * (pin / 16));
    int shift = (pin % 16) * 2;
    *r = (*r & ~(3u << shift)) | ((uint32_t)up_down << shift);
}

void gpio_set(int pin) { *reg(GPSET0) = 1u << pin; }
void gpio_clr(int pin) { *reg(GPCLR0) = 1u << pin; }
int gpio_get(int pin) { return (*reg(GPLEV0) >> pin) & 1u; }
int gpio_func(int pin) { return (*reg(GPFSEL0 + 4u * (pin / 10)) >> ((pin % 10) * 3)) & 7u; }
int gpio_pull_get(int pin) { return (*reg(GPIO_PUP_PDN_CNTRL_REG0 + 4u * (pin / 16)) >> ((pin % 16) * 2)) & 3u; }

static inline uint64_t ns_since(uint64_t c0) {
    if (!cps) cps = SYSPAGE_ENTRY(qtime)->cycles_per_sec;
    return (ClockCycles() - c0) * 1000000000ull / cps;
}

static inline void spin_ns(uint64_t ns) {
    uint64_t c0 = ClockCycles();
    while (ns_since(c0) < ns) {
    }
}

int hx_read_frame(int clk, int data, int pulses, int timeout_ms, uint32_t *raw, uint32_t *max_high_ns) {
    struct timespec t0, t;
    clock_gettime(CLOCK_MONOTONIC, &t0);
    while (gpio_get(data)) { /* DATA goes low when a conversion is ready */
        clock_gettime(CLOCK_MONOTONIC, &t);
        long ms = (t.tv_sec - t0.tv_sec) * 1000 + (t.tv_nsec - t0.tv_nsec) / 1000000;
        if (ms > timeout_ms) return -1;
    }
    uint32_t v = 0, worst = 0;
    for (int i = 0; i < pulses; i++) {
        InterruptDisable();
        uint64_t c0 = ClockCycles();
        gpio_set(clk);
        spin_ns(1000);                  /* data is valid after the rising edge */
        int bit = gpio_get(data);
        gpio_clr(clk);
        uint64_t high = ns_since(c0);
        InterruptEnable();
        if (high > worst) worst = (uint32_t)high;
        if (i < 24) v = (v << 1) | (uint32_t)bit;
        spin_ns(1000);                  /* low phase; interrupts allowed here */
    }
    *raw = v & 0xFFFFFFu;
    *max_high_ns = worst;
    return 0;
}

int hx_read_frame_dry(int pulses, uint32_t *max_high_ns) {
    volatile int fake = 0;
    uint32_t worst = 0;
    for (int i = 0; i < pulses; i++) {
        InterruptDisable();
        uint64_t c0 = ClockCycles();
        fake = 1;
        spin_ns(1000);
        fake = 0;
        uint64_t high = ns_since(c0);
        InterruptEnable();
        if (high > worst) worst = (uint32_t)high;
        spin_ns(1000);
    }
    (void)fake;
    *max_high_ns = worst;
    return 0;
}
