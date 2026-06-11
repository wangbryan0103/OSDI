#ifndef SHELL_H
#define SHELL_H

#define MAX_BUFFER_LEN 256



void shell();

void command_overflow(char*);
void command_not_found (char*);

void command_help ();
void command_hello ();
void command_unicorn();

void command_revision();
void command_memory();
void command_mailbox();
void async_shell();
#endif