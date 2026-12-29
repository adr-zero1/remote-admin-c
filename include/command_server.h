#ifndef COMMAND_SERVER_H
#define COMMAND_SERVER_H

#include <stdint.h>


int command_list_dir_receive(int fd);

int command_get_file_receive(int fd, const char *output_path);

int command_delete_receive(int fd);

int command_put_file_send(int fd, const char *source_path);

int send_command(int fd, uint32_t command, const char *path);

int command_list_devices_receive(int fd);

#endif
