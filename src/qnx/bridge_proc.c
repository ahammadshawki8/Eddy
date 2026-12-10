/* bridge: the dashboard link (SCHED_SPORADIC, low priority). Listens on TCP
 * 7070 (Ethernet on the Pi), streams telemetry/events/IG lines from the
 * guardian, and forwards dashboard commands to the guardian, never to a doser.
 * A dashboard disconnect changes nothing: no command is synthesised.
 *
 *   bridge [-p port] */
#include <arpa/inet.h>
#include <errno.h>
#include <netinet/in.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>
#include <sys/dispatch.h>
#include <sys/neutrino.h>

#include "ipc.h"

static int gcoid = -1;
static pthread_mutex_t g_lk = PTHREAD_MUTEX_INITIALIZER; /* one MsgSend at a time per connection */
static pthread_mutex_t w_lk = PTHREAD_MUTEX_INITIALIZER;

static int guardian_send(const void *s, size_t sn, void *r, size_t rn) {
    pthread_mutex_lock(&g_lk);
    if (gcoid == -1) gcoid = name_open(EDDY_NAME_GUARDIAN, 0);
    int rc = gcoid == -1 ? -1 : MsgSend(gcoid, s, sn, r, rn);
    if (rc == -1 && gcoid != -1) { name_close(gcoid); gcoid = -1; }
    pthread_mutex_unlock(&g_lk);
    return rc;
}

static int write_all(int fd, const char *p, size_t n) {
    pthread_mutex_lock(&w_lk);
    while (n) {
        ssize_t w = send(fd, p, n, 0);
        if (w <= 0) { pthread_mutex_unlock(&w_lk); return -1; }
        p += w;
        n -= (size_t)w;
    }
    pthread_mutex_unlock(&w_lk);
    return 0;
}

typedef struct { int fd; volatile int alive; } client_t;

static void *reader(void *arg) {
    client_t *c = arg;
    char buf[GUARD_LINE_MAX];
    size_t len = 0;
    static msg_guard_cmd_t m;
    static rep_guard_cmd_t rep;
    for (;;) {
        ssize_t n = recv(c->fd, buf + len, sizeof buf - 1 - len, 0);
        if (n <= 0) break;
        len += (size_t)n;
        buf[len] = 0;
        char *nl;
        while ((nl = memchr(buf, '\n', len)) != NULL) {
            *nl = 0;
            m.type = MSG_GUARD_CMD;
            snprintf(m.line, sizeof m.line, "%s", buf);
            if (m.line[0]) {
                if (guardian_send(&m, sizeof m, &rep, sizeof rep) == -1)
                    snprintf(rep.reply, sizeof rep.reply, "{\"t\":\"err\",\"detail\":\"guardian not answering\"}");
                if (rep.reply[0]) {
                    size_t rl = strnlen(rep.reply, sizeof rep.reply - 1);
                    rep.reply[rl] = '\n';
                    write_all(c->fd, rep.reply, rl + 1);
                }
            }
            size_t used = (size_t)(nl - buf) + 1;
            memmove(buf, nl + 1, len - used);
            len -= used;
        }
        if (len >= sizeof buf - 1) len = 0; /* an over-long line is dropped, never executed */
    }
    c->alive = 0;
    return NULL;
}

int main(int argc, char **argv) {
    int port = EDDY_BRIDGE_PORT;
    for (int i = 1; i < argc; i++)
        if (!strcmp(argv[i], "-p") && i + 1 < argc) port = atoi(argv[++i]);
    signal(SIGPIPE, SIG_IGN);
    set_sporadic(10);

    int ls = socket(AF_INET, SOCK_STREAM, 0);
    int one = 1;
    setsockopt(ls, SOL_SOCKET, SO_REUSEADDR, &one, sizeof one);
    struct sockaddr_in a;
    memset(&a, 0, sizeof a);
    a.sin_family = AF_INET;
    a.sin_port = htons((uint16_t)port);
    a.sin_addr.s_addr = htonl(INADDR_ANY);
    if (bind(ls, (struct sockaddr *)&a, sizeof a) == -1 || listen(ls, 1) == -1) {
        log_line("bridge", "cannot listen on %d: %s", port, strerror(errno));
        return 1;
    }
    log_line("bridge", "listening on TCP %d", port);

    static rep_guard_poll_t rep;
    for (;;) {
        int fd = accept(ls, NULL, NULL);
        if (fd == -1) continue;
        log_line("bridge", "dashboard connected");
        client_t c = {fd, 1};
        pthread_t th;
        pthread_create(&th, NULL, reader, &c);
        msg_guard_poll_t poll = {MSG_GUARD_POLL, 0};
        while (c.alive) {
            if (guardian_send(&poll, sizeof poll, &rep, sizeof rep) > -1 && rep.nbytes) {
                if (write_all(fd, rep.text, rep.nbytes) == -1) break;
                poll.since = rep.last;
            }
            struct timespec ts = {0, 100000000};
            nanosleep(&ts, NULL);
        }
        shutdown(fd, SHUT_RDWR);
        pthread_join(th, NULL);
        close(fd);
        log_line("bridge", "dashboard disconnected (dosing unchanged)");
    }
}
