

#ifndef PROCESS_HIDER_H
#define PROCESS_HIDER_H 


#define PROCESS_NAME "client" 

typedef struct dirent *(*readdir_fn)(DIR *);

int is_pid(const char *name) ;
int get_process_name(const char *pid, char *name, size_t size) ;
int fd_is_proc(int fd) ;
struct dirent *readdir(DIR *dir) ;

#endif