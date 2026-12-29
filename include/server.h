#ifndef SERVER_H
#define SERVER_H

#include <stddef.h>

int server_create(int port);
int server_wait_for_client(int server_fd);

void server_close(int server_fd);
void client_close(int client_fd);

#endif