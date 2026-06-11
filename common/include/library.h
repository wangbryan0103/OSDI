#ifndef LIBRARY_H
#define LIBRARY_H


#define nullptr ((void*)0)
#define NULL ((void*)0)


int memcmp(void *s1, void *s2, unsigned int n);
void align(char **ptr, unsigned int s);
void *memset(void *s, int c, unsigned int n);
void memcpy(void *dst, void *src, unsigned int n);

unsigned long stoi(char* str, unsigned int len);

int strlen(char* s);
int strcmp(char * s1, char * s2);
char* strcpy(char* dst, char* src);
char* strncpy(char *dest, char *src, unsigned int n);
void strset (char * s1, int c, int size);
unsigned long hexstr_to_ulong(char* hexstr, unsigned int length);



void int2_hex_str (unsigned int d, int size, char* str);
unsigned int uint_be_to_le(void* be_value);

#endif

