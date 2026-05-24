#include <stdio.h>

int main(void)
{
    FILE *f = fopen("numbers.txt", "w");

    if (!f) {
        perror("numbers.txt");
        return 1;
    }

    for (int i = 0; i < 500; i++) {
        fprintf(f, "1\n");
        fprintf(f, "-1\n");
    }

    fclose(f);

    return 0;
}
