CC = gcc
CFLAGS = -std=gnu11 -O2 -Wall -Wextra -Wpedantic -pthread

gauss: gauss.c
	$(CC) $(CFLAGS) gauss.c -o gauss

.PHONY: clean
clean:
	rm -f gauss
