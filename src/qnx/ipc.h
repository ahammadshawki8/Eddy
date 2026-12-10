/* Messages between the Eddy QNX processes (native QNX message passing).
 *
 *   bridge  --GUARD_CMD/GUARD_POLL-->  guardian  --DOSER_STEPS-->  doser A, doser B
 *                                         |                           |  (sim)
 *                                         +-- read /dev/eddy/pressN   v
 *                                         |   (press_rm)          simrig
 *                                         +--SIM_CTRL (sim only)----^
 *
 * Only the guardian talks to the dosers; the bridge only talks to the guardian
 * (enforced by the security policy, qnx/secpol/eddy.secpol). Message types start
 * above the system _IO_ range so a name_attach channel can tell them apart. */
#ifndef EDDY_IPC_H
#define EDDY_IPC_H

#include <stdint.h>

#include "../core/eddy_types.h"

#define EDDY_NAME_GUARDIAN "eddy_guardian"
#define EDDY_NAME_DOSER_A "eddy_doserA"
#define EDDY_NAME_DOSER_B "eddy_doserB"
#define EDDY_NAME_SIMRIG "eddy_simrig"
#define EDDY_NAME_CLAMP "eddy_clamp"   /* gear-motor tube clamps on the rig */
#define EDDY_PRESS_PATH "/dev/eddy/press" /* + "0" or "1" */
#define EDDY_JOURNAL_PATH "/data/eddy.journal"
#define EDDY_BRIDGE_PORT 7070

enum {
    MSG_DOSER_STEPS = 0x4100, /* guardian -> doser */
    MSG_SIM_STEP,             /* doser -> simrig */
    MSG_SIM_READ,             /* press_rm -> simrig */
    MSG_SIM_CTRL,             /* guardian -> simrig */
    MSG_GUARD_CMD,            /* bridge -> guardian */
    MSG_GUARD_POLL            /* bridge -> guardian */
};

enum { SIM_OCCLUDE = 1, SIM_SENSOR = 2 };

typedef struct {
    uint16_t type;
    int16_t steps; /* signed: negative = back-off */
    double spm;    /* steps per mL of this syringe */
} msg_doser_steps_t;

typedef struct {
    int32_t ok;
    int64_t total_steps;
} rep_doser_t;

typedef struct {
    uint16_t type;
    int16_t ch;
    int32_t steps;
    double spm;
} msg_sim_step_t;

typedef struct {
    uint16_t type;
    int16_t ch;
} msg_sim_read_t;

typedef struct {
    uint16_t type;
    int16_t what; /* SIM_OCCLUDE or SIM_SENSOR */
    int16_t ch;
    int16_t on;
} msg_sim_ctrl_t;

#define GUARD_LINE_MAX 512
#define GUARD_POLL_MAX 16384

typedef struct {
    uint16_t type;
    char line[GUARD_LINE_MAX]; /* one JSON command line (src/core/proto.h) */
} msg_guard_cmd_t;

typedef struct {
    int32_t rc;
    char reply[GUARD_LINE_MAX * 2]; /* zero or more JSON lines, '\n' separated */
} rep_guard_cmd_t;

typedef struct {
    uint16_t type;
    uint32_t since; /* return lines with sequence > since */
} msg_guard_poll_t;

typedef struct {
    uint32_t last;  /* sequence of the last line returned */
    uint32_t nbytes;
    char text[GUARD_POLL_MAX];
} rep_guard_poll_t;

/* qnx_common.c */
uint64_t now_ms(void);
int set_fifo(int prio);     /* SCHED_FIFO at prio for the calling thread; 0 on success */
int set_sporadic(int prio); /* SCHED_SPORADIC (low-priority background work); falls back to SCHED_RR */
void log_line(const char *who, const char *fmt, ...);

#endif
