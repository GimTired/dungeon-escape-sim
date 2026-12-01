/* diagnostics.c 대체품(시뮬 전용). "mem:N" 경로는 디스크 대신 익명 파이프로 처리해서
   snapshot_write -> AI의 fopen/snapshot_read 흐름을 그대로 유지하면서 디스크 I/O를 없앤다.
   "mem:N.xxx" 처럼 뒤에 이름이 붙은 경로(AI가 상태 파일 경로 뒤에 붙이는 턴 사이 기억 파일: .p1-memory, .p5-N-memory 등)는
   임시 폴더의 진짜 파일로 돌리고, 판이 바뀔 때마다 sim.c 가 sim_reset_memory() 로 모두 지운다.
   그 외 경로는 진짜 fopen. 열린 파일 수를 세어 AI의 fclose 누락도 잡는다. Windows(cl)와 Linux(gcc) 모두 쓴다. */
#define DIAGNOSTICS_IMPLEMENTATION
#include "../FinalExam02/diagnostics.h"
#ifdef _WIN32
#include <windows.h>
#include <io.h>
#include <fcntl.h>
#else
#include <unistd.h>
#endif
#include <string.h>

int sim_open_files = 0;

#ifdef _WIN32
static HANDLE pending[16]; /* 슬롯별로 쓰기가 끝나고 읽기를 기다리는 파이프 읽기 끝 */
#else
static int pending[16] = {-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1};
#endif

#define MEMFILES 64
static char memfiles[MEMFILES][700]; /* 이번 판에 만든 기억 파일 목록 */
static int nmem = 0;

static void mem_real_path(const char *path, char *out, size_t cap)
{
    const char *tmp = getenv("TEMP");
    char name[600]; size_t i, j = 0;
    if (!tmp) tmp = getenv("TMPDIR");
    if (!tmp) tmp = ".";
    for (i = 0; path[i] && j + 1 < sizeof(name); ++i) {   /* 파일 이름에 쓸 수 없는 글자(:)는 _ 로 */
        char c = path[i];
        name[j++] = (c == ':' || c == '/' || c == '\\') ? '_' : c;
    }
    name[j] = 0;
#ifdef _WIN32
    snprintf(out, cap, "%s\\sim02_%s.bin", tmp, name);
#else
    snprintf(out, cap, "%s/sim02_%s.bin", tmp, name);
#endif
}

void sim_reset_memory(void)
{
    int i;
    for (i = 0; i < nmem; ++i) remove(memfiles[i]);
    nmem = 0;
}

void diagnostics_begin(void) {}
int diagnostics_end(void) { return 0; }

FILE *checked_fopen(const char *path, const char *mode, const char *source, int line)
{
    FILE *f;
    (void)source; (void)line;
    if (strncmp(path, "mem:", 4) == 0 && path[4] >= '0' && path[4] <= '9' && strchr(path + 4, '.') != NULL) {
        char real[700]; int k, seen = 0;
        mem_real_path(path, real, sizeof(real));
        for (k = 0; k < nmem; ++k) if (!strcmp(memfiles[k], real)) seen = 1;
        if (!seen && nmem < MEMFILES) { strcpy(memfiles[nmem], real); ++nmem; }
        f = fopen(real, mode);
    } else if (strncmp(path, "mem:", 4) == 0) {
        int slot = atoi(path + 4) & 15;
#ifdef _WIN32
        if (mode[0] == 'w') {
            HANDLE r, w;
            if (pending[slot]) { CloseHandle(pending[slot]); pending[slot] = NULL; }
            if (!CreatePipe(&r, &w, NULL, 1 << 16)) return NULL;
            pending[slot] = r;
            f = _fdopen(_open_osfhandle((intptr_t)w, _O_WRONLY | _O_TEXT), "w");
        } else {
            HANDLE r = pending[slot];
            if (!r) return NULL;
            pending[slot] = NULL;
            f = _fdopen(_open_osfhandle((intptr_t)r, _O_RDONLY | _O_TEXT), "r");
        }
#else
        if (mode[0] == 'w') {
            int fd[2];
            if (pending[slot] >= 0) { close(pending[slot]); pending[slot] = -1; }
            if (pipe(fd) != 0) return NULL;
            pending[slot] = fd[0];
            f = fdopen(fd[1], "w");
        } else {
            int r = pending[slot];
            if (r < 0) return NULL;
            pending[slot] = -1;
            f = fdopen(r, "r");
        }
#endif
    } else f = fopen(path, mode);
    if (f) ++sim_open_files;
    return f;
}

int checked_fopen_s(FILE **out, const char *path, const char *mode, const char *source, int line)
{
    *out = checked_fopen(path, mode, source, line);
    return *out ? 0 : 1;
}

int checked_fclose(FILE *stream, const char *source, int line)
{
    (void)source; (void)line;
    --sim_open_files;
    return fclose(stream);
}
