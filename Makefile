CC = gcc
CFLAGS = -Wall -g

all: test_uthreads

test_uthreads: test_uthreads.c uthreads.c uthreads.h
	$(CC) $(CFLAGS) -o test_uthreads test_uthreads.c uthreads.c

clean:
	rm -f test_uthreads *.o