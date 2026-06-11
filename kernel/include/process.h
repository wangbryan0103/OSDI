#ifndef PROCESS_H
#define PROCESS_H
#include "system_call.h"


void create_userprog(char* filename);
void create_vfs_userprog(char* filename);
int exec(char *path, char *argv[]);
int exec_vfs(char *path, char *argv[]);
int fork(TrapFrame_t *_regs);

#endif