/* Linux 빌드 전용 보충: MSVC 런타임 함수 */
#include <stddef.h>
void _set_doserrno(int v) { (void)v; }
void _get_doserrno(unsigned long *v) { *v = 0; }
