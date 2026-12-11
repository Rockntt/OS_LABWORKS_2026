CC = gcc
CFLAGS = -std=c11 -Wall -Wextra -Wpedantic

scheduler: main.c
	$(CC) $(CFLAGS) main.c -o scheduler

run: scheduler
	./scheduler config.ini

clean:
	rm -f scheduler

.PHONY: run clean
