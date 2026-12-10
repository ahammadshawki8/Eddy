/* eddy_super: starts the Eddy processes and restarts any that dies (the job the
 * QNX High Availability Manager would do; HAM is not part of the free licence).
 * Each child is spawned by this process, so its death is reported to us by the
 * process manager the moment it happens (SIGCHLD + waitpid). A child that dies
 * more than 5 times in 60 s is left down and reported: the guardian has already
 * paused the affected channel, so giving up can never cause dosing.
 *
 *   eddy_super [-sim] [-trials] [-d dir] [-j journal] */
#include <errno.h>
#include <signal.h>
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <sys/wait.h>

#include "ipc.h"

#define MAXC 8
#define MAX_RESTARTS 5
#define WINDOW_MS 60000u

extern char **environ;

typedef struct {
    const char *name;
    char *argv[6];
    pid_t pid;
    uint64_t deaths[MAX_RESTARTS];
    int ndeaths, head;
    int given_up;
} child_t;

static child_t kids[MAXC];
static int nkids;
static char dir[256] = ".";

static void add(const char *name, const char *a1, const char *a2, const char *a3, const char *a4) {
    child_t *c = &kids[nkids++];
    char *path = malloc(strlen(dir) + strlen(name) + 2);
    sprintf(path, "%s/%s", dir, name);
    c->name = name;
    c->argv[0] = path;
    const char *in[4] = {a1, a2, a3, a4};
    int n = 1;
    for (int i = 0; i < 4; i++) if (in[i]) c->argv[n++] = (char *)in[i]; /* skip unset options */
    c->argv[n] = NULL;
}

static void start(child_t *c) {
    pid_t pid;
    int rc = posix_spawn(&pid, c->argv[0], NULL, NULL, c->argv, environ);
    if (rc != 0) { log_line("eddy_super", "cannot start %s: %s", c->name, strerror(rc)); c->pid = 0; return; }
    c->pid = pid;
    log_line("eddy_super", "started %s %s (pid %d)", c->name, c->argv[1] ? c->argv[1] : "", (int)pid);
}

static void on_death(child_t *c, int status) {
    uint64_t now = now_ms();
    log_line("eddy_super", "%s (pid %d) died (%s %d)", c->name, (int)c->pid,
             WIFSIGNALED(status) ? "signal" : "exit", WIFSIGNALED(status) ? WTERMSIG(status) : WEXITSTATUS(status));
    c->pid = 0;
    int recent = 0;
    for (int i = 0; i < c->ndeaths; i++) if (now - c->deaths[i] < WINDOW_MS) recent++;
    if (recent >= MAX_RESTARTS) {
        c->given_up = 1;
        log_line("eddy_super", "%s died %d times in 60 s: left down (its channel stays paused)", c->name, recent + 1);
        return;
    }
    c->deaths[c->head] = now; /* ring of the last MAX_RESTARTS death times */
    c->head = (c->head + 1) % MAX_RESTARTS;
    if (c->ndeaths < MAX_RESTARTS) c->ndeaths++;
    struct timespec ts = {0, 200000000}; /* 200 ms: let the old name and paths disappear */
    nanosleep(&ts, NULL);
    start(c);
}

int main(int argc, char **argv) {
    int sim = 0, trials = 0;
    const char *journal = EDDY_JOURNAL_PATH;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "-sim")) sim = 1;
        else if (!strcmp(argv[i], "-trials")) trials = 1;
        else if (!strcmp(argv[i], "-d") && i + 1 < argc) snprintf(dir, sizeof dir, "%s", argv[++i]);
        else if (!strcmp(argv[i], "-j") && i + 1 < argc) journal = argv[++i];
    }
    const char *s = sim ? "-sim" : NULL;
    if (sim) add("simrig", NULL, NULL, NULL, NULL);
    add("press_rm", s, NULL, NULL, NULL);
    add("doser", "-c", "A", s, NULL);
    add("doser", "-c", "B", s, NULL);
    add("guardian", "-j", journal, s, trials ? "-trials" : NULL);
    add("bridge", NULL, NULL, NULL, NULL);
    if (!sim) add("clamp", NULL, NULL, NULL, NULL); /* tube clamps exist only on the real rig */
    for (int i = 0; i < nkids; i++) {
        start(&kids[i]);
        struct timespec ts = {0, 300000000};
        nanosleep(&ts, NULL);
    }
    log_line("eddy_super", "supervising %d processes", nkids);
    for (;;) {
        int status;
        pid_t pid = waitpid(-1, &status, 0);
        if (pid == -1) {
            if (errno == ECHILD) { struct timespec ts = {1, 0}; nanosleep(&ts, NULL); }
            continue;
        }
        for (int i = 0; i < nkids; i++)
            if (kids[i].pid == pid && !kids[i].given_up) on_death(&kids[i], status);
    }
}
