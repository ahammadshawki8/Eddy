/* eddy_ham: registers the Eddy processes with the QNX High Availability Manager.
 * HAM starts each process, watches it, and restarts it the moment it dies
 * (CONDDEATH -> restart action, rearmed after every restart). eddy_ham itself
 * exits once everything is registered; HAM (and HAM's own guardian) keep
 * watching. Start `ham` first. Without HAM, use eddy_super instead.
 *
 *   eddy_ham [-sim] [-trials] [-d dir] [-j journal] */
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <ha/ham.h>

#include "ipc.h"

static int watch(const char *ename, const char *line) {
    ham_entity_t *e = ham_attach(ename, 0, -1, line, 0); /* pid -1: HAM starts it */
    if (!e) { log_line("eddy_ham", "ham_attach %s failed: %s", ename, strerror(errno)); return -1; }
    ham_condition_t *c = ham_condition(e, CONDDEATH, "death", HREARMAFTERRESTART);
    if (!c) { log_line("eddy_ham", "ham_condition %s failed: %s", ename, strerror(errno)); return -1; }
    ham_action_t *a = ham_action_restart(c, "restart", line, HREARMAFTERRESTART);
    if (!a) { log_line("eddy_ham", "ham_action_restart %s failed: %s", ename, strerror(errno)); return -1; }
    ham_action_handle_free(a);
    ham_condition_handle_free(c);
    ham_entity_handle_free(e);
    log_line("eddy_ham", "HAM watches %s: %s", ename, line);
    struct timespec ts = {0, 300000000}; /* let each process attach its name before the next starts */
    nanosleep(&ts, NULL);
    return 0;
}

int main(int argc, char **argv) {
    int sim = 0, trials = 0;
    const char *dir = ".", *journal = EDDY_JOURNAL_PATH;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "-sim")) sim = 1;
        else if (!strcmp(argv[i], "-trials")) trials = 1;
        else if (!strcmp(argv[i], "-d") && i + 1 < argc) dir = argv[++i];
        else if (!strcmp(argv[i], "-j") && i + 1 < argc) journal = argv[++i];
    }
    if (ham_connect(0) == -1) {
        log_line("eddy_ham", "cannot reach HAM (start `ham` first): %s", strerror(errno));
        return 1;
    }
    const char *s = sim ? " -sim" : "";
    char line[256];
    int rc = 0;
    if (sim) { snprintf(line, sizeof line, "%s/simrig", dir); rc |= watch("eddy_simrig", line); }
    snprintf(line, sizeof line, "%s/press_rm%s", dir, s);
    rc |= watch("eddy_press_rm", line);
    snprintf(line, sizeof line, "%s/doser -c A%s", dir, s);
    rc |= watch("eddy_doserA", line);
    snprintf(line, sizeof line, "%s/doser -c B%s", dir, s);
    rc |= watch("eddy_doserB", line);
    snprintf(line, sizeof line, "%s/guardian -j %s%s%s", dir, journal, s, trials ? " -trials" : "");
    rc |= watch("eddy_guardian", line);
    snprintf(line, sizeof line, "%s/bridge", dir);
    rc |= watch("eddy_bridge", line);
    if (!sim) { snprintf(line, sizeof line, "%s/clamp", dir); rc |= watch("eddy_clamp", line); }
    ham_disconnect(0);
    return rc ? 1 : 0;
}
