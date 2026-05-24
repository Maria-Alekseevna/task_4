CC=gcc
CFLAGS=-Wall -Wextra -O2

all: server client test_client generate_numbers

server: server.c
	$(CC) $(CFLAGS) -o server server.c

client: client.c
	$(CC) $(CFLAGS) -o client client.c

test_client: test_client.c
	$(CC) $(CFLAGS) -o test_client test_client.c

generate_numbers: generate_numbers.c
	$(CC) $(CFLAGS) -o generate_numbers generate_numbers.c

clean:
	rm -f server client test_client generate_numbers
	rm -f result.txt
	rm -f client_*.log
	rm -f /tmp/brownian_server.log
	rm -f /tmp/brownian_socket

.PHONY: all clean