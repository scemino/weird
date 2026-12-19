#include <shlwapi.h>
#include <psapi.h>
#pragma comment(lib, "shlwapi.lib")
#pragma comment(lib, "psapi.lib")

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

/// @brief Resident memory of the process, in bytes.
static uint64_t os_memory_usage(void) {
	PROCESS_MEMORY_COUNTERS info;
	if (!GetProcessMemoryInfo(GetCurrentProcess(), &info, sizeof(info))) {
		return 0;
	}
	return (uint64_t)info.WorkingSetSize;
}
