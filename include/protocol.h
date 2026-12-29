#ifndef PROTOCOL_H
#define PROTOCOL_H

#include <stddef.h>
#include <stdint.h>

#define SERVER_PORT 8080


int send_all(int fd, const void *data, size_t size);
int recv_all(int fd, void *buffer, size_t size);

int send_u32(int fd, uint32_t value);
int recv_u32(int fd, uint32_t *value);

int send_string(int fd, const char *str);
int recv_string(int fd, char *buffer, size_t buffer_size);


#endif