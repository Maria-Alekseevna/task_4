#include <stdio.h>
#include <stdlib.h>
#include <dirent.h>
#include <string.h>

int main(void)
{
    DIR *d = opendir(".");
    if (!d) {
        perror("opendir");
        return 1;
    }

    struct dirent *entry;

    double max_delay = 0.0;
    double total_start_time = 0.0;
    double total_end_time = 0.0;
    int client_count = 0;
    int first_client = 1;

    while ((entry = readdir(d)) != NULL) {

        if (strncmp(entry->d_name, "client_", 7) != 0)
            continue;

        FILE *f = fopen(entry->d_name, "r");
        if (!f)
            continue;

        char line[256];
        double delay_sum = 0.0;
        double start_time = 0.0;
        double end_time = 0.0;

        while (fgets(line, sizeof(line), f)) {
            if (sscanf(line, "delay_sum=%lf", &delay_sum) == 1) {
                if (delay_sum > max_delay)
                    max_delay = delay_sum;
            }
            if (sscanf(line, "start_time=%lf", &start_time) == 1) {
                if (first_client || start_time < total_start_time) {
                    total_start_time = start_time;
                }
            }
            if (sscanf(line, "end_time=%lf", &end_time) == 1) {
                if (first_client || end_time > total_end_time) {
                    total_end_time = end_time;
                }
                client_count++;
                first_client = 0;
            }
        }

        fclose(f);
    }

    closedir(d);

    double total_time = total_end_time - total_start_time;
    double effective_server_time = total_time - max_delay;

    printf("Total clients: %d\n", client_count);
    printf("Total time: %.2f seconds\n", total_time);
    printf("Max client delay: %.2f seconds\n", max_delay);
    printf("Effective server time: %.2f seconds\n", effective_server_time);
    printf("Server efficiency: %.2f%%\n", 
           (effective_server_time / total_time) * 100);

    return 0;
}