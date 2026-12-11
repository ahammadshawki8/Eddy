/* eddyctl: command-line client for the guardian, for tests and the console.
 *
 *   eddyctl cmd '{"c":"start","ch":"A"}'    send one command, print the reply
 *   eddyctl watch [seconds] [since]          print telemetry and events as they arrive
 *   eddyctl open <name>                      try name_open (security-policy demo) */
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <sys/dispatch.h>
#include <sys/neutrino.h>

#include "ipc.h"

int main(int argc, char **argv) {
    if (argc < 2) {
        fprintf(stderr, "usage: eddyctl cmd <json> | watch [s] | open <name>\n");
        return 2;
    }
    if (!strcmp(argv[1], "open") && argc > 2) {
        int coid = name_open(argv[2], 0);
        if (coid == -1) { printf("name_open(%s): %s\n", argv[2], strerror(errno)); return 1; }
        printf("name_open(%s): connected\n", argv[2]);
        name_close(coid);
        return 0;
    }
    int coid = name_open(EDDY_NAME_GUARDIAN, 0);
    if (coid == -1) { fprintf(stderr, "guardian not found: %s\n", strerror(errno)); return 1; }
    if (!strcmp(argv[1], "cmd") && argc > 2) {
        static msg_guard_cmd_t m;
        static rep_guard_cmd_t r;
        m.type = MSG_GUARD_CMD;
        snprintf(m.line, sizeof m.line, "%s", argv[2]);
        if (MsgSend(coid, &m, sizeof m, &r, sizeof r) == -1) { perror("MsgSend"); return 1; }
        printf("rc=%d %s\n", r.rc, r.reply);
        return r.rc ? 1 : 0;
    }
    if (!strcmp(argv[1], "watch")) {
        int secs = argc > 2 ? atoi(argv[2]) : 10;
        static msg_guard_poll_t m;
        static rep_guard_poll_t r;
        m.type = MSG_GUARD_POLL;
        m.since = argc > 3 ? strtoull(argv[3], NULL, 10) : 0; /* a stale client's sequence */
        uint64_t end = now_ms() + (uint64_t)secs * 1000u;
        while (now_ms() < end) {
            if (MsgSend(coid, &m, sizeof m, &r, sizeof r) == -1) { perror("MsgSend"); return 1; }
            if (r.nbytes) { fwrite(r.text, 1, r.nbytes, stdout); fflush(stdout); m.since = r.last; }
            struct timespec ts = {0, 200000000};
            nanosleep(&ts, NULL);
        }
        return 0;
    }
    fprintf(stderr, "unknown command\n");
    return 2;
}
