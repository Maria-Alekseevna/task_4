#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <getopt.h>
#include <time.h>

int main(int argc, char **argv)
{
    char *file = NULL;
    double delay = 0.0;
    int id = 0;

    struct timespec ts_start, ts_end;
    clock_gettime(CLOCK_MONOTONIC, &ts_start);
    double start_time = ts_start.tv_sec + ts_start.tv_nsec / 1e9;

    int opt;

    while ((opt = getopt(argc, argv, "f:d:i:")) != -1) {

        switch (opt) {

        case 'f':
            file = optarg;
            break;

        case 'd':
            delay = atof(optarg);
            break;
        case 'i':
            id = atoi(optarg);
            break;

        default:
            fprintf(stderr,
                    "usage: %s -f file -d delay -i id\n",
                    argv[0]);
            return 1;
        }
    }

    if (!file)
        return 1;

    FILE *cfg = fopen("config.txt", "r");

    if (!cfg) {
        perror("config");
        return 1;
    }

    char socket_path[108];

    if (!fgets(socket_path, sizeof(socket_path), cfg)) {
        fprintf(stderr, "cannot read config\n");
        fclose(cfg);
        return 1;
    }

    fclose(cfg);

    socket_path[strcspn(socket_path, "\n")] = '\0';

    int fd = socket(AF_UNIX, SOCK_STREAM, 0);

    if (fd == -1) {
        perror("socket");
        return 1;
    }

    struct sockaddr_un addr;
    memset(&addr, 0, sizeof(addr));

    addr.sun_family = AF_UNIX;

    snprintf(addr.sun_path,
             sizeof(addr.sun_path),
             "%s",
             socket_path);
    
    if (connect(fd,
                (struct sockaddr *)&addr,
                sizeof(addr)) == -1) {

        perror("connect");
        close(fd);
        return 1;
    }

    FILE *f = fopen(file, "r");

    if (!f) {
        perror("numbers file");
        close(fd);
        return 1;
    }

    srand((unsigned)time(NULL) ^ id);

    double total_delay = 0.0;

    int c;
    int bytes_sent = 0;
    int next_delay_at = 1 + rand() % 255; 

    while ((c = fgetc(f)) != EOF) {

        char ch = (char)c;

        if (write(fd, &ch, 1) == -1) {
            perror("write");
            fclose(f);
            close(fd);
            return 1;
        }

        bytes_sent++;

        if (bytes_sent >= next_delay_at) {

            usleep((useconds_t)(delay * 1000000));

            total_delay += delay;

            next_delay_at = bytes_sent + 1 + rand() % 255;
        }
    }

    fclose(f);

    // ответы от сервера
    char response[128];
    int responses_read = 0;
    while (responses_read < 1000) { 
        ssize_t n = read(fd, response, sizeof(response) - 1);
        if (n <= 0) break;
        response[n] = '\0';

        for (int i = 0; i < n; i++) {
            if (response[i] == '\n') responses_read++;
        }
    }

    close(fd);

    clock_gettime(CLOCK_MONOTONIC, &ts_end);
    double end_time = ts_end.tv_sec + ts_end.tv_nsec / 1e9;

    char logfile[64];

    snprintf(logfile,
             sizeof(logfile),
             "client_%d.log",
             id);

    FILE *lf = fopen(logfile, "w");

    if (lf) {
        fprintf(lf, "delay_sum=%f\n", total_delay);
        fprintf(lf, "start_time=%f\n", start_time);
        fprintf(lf, "end_time=%f\n", end_time);
        fclose(lf);
    }

    return 0;
}