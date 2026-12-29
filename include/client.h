#ifndef CLIENT_H
#define CLIENT_H

#include <stddef.h>


int client_connect(const char *server_ip, int port);

void client_close(int client_fd);

#endif