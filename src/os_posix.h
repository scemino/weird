#include <pthread.h>
#include <unistd.h>
#if defined(__APPLE__)
#include <mach/mach.h>
#endif

typedef struct os_mutex_t {
	pthread_mutex_t pthread_mutex;
	pthread_mutexattr_t pthread_mutexattr;
} os_mutex_t;

static void os_mutex_init(os_mutex_t *m) {
	pthread_mutexattr_init(&m->pthread_mutexattr);
	pthread_mutexattr_settype(&m->pthread_mutexattr, PTHREAD_MUTEX_RECURSIVE);
	pthread_mutex_init(&m->pthread_mutex, &m->pthread_mutexattr);
}

static void os_mutex_lock(os_mutex_t *m) {
	pthread_mutex_lock(&m->pthread_mutex);
}

static void os_mutex_unlock(os_mutex_t *m) {
	pthread_mutex_unlock(&m->pthread_mutex);
}

/// @brief Resident memory of the process, in bytes.
static uint64_t os_memory_usage(void) {
#if defined(__APPLE__)
	mach_task_basic_info_data_t info;
	mach_msg_type_number_t count = MACH_TASK_BASIC_INFO_COUNT;
	if (task_info(mach_task_self(), MACH_TASK_BASIC_INFO, (task_info_t)&info, &count) != KERN_SUCCESS) {
		return 0;
	}
	return (uint64_t)info.resident_size;
#else
	FILE *file = fopen("/proc/self/statm", "r");
	if (!file) {
		return 0;
	}
	unsigned long long pages_total = 0, pages_resident = 0;
	int read = fscanf(file, "%llu %llu", &pages_total, &pages_resident);
	fclose(file);
	return read == 2 ? (uint64_t)pages_resident * (uint64_t)sysconf(_SC_PAGESIZE) : 0;
#endif
}
