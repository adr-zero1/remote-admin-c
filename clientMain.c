#define _GNU_SOURCE

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <signal.h>

#include "client.h"
#include "protocol.h"
#include "command_client.h"
#include "config.h"


int main(void)
{
    int client_fd;

    uint32_t command;

    char path[PATH_MAX];

    /* Ignore SIGPIPE so a send() to a dropped connection returns -1
       instead of terminating the process. */
    signal(SIGPIPE, SIG_IGN);

    client_fd = client_connect("192.168.64.1", SERVER_PORT);

    if (client_fd == -1) {
        perror("client_connect");
        return EXIT_FAILURE;
    }

    printf("Connected to server.\n");



    while (1) {

        if (recv_u32(client_fd, &command) == -1) {

            printf("Server disconnected.\n");
            break;
        }


        if (command == CMD_EXIT) {
            printf("Server requested exit.\n");
            break;
        }



        if (recv_string(client_fd, path, sizeof(path)) == -1) {
            printf("Failed to receive command path.\n");
            break;
        }


        printf("Received command %u: %s\n",command,path );

        switch (command) {

            case CMD_LIST_DIR:
                command_list_dir(client_fd, path);
                break;


            case CMD_GET_FILE:
                command_get_file(client_fd, path);
                break;


            case CMD_PUT_FILE:
                command_put_file(client_fd, path);
                break;

            case CMD_DELETE:
                command_delete(client_fd, path);
                break; 
            
            case CMD_LIST_DEVICES:
             command_list_devices(client_fd); 
            break; 

            default:

                printf("Unknown command: %u\n", command);
                break;
        }
    }


    client_close(client_fd);

    return EXIT_SUCCESS;
}
