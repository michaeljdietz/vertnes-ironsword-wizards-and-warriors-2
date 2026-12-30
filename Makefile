CC      ?= cc
CFLAGS  ?= -O2 -Wall -Wextra

all: ironsword_transform

ironsword_transform: ironsword_transform.c sha1.c sha1.h
	$(CC) $(CFLAGS) -o $@ ironsword_transform.c sha1.c

clean:
	rm -f ironsword_transform

.PHONY: all clean
