typedef struct pool_free_node_t pool_free_node_t;
struct pool_free_node_t {
	pool_free_node_t *next;
};

typedef struct pool_t pool_t;
struct pool_t {
	uint8_t *buf;
	size_t buf_len;
	size_t chunk_size;
	pool_free_node_t *head;
};

static uint32_t pool_is_power_of_two(size_t x) {
	if (x <= 0)
		return false;
	return !(x & (x - 1));
}

static void *pool_align_forward(void *ptr, size_t alignment) {
	NG_ASSERT(pool_is_power_of_two(alignment));

	uintptr_t p = (uintptr_t)ptr;
	return (void *)((p + (alignment - 1)) & ~(alignment - 1));
}

static void pool_free_all(pool_t *p);

static void pool_init(pool_t *p, void *backing_buffer, size_t backing_buffer_length, size_t chunk_size, size_t chunk_alignment) {
	// Align backing buffer to the specified chunk alignment
	uintptr_t initial_start = (uintptr_t)backing_buffer;
	uintptr_t start = (uintptr_t)pool_align_forward((void *)initial_start, (size_t)chunk_alignment);
	backing_buffer_length -= (size_t)(start - initial_start);

	// Align chunk size up to the required chunk_alignment
	chunk_size = (size_t)pool_align_forward((void *)chunk_size, (size_t)chunk_alignment);

	// Assert that the parameters passed are valid
	NG_ASSERT(chunk_size >= sizeof(pool_free_node_t) && "Chunk size is too small");
	NG_ASSERT(backing_buffer_length >= chunk_size && "Backing buffer length is smaller than the chunk size");

	// Store the adjusted parameters
	p->buf = (uint8_t *)backing_buffer;
	p->buf_len = backing_buffer_length;
	p->chunk_size = chunk_size;
	p->head = NULL; // Free List Head

	// Set up the free list for free chunks
	pool_free_all(p);
}

static void *pool_alloc(pool_t *p) {
	// Get latest free node
	pool_free_node_t *node = p->head;

	if (node == NULL) {
		NG_ASSERT(0 && "Pool allocator has no free memory");
		return NULL;
	}

	// Pop free node
	p->head = p->head->next;

	// Zero memory by default
	return memset(node, 0, p->chunk_size);
}

static void pool_free(pool_t *p, void *ptr) {
	pool_free_node_t *node;

	void *start = p->buf;
	void *end = &p->buf[p->buf_len];

	if (ptr == NULL) {
		// Ignore NULL pointers
		return;
	}

	if (!(start <= ptr && ptr < end)) {
		NG_ASSERT(0 && "Memory is out of bounds of the buffer in this pool");
		return;
	}

	// Push free node
	node = (pool_free_node_t *)ptr;
	node->next = p->head;
	p->head = node;
}

static void pool_free_all(pool_t *p) {
	size_t chunk_count = p->buf_len / p->chunk_size;
	size_t i;

	// Set all chunks to be free
	for (i = 0; i < chunk_count; i++) {
		void *ptr = &p->buf[i * p->chunk_size];
		pool_free_node_t *node = (pool_free_node_t *)ptr;
		// Push free node onto the free list
		node->next = p->head;
		p->head = node;
	}
}
