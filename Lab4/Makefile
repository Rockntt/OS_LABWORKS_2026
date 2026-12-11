CC = gcc
CFLAGS = -Wall -Wextra -Werror

.PHONY: all clean

all: main1 main2

libimpl1.so: lib1.c lab.h
	$(CC) $(CFLAGS) -shared -fPIC lib1.c -o $@ -lm

libimpl2.so: lib2.c lab.h
	$(CC) $(CFLAGS) -shared -fPIC lib2.c -o $@ -lm

main1: main1.c common.c lab.h libimpl1.so
	$(CC) $(CFLAGS) main1.c common.c -L. -limpl1 -Wl,-rpath,'$$ORIGIN' -o $@

main2: main2.c common.c lab.h libimpl2.so
	$(CC) $(CFLAGS) main2.c common.c -ldl -o $@

clean:
	rm -f main1 main2 libimpl1.so libimpl2.so
