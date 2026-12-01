#pragma once
/* Linux 빌드 전용: MSVC 보안 CRT 함수를 표준 함수로 바꿔 준다(교수님 원본 코드는 건드리지 않고 컴파일 옵션 -include 로만 쓴다) */
#ifndef _WIN32
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <stdarg.h>
#include <errno.h>
#include <time.h>
#ifndef _TRUNCATE
#define _TRUNCATE ((size_t)-1)
#endif
#define _snprintf_s(buf, size, cnt, ...) snprintf((buf), (size), __VA_ARGS__)
#define sprintf_s(buf, size, ...) snprintf((buf), (size), __VA_ARGS__)
#define strcpy_s(d, n, s) (strncpy((d), (s), (n)), (d)[(n) - 1] = 0, 0)
#define strcat_s(d, n, s) (strncat((d), (s), (n) - strlen(d) - 1), 0)
#define strncpy_s(d, n, s, c) (strncpy((d), (s), (c) < (n) ? (c) : (n) - 1), (d)[(c) < (n) ? (c) : (n) - 1] = 0, 0)
#define memcpy_s(d, dn, s, n) (memcpy((d), (s), (n)), 0)
#define strtok_s strtok_r
#define localtime_s(tm, t) localtime_r((t), (tm))
#define _strtoui64 strtoull
#define _stricmp strcasecmp
#define _strnicmp strncasecmp
#define _strdup strdup
#define strerror_s(buf, n, e) (strncpy((buf), strerror(e), (n)), (buf)[(n) - 1] = 0, 0)
#define __forceinline inline
#endif
