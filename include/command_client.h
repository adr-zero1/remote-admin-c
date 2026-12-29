#ifndef COMMAND_CLIENT_H
#define COMMAND_CLIENT_H



int command_list_dir(int fd, const char *path);

int command_get_file(int fd, const char *path);

int command_put_file(int fd, const char *path);

int command_delete(int fd, const char *path);

int command_list_devices(int fd); 

#endif
