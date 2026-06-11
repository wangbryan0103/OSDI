#include "library.h"

int strlen(char* s){
    int i = 0;
    while(1){
        if ( *(s+i) == '\0' )
            break;
        i++;
    }
    return i;
}



void* memset(void *s, int c, unsigned int n) {
  char *p = s;
  for (unsigned int i = 0; i < n; i++) {
    p[i] = c;
  }
  return s;
}

void memcpy(void *dst, void *src, unsigned int n) {
    char *_dst = dst;
    char *_src = src;

    while (n--){
        *_dst++ = *_src++;
    }
}


char* strcpy(char* dst, char* src) {
    char* tmp = dst;
    while (*src != '\0') *tmp++ = *src++;
    *tmp = '\0';
    return dst;
}


char* strncpy(char *dest, char *src, unsigned int n) {
    unsigned int i;
    for (i = 0; i < n && src[i] != '\0'; i++) dest[i] = src[i];
    for (; i < n; i++) dest[i] = '\0';
    return dest;
}



int strcmp(char* s1, char* s2) { // string 的杰緯由'\0'決定
    int i = 0;
    for (i = 0; i < strlen(s1); ++i){
        if (s1[i] != s2[i]){
            return s1[i] - s2[i];
        }
    }
    return s1[i] - s2[i];
}

int memcmp(void *s1, void *s2, unsigned int n) { // memory 的結尾自定義長度
    char *p1 = (char*) s1;
    char *p2 = (char*) s2;
    for (unsigned int i = 0; i < n; i++){
        if (p1[i] != p2[i])
            return (int)p1[i] - (int)p2[i];
    }
    return 0;
}


void strset (char * s1, int c, int size){ // for cleaning the cmd buffer
    for (int i = 0; i < size; i ++) s1[i] = c;
}



void align(char **addr_ptr, unsigned int s) { // void * -> void **
	unsigned long* x = (unsigned long*) addr_ptr;
	unsigned long mask = s-1;
	*x = ((*x) + mask) & (~mask);
}


unsigned int uint_be_to_le(void* be_addr){
    unsigned int tmp;
    tmp = *(unsigned int *)be_addr; 
    return ((tmp >> 24) & 0x000000FF) | 
           ((tmp >> 8)  & 0x0000FF00) | 
           ((tmp << 8)  & 0x00FF0000) | 
           ((tmp << 24) & 0xFF000000) ;
}



unsigned long stoi(char* str, unsigned int len) { // 之後改成 stoi 和 stoul
    int val = 0;
    int base = 10;
    int start = 0;

    if (len >= 2 && str[0] == '0' && (str[1] == 'x' || str[1] == 'X')) { // 判斷是否以 "0x" 或 "0X" 開頭
        base = 16;
        start = 2;
    }

    for (int i = start; i < len; i++) {
        char c = str[i];
        val *= base;

        if (c >= '0' && c <= '9') {
            val += c - '0';
        }
        else if (base == 16 && c >= 'a' && c <= 'f') {
            val += c - 'a' + 10;
        }
        else if (base == 16 && c >= 'A' && c <= 'F') {
            val += c - 'A' + 10;
        }
        else {
            break;  // 非合法字元就中斷
        }
    }
    return val;
}

unsigned long hexstr_to_ulong(char* str, unsigned int len) {
    unsigned long val = 0;

    for (unsigned int i = 0; i < len; ++i) {
        char c = str[i];
        val <<= 4;  // base-16

        if (c >= '0' && c <= '9') {
            val += c - '0';
        } else if (c >= 'a' && c <= 'f') {
            val += c - 'a' + 10;
        } else if (c >= 'A' && c <= 'F') {
            val += c - 'A' + 10;
        } else {
            // 遇到非十六進位數字就提前結束
            break;
        }
    }
    return val;
}


void int2_hex_str (unsigned int d, int d_size, char* str){
    unsigned int index = 0;
    unsigned int curr_num;
    int shift = d_size * 8; // 這裡 shift 不能用 unsigned 
    str[0] = '0';
    str[1] = 'x';

    index = 2;
    shift -= 4;
    while(shift > 0){
        curr_num = (d >> shift) & 0xF;

        if (curr_num > 9 && curr_num < 16) curr_num += ('A' - 10);
        else curr_num += '0';
       
        str[index] = curr_num;

        shift -= 4;
        ++index;
    }
    str[index] = '\0';
}