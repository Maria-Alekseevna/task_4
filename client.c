#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <sys/un.h>

int main(void)
{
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

    char line[128];

    while (fgets(line, sizeof(line), stdin)) {

        if (write(fd, line, strlen(line)) == -1) {
            perror("write");
            close(fd);
            return 1;
        }

        char response[128];

        ssize_t n = read(fd, response, sizeof(response) - 1);

        if (n <= 0)
            break;

        response[n] = '\0';

        printf("%s", response);
    }

    close(fd);

    return 0;
}