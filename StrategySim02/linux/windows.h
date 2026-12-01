#pragma once
#include <time.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <unistd.h>
#define MAX_PATH 512
typedef long long LONGLONG;
typedef union { long long QuadPart; } LARGE_INTEGER;
static inline int QueryPerformanceFrequency(LARGE_INTEGER *f){ f->QuadPart=1000000000LL; return 1; }
static inline int QueryPerformanceCounter(LARGE_INTEGER *c){ struct timespec t; clock_gettime(CLOCK_MONOTONIC,&t); c->QuadPart=t.tv_sec*1000000000LL+t.tv_nsec; return 1; }
static inline void Sleep(unsigned ms){ usleep(ms*1000); }
#define strtok_s strtok_r
#define localtime_s(tm,t) localtime_r((t),(tm))
#define _strtoui64 strtoull
#define ERROR_SHARING_VIOLATION 32
#define ERROR_LOCK_VIOLATION 33
#define ERROR_ACCESS_DENIED 5
#define MOVEFILE_REPLACE_EXISTING 1
#define MOVEFILE_WRITE_THROUGH 8
typedef unsigned long DWORD;
static inline int MoveFileExA(const char *a, const char *b, unsigned f){ (void)f; if(!strncmp(a,"mem:",4)) return 1; return rename(a,b)==0; }
static inline int DeleteFileA(const char *a){ if(!strncmp(a,"mem:",4)) return 1; return remove(a)==0; }
static inline DWORD GetLastError(void){ return 0; }
