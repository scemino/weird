#include <shlwapi.h>
#pragma comment(lib, "shlwapi.lib")

typedef struct os_mutex_t {
	CRITICAL_SECTION win32_critical_section;
} os_mutex_t;

static void os_mutex_init(os_mutex_t *m) {
	InitializeCriticalSection(&m->win32_critical_section);
}

static void os_mutex_lock(os_mutex_t *m) {
	EnterCriticalSection(&m->win32_critical_section);
}

static void os_mutex_unlock(os_mutex_t *m) {
	LeaveCriticalSection(&m->win32_critical_section);
}
