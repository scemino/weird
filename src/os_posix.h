typedef struct os_mutex_t {
	pthread_mutex_t pthread_mutex;
	pthread_mutexattr_t pthread_mutexattr;
} os_mutex_t;

static void os_mutex_init(os_mutex_t *m) {
	pthread_mutexattr_init(&m->pthread_mutexattr);
	pthread_mutexattr_settype(&m->pthread_mutexattr, PTHREAD_MUTEX_RECURSIVE);
	pthread_mutex_init(&m->pthread_mutex, &m->pthread_mutexattr);
}

static void os_mutex_destroy(os_mutex_t *m) {
	pthread_mutex_destroy(&m->pthread_mutex);
}

static void os_mutex_lock(os_mutex_t *m) {
	pthread_mutex_lock(&m->pthread_mutex);
}

static uint32_t os_mutex_try_lock(os_mutex_t *m) {
	return pthread_mutex_trylock(&m->pthread_mutex) == 0;
}

static void os_mutex_unlock(os_mutex_t *m) {
	pthread_mutex_unlock(&m->pthread_mutex);
}
