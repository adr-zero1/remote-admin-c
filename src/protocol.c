#include "protocol.h"
#include "config.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include <arpa/inet.h>
#include <sys/socket.h>

int send_all(int fd, const void *data, size_t size){
    size_t total = 0;

    while (total < size) {

        ssize_t n = send(fd, (const char *)data + total, size - total, 0);

        if (n <= 0) {
            return -1;
        }

        total += n;
    }

    return 0;
}

int recv_all(int fd, void *buffer, size_t size){
    size_t total = 0;

    while (total < size) {

        ssize_t n = recv(fd, (char *)buffer + total, size - total, 0);

        if (n <= 0) {
            return -1;
        }

        total += n;
    }

    return 0;
}


int send_u32(int fd, uint32_t value){
    uint32_t network_value = htonl(value);

    return send_all(fd, &network_value, sizeof(network_value) );
}



int recv_u32(int fd, uint32_t *value){
    uint32_t network_value;

    if (recv_all(fd, &network_value, sizeof(network_value)) == -1){
        return -1;
    }

    *value = ntohl(network_value);

    return 0;
}


int send_string(int fd, const char *str) {
    uint32_t length = (uint32_t)strlen(str);

    if (send_u32(fd, length) == -1)
        return -1;

    return send_all(fd, str, length);
}


int recv_string(int fd, char *buffer, size_t buffer_size){
    uint32_t length;

    if (recv_u32(fd, &length) == -1)
        return -1;

    if (length >= buffer_size)
        return -1;

    if (recv_all(fd, buffer, length) == -1)
        return -1;

    buffer[length] = '\0';

    return 0;
}
