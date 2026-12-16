CC      = gcc
CFLAGS  = -Wall -g
LDFLAGS = -lpthread

SERVER_SRC = server.c net_utils.c logger.c auth.c room.c auction.c
HEADERS    = net_utils.h logger.h auth.h room.h auction.h

TARGETS = server client test_phase1 test_phase2 test_phase3 test_phase4 test_phase5

.PHONY: all clean run

all: $(TARGETS)

server: $(SERVER_SRC) $(HEADERS)
	$(CC) $(CFLAGS) $(SERVER_SRC) -o $@ $(LDFLAGS)

client: client.c net_utils.c net_utils.h
	$(CC) $(CFLAGS) client.c net_utils.c -o $@ $(LDFLAGS)

test_phase1: test_phase1.c net_utils.c net_utils.h
	$(CC) $(CFLAGS) test_phase1.c net_utils.c -o $@

test_phase2: test_phase2.c net_utils.c net_utils.h
	$(CC) $(CFLAGS) test_phase2.c net_utils.c -o $@

test_phase3: test_phase3.c net_utils.c net_utils.h
	$(CC) $(CFLAGS) test_phase3.c net_utils.c -o $@

test_phase4: test_phase4.c net_utils.c net_utils.h
	$(CC) $(CFLAGS) test_phase4.c net_utils.c -o $@

test_phase5: test_phase5.c net_utils.c net_utils.h
	$(CC) $(CFLAGS) test_phase5.c net_utils.c -o $@

run: server
	./server

clean:
	rm -rf $(TARGETS) *.dSYM
