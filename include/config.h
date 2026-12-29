#ifndef CONFIG_H
#define CONFIG_H

#define CMD_LIST_DIR  1
#define CMD_GET_FILE  2
#define CMD_PUT_FILE  3
#define CMD_DELETE    4
#define CMD_EXIT      5
#define CMD_LIST_DEVICES 6
#define CAT_END   0
#define CAT_USB   1
#define CAT_DISK  2
#define CAT_NET   3
#define CAT_INPUT 4
#define CAT_OTHER 5
#define ENTRY_END     0
#define ENTRY_FILE    1
#define ENTRY_DIR     2


#define FILE_BUFFER_SIZE 4096
#define NAME_SIZE 256
#define BUFFER_SIZE 1024
#define SERVER_PORT 8080

#endif 
