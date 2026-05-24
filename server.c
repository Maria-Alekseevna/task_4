#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <sys/select.h>
#include <fcntl.h>
#include <signal.h>
#include <time.h>

#define MAX_CLIENTS 256
#define BUFFER_SIZE 4096
#define LINE_SIZE 128

typedef struct {
    int fd;
    char buffer[BUFFER_SIZE];
    int buf_used;
} client_t;

typedef struct {
    int fd;
    void *heap;
} memlog_t;

#define MEMLOG_MAX 10000
static memlog_t memlog[MEMLOG_MAX];
static int memlog_count = 0;

static client_t clients[MAX_CLIENTS];
static long long state = 0;
static FILE *logf = NULL;

void log_message(const char *msg)
{
    if (!logf)
        return;

    time_t now = time(NULL);
    fprintf(logf, "[%ld] %s\n", now, msg);
    fflush(logf);
}

void remove_client(int idx)
{
    if (idx < 0 || idx >= MAX_CLIENTS)
        return;

    if (clients[idx].fd != -1) {
        close(clients[idx].fd);
        clients[idx].fd = -1;
        clients[idx].buf_used = 0;
    }
}

void process_line(int fd, const char *line)
{
    char *endptr;

    long long value = strtoll(line, &endptr, 10);

    if (*endptr != '\0')
        return;

    state += value;

    char response[64];
    snprintf(response, sizeof(response), "%lld\n", state);

    if (write(fd, response, strlen(response)) == -1) {
        return;
    }

    response[strcspn(response, "\n")] = '\0';

    char logbuf[256];

    snprintf(logbuf,
            sizeof(logbuf),
            "received='%s' response='%s'",
            line,
            response);

    log_message(logbuf);
}

void handle_client_data(int idx)
{
    if (idx < 0 || idx >= MAX_CLIENTS)
        return;

    client_t *c = &clients[idx];

    char tmp[512];

    ssize_t n = read(c->fd, tmp, sizeof(tmp));

    if (n <= 0) {
        remove_client(idx);
        return;
    }

    if ((size_t)(c->buf_used + n) >= sizeof(c->buffer)) {
        remove_client(idx);
        return;
    }

    memcpy(c->buffer + c->buf_used, tmp, (size_t)n);

    c->buf_used += (int)n;

    int start = 0;

    for (int i = 0; i < c->buf_used; i++) {

        if (c->buffer[i] == '\n') {

            char line[LINE_SIZE];

            int len = i - start;

            if (len >= LINE_SIZE)
                len = LINE_SIZE - 1;

            memcpy(line, c->buffer + start, (size_t)len);

            line[len] = '\0';

            process_line(c->fd, line);

            start = i + 1;
        }
    }

    if (start > 0) {

        memmove(c->buffer,
                c->buffer + start,
                (size_t)(c->buf_used - start));

        c->buf_used -= start;
    }
}

void log_mem(int fd)
{
    if (memlog_count >= MEMLOG_MAX) return;

    memlog[memlog_count].fd = fd;
    memlog[memlog_count].heap = sbrk(0);

    char buf[128];
    snprintf(buf, sizeof(buf),
             "FD=%d HEAP=%p",
             fd,
             memlog[memlog_count].heap);

    log_message(buf);

    memlog_count++;
}

int main(void)
{
    signal(SIGPIPE, SIG_IGN);

    FILE *cfg = fopen("config.txt", "r");

    if (!cfg) {
        perror("fopen config.txt");
        return 1;
    }

    char socket_path[108];

    if (!fgets(socket_path, sizeof(socket_path), cfg)) {
        fprintf(stderr, "cannot read socket path\n");
        fclose(cfg);
        return 1;
    }

    fclose(cfg);

    socket_path[strcspn(socket_path, "\n")] = '\0';

    logf = fopen("/tmp/brownian_server.log", "a");

    int server_fd = socket(AF_UNIX, SOCK_STREAM, 0);

    if (server_fd == -1) {
        perror("socket");
        return 1;
    }

    unlink(socket_path);

    struct sockaddr_un addr;
    memset(&addr, 0, sizeof(addr));

    addr.sun_family = AF_UNIX;

    snprintf(addr.sun_path,
             sizeof(addr.sun_path),
             "%s",
             socket_path);

    if (bind(server_fd,
             (struct sockaddr *)&addr,
             sizeof(addr)) == -1) {

        perror("bind");
        close(server_fd);
        return 1;
    }

    if (listen(server_fd, 128) == -1) {
        perror("listen");
        close(server_fd);
        return 1;
    }

    for (int i = 0; i < MAX_CLIENTS; i++) {
        clients[i].fd = -1;
        clients[i].buf_used = 0;
    }

    log_message("server started");

    while (1) {

        fd_set readfds;

        FD_ZERO(&readfds);

        FD_SET(server_fd, &readfds);

        int maxfd = server_fd;

        for (int i = 0; i < MAX_CLIENTS; i++) {

            if (clients[i].fd != -1) {

                FD_SET(clients[i].fd, &readfds);

                if (clients[i].fd > maxfd)
                    maxfd = clients[i].fd;
            }
        }

        int ready = select(maxfd + 1,
                           &readfds,
                           NULL,
                           NULL,
                           NULL);

        if (ready == -1) {

            if (errno == EINTR)
                continue;

            perror("select");
            break;
        }

        if (FD_ISSET(server_fd, &readfds)) {

            int client_fd = accept(server_fd, NULL, NULL);
            
            if (client_fd != -1) {

                log_mem(client_fd);
                
                int inserted = 0;

                for (int i = 0; i < MAX_CLIENTS; i++) {

                    if (clients[i].fd == -1) {

                        clients[i].fd = client_fd;
                        clients[i].buf_used = 0;

                        inserted = 1;

                        char msg[128];
                        snprintf(msg,
                                sizeof(msg),
                                "client connected fd=%d",
                                client_fd);

                        log_message(msg);

                        break;
                    }
                }

                if (!inserted) {
                    close(client_fd);
                }
            }
        }

        for (int i = 0; i < MAX_CLIENTS; i++) {

            if (clients[i].fd != -1 &&
                FD_ISSET(clients[i].fd, &readfds)) {

                handle_client_data(i);
            }
        }
    }

    close(server_fd);
    unlink(socket_path);

    if (logf)
        fclose(logf);

    return 0;
}