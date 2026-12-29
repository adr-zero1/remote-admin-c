#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <signal.h>

#include "server.h"
#include "protocol.h"
#include "command_server.h"
#include "config.h"


int main(void)
{
    int server_fd;
    int client_fd;

    uint32_t command;

    char input[BUFFER_SIZE];
    char path[BUFFER_SIZE];
    char output_path[BUFFER_SIZE];
    char source_path[BUFFER_SIZE];

    /* A write to a peer that has closed the connection raises SIGPIPE,
       whose default action terminates the process and bypasses the
       send_all() error handling. Ignore it so send() returns -1 instead. */
    signal(SIGPIPE, SIG_IGN);

    server_fd = server_create(SERVER_PORT);

    if (server_fd == -1) {
        perror("server_create");
        return EXIT_FAILURE;
    }

    printf("Server listening on port %d...\n", SERVER_PORT);

    client_fd = server_wait_for_client(server_fd);

    if (client_fd == -1) {
        perror("server_wait_for_client");

        server_close(server_fd);

        return EXIT_FAILURE;
    }

    printf("Client connected.\n");


    while (1) {

        printf("\n");
        printf("1. List directory\n");
        printf("2. Get file\n");
        printf("3. Put file\n");
        printf("4. Delete file\n");
        printf("5. Exit\n");
        printf("6. List devices\n"); 
        printf("> ");
        fflush(stdout);


        if (fgets(input, sizeof(input), stdin) == NULL) {
            printf("\nInput error.\n");
            continue;
        }

        if (sscanf(input, "%u", &command) != 1) {
            printf("Invalid command. Please enter a number.\n");
            continue;
        }


        switch (command) {

            case CMD_LIST_DIR:

                printf("Directory path: ");

                if (fgets(path, sizeof(path), stdin) == NULL) {
                    printf("Failed to read path.\n");
                    continue;
                }

                path[strcspn(path, "\n")] = '\0';


                if (send_command(
                        client_fd,
                        CMD_LIST_DIR,
                        path
                    ) == -1) {

                    perror("send_command");
                    continue;
                }


                if (command_list_dir_receive(client_fd) == -1) {
                    printf("Failed to receive directory listing.\n");
                    continue;
                }

                break;


            case CMD_GET_FILE:

                printf("Remote file path: ");

                if (fgets(path, sizeof(path), stdin) == NULL) {
                    printf("Failed to read remote path.\n");
                    continue;
                }

                path[strcspn(path, "\n")] = '\0';


                printf("Save file as: ");

                if (fgets(output_path, sizeof(output_path), stdin) == NULL) {
                    printf("Failed to read output path.\n");
                    continue;
                }

                output_path[strcspn(output_path, "\n")] = '\0';


                if (send_command(
                        client_fd,
                        CMD_GET_FILE,
                        path
                    ) == -1) {

                    perror("send_command");
                    continue;
                }


                if (command_get_file_receive(
                        client_fd,
                        output_path
                    ) == -1) {

                    printf("Failed to receive file.\n");
                    continue;
                }

                printf("File received successfully.\n");

                break;


            case CMD_PUT_FILE:

                printf("Local source file: ");

                if (fgets(source_path, sizeof(source_path), stdin) == NULL) {
                    printf("Failed to read source path.\n");
                    continue;
                }

                source_path[strcspn(source_path, "\n")] = '\0';


                printf("Remote destination path: ");

                if (fgets(path, sizeof(path), stdin) == NULL) {
                    printf("Failed to read destination path.\n");
                    continue;
                }

                path[strcspn(path, "\n")] = '\0';


                if (send_command(
                        client_fd,
                        CMD_PUT_FILE,
                        path
                    ) == -1) {

                    perror("send_command");
                    continue;
                }


                if (command_put_file_send(
                        client_fd,
                        source_path
                    ) == -1) {

                    printf("Failed to send file.\n");
                    continue;
                }

                printf("File sent successfully.\n");

                break;


            case CMD_DELETE:

                printf("Remote file path: ");

                if (fgets(path, sizeof(path), stdin) == NULL) {
                    printf("Failed to read path.\n");
                    continue;
                }

                path[strcspn(path, "\n")] = '\0';


                if (send_command(
                        client_fd,
                        CMD_DELETE,
                        path
                    ) == -1) {

                    perror("send_command");
                    continue;
                }


                if (command_delete_receive(client_fd) == -1) {
                    printf("Delete failed.\n");
                    continue;
                }

                break;

             case CMD_LIST_DEVICES:    
                if (send_command(client_fd, CMD_LIST_DEVICES, "") == -1) {
                       perror("send_command");
                 continue;
                  }
                if (command_list_devices_receive(client_fd) == -1) {
                       printf("Failed to receive device list.\n");
                }
              break; 


            case CMD_EXIT:

               if (send_u32(client_fd, CMD_EXIT) == -1) {
                    perror("send_u32");
                }

                goto cleanup;


            default:

                printf("Unknown command: %u\n", command);
                printf("Please choose 1-6.\n");

                break;
        }
    }


cleanup:

    client_close(client_fd);
    server_close(server_fd);

    return EXIT_SUCCESS;
}
