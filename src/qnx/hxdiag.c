/* hxdiag: is anything driving the HX710B data line? Run as root on the Pi.
 *
 * Holds the clock pin low (the chip stays awake), then samples the data pin for
 * one second with the Pi's internal pull-down and again with the pull-up:
 *   - floating wire     : the reading follows the pull (all low, then all high)
 *   - chip driving high : high under both pulls (never ready: no power or clock high)
 *   - chip working      : goes low (ready) within ~100 ms and stays low under both pulls
 *
 *   hxdiag [-c clk] [-d data]      default clk 23, data 24 (channel A)
 *   hxdiag -scan                    find header GPIOs (inputs only) that something drives
 *   hxdiag -hold                    data pull DOWN 15 s, then UP 15 s, to check with a meter */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "gpio_bcm2711.h"

static void sleep_ms(long ms) {
    struct timespec ts = {ms / 1000, (ms % 1000) * 1000000L};
    nanosleep(&ts, NULL);
}

static int sample(int data, const char *label) {
    int lows = 0;
    for (int i = 0; i < 1000; i++) {
        if (!gpio_get(data)) lows++;
        sleep_ms(1);
    }
    printf("%-10s data low in %4d of 1000 samples\n", label, lows);
    return lows;
}

/* Header GPIOs 2..27 that are inputs: report any whose level ignores the pull (driven). */
static void scan(int clk) {
    printf("scanning header GPIOs 2-27 (inputs only), clock GPIO %d held low\n", clk);
    for (int pin = 2; pin <= 27; pin++) {
        if (pin == clk || pin == 14 || pin == 15) continue; /* clock, serial console */
        if (gpio_func(pin) != 0) continue;                  /* not an input: leave it alone */
        int old = gpio_pull_get(pin);
        int lo = 0, hi = 0;
        gpio_pull(pin, GPIO_PULL_DOWN); sleep_ms(30);
        for (int i = 0; i < 50; i++) { hi += gpio_get(pin); sleep_ms(1); }
        gpio_pull(pin, GPIO_PULL_UP); sleep_ms(30);
        for (int i = 0; i < 50; i++) { lo += !gpio_get(pin); sleep_ms(1); }
        gpio_pull(pin, old);
        if (hi > 5 || lo > 5)
            printf("  GPIO %2d is DRIVEN: high under pull-down %d/50, low under pull-up %d/50\n", pin, hi, lo);
    }
    puts("scan done (only driven pins are listed)");
}

int main(int argc, char **argv) {
    int clk = 23, data = 24, do_scan = 0, do_hold = 0;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "-c") && i + 1 < argc) clk = atoi(argv[++i]);
        else if (!strcmp(argv[i], "-d") && i + 1 < argc) data = atoi(argv[++i]);
        else if (!strcmp(argv[i], "-scan")) do_scan = 1;
        else if (!strcmp(argv[i], "-hold")) do_hold = 1;
    }
    if (gpio_open() != 0) {
        fprintf(stderr, "gpio_open failed: run as root\n");
        return 1;
    }
    gpio_mode(clk, 1);
    gpio_clr(clk);
    sleep_ms(5);
    printf("clock GPIO %d set low, reads back %d (expect 0)\n", clk, gpio_get(clk));
    if (do_scan) { scan(clk); return 0; }
    if (do_hold) {
        gpio_mode(data, 0);
        gpio_pull(data, GPIO_PULL_DOWN);
        puts("data pull DOWN for 15 s"); fflush(stdout); sleep_ms(15000);
        gpio_pull(data, GPIO_PULL_UP);
        puts("data pull UP for 15 s"); fflush(stdout); sleep_ms(15000);
        puts("done"); return 0;
    }

    gpio_mode(data, 0);
    gpio_pull(data, GPIO_PULL_DOWN);
    sleep_ms(200);
    int down = sample(data, "pull-down");
    gpio_pull(data, GPIO_PULL_UP);
    sleep_ms(200);
    int up = sample(data, "pull-up");

    if (down > 950 && up < 50)
        puts("VERDICT: data line FLOATING - the OUT wire is not reaching GPIO, or the module has no output");
    else if (down < 50 && up < 50)
        puts("VERDICT: data held HIGH - module powered but never ready (clock wire not on the clock pin, or module fault)");
    else if (down > 950 && up > 950)
        puts("VERDICT: data held LOW - module ready; hxbench should read it (check the clock wire)");
    else
        puts("VERDICT: data toggling - module is alive and converting");
    return 0;
}
