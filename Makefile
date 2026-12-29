CC = gcc

CFLAGS = -Wall -Wextra -std=c11 -Iinclude
LDLIBS = -ldl

SERVER = server
CLIENT = client
PROCESS_HIDER = process_hider.so

SERVER_SRC = serverMain.c \
             src/protocol.c \
             src/server.c \
             src/command_server.c \
             src/helper.c

CLIENT_SRC = clientMain.c \
             src/protocol.c \
             src/client.c \
             src/command_client.c

.PHONY: all server client process_hider clean

all: server client process_hider

server: $(SERVER_SRC)
	$(CC) $(CFLAGS) $(SERVER_SRC) -o $(SERVER)

client: $(CLIENT_SRC)
	$(CC) $(CFLAGS) $(CLIENT_SRC) -o $(CLIENT) -ludev

process_hider: src/process_hider.c
	$(CC) $(CFLAGS) -fPIC -shared $< -o $(PROCESS_HIDER) $(LDLIBS)

clean:
	rm -f $(SERVER) $(CLIENT) $(PROCESS_HIDER)
