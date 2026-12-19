/// @file arena.h
/// @brief Memory arena for efficient memory allocation.

#if defined(_WIN32)
#include <windows.h>
#else
#include <sys/mman.h>
#endif

#define ARENA_HEADER_SIZE 128

typedef struct arena_t arena_t;
/// @brief A simple memory arena for efficient memory allocation.
struct arena_t {
	uint8_t *memory;      /// Pointer to the memory block.
	uint64_t offset;      /// Current offset in the memory block.
	uint64_t base_offset; /// Base offset for the current arena in a linked list.
	uint64_t size;        /// Total size of the memory block.
	arena_t *current;     /// Pointer to the current arena in use.
	arena_t *prev;        /// Pointer to the previous arena in the linked list (if any).
};

/// @brief Get zero-filled, lazily committed memory from the OS.
static void *arena_os_reserve(uint64_t n) {
#if defined(_WIN32)
	return VirtualAlloc(NULL, (SIZE_T)n, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
#else
	void *p = mmap(NULL, (size_t)n, PROT_READ | PROT_WRITE, MAP_ANON | MAP_PRIVATE, -1, 0);
	return p == MAP_FAILED ? NULL : p;
#endif
}

/// @brief Give a block obtained with arena_os_reserve back to the OS.
static void arena_os_release(void *p, uint64_t n) {
#if defined(_WIN32)
	(void)n;
	VirtualFree(p, 0, MEM_RELEASE);
#else
	munmap(p, (size_t)n);
#endif
}

/// @brief Tell the OS that [p, p+n) will not be read again: its pages can be dropped
/// without unmapping them (they read back as zero and are faulted in on next use).
static void arena_os_discard(void *p, uint64_t n) {
#if defined(_WIN32)
	VirtualAlloc(p, (SIZE_T)n, MEM_RESET, PAGE_READWRITE);
#elif defined(__APPLE__)
	madvise(p, (size_t)n, MADV_FREE_REUSABLE);
#else
	madvise(p, (size_t)n, MADV_DONTNEED);
#endif
}

/// @brief Initialize a memory arena.
/// @param size Size of the memory arena in bytes.
/// @return Pointer to the initialized arena.
static arena_t *arena_init(uint64_t size) {
	uint64_t total_size = size + ARENA_HEADER_SIZE;
	uint8_t *memory = (uint8_t *)arena_os_reserve(total_size);
	NG_ASSERT(memory && "Failed to allocate memory for arena");
	// No memset: fresh OS pages are already zero.

	arena_t *arena = (arena_t *)memory;
	arena->memory = memory;
	arena->offset = ARENA_HEADER_SIZE;
	arena->size = size;
	arena->current = arena;
	arena->prev = 0;
	arena->base_offset = 0;
	return arena;
}

/// @brief Allocate memory from the arena.
/// @param arena Pointer to the arena to allocate from.
/// @param size Size of the memory to allocate in bytes.
/// @param alignment Alignment requirement for the allocation.
/// @return Pointer to the allocated memory.
static void *arena_alloc(arena_t *arena, uint64_t size, uint64_t alignment) {
	arena_t *current = arena->current;
	uint64_t aligned_offset = (current->offset + (alignment - 1)) & ~(alignment - 1);

	if (aligned_offset + size > current->size) {
		uint64_t new_size = arena->size;
		if (size + ARENA_HEADER_SIZE > new_size)
			new_size = size + ARENA_HEADER_SIZE;
		arena_t *new_arena = arena_init(new_size);
		uint64_t off = (ARENA_HEADER_SIZE + (alignment - 1)) & ~(alignment - 1);
		NG_ASSERT(off + size <= new_arena->size);
		new_arena->base_offset = current->base_offset + current->size;
		new_arena->prev = current;
		new_arena->offset = off + size;
		arena->current = new_arena;
		return new_arena->memory + off;
	}
	current->offset = aligned_offset + size;
	return current->memory + aligned_offset;
}

/// @brief Get the current position in the arena.
/// @param arena Pointer to the arena.
/// @return Current position as a 64-bit unsigned integer.
static uint64_t arena_pos(arena_t *arena) {
	arena_t *current = arena->current;
	uint64_t pos = current->base_offset + current->offset;
	return pos;
}

/// @brief Restore the arena to a previous position.
/// @param arena Pointer to the arena.
/// @param pos Position to restore to.
static void arena_restore(arena_t *arena, uint64_t pos) {
	uint64_t big_pos = NG_MAX(ARENA_HEADER_SIZE, pos);
	arena_t *current = arena->current;
	for (arena_t *prev = 0; current->base_offset >= big_pos; current = prev) {
		prev = current->prev;
		arena_os_release(current, current->size + ARENA_HEADER_SIZE);
	}
	arena->current = current;
	uint64_t new_offset = big_pos - current->base_offset;
	NG_ASSERT(new_offset <= current->offset);
	memset(current->memory + new_offset, 0, current->offset - new_offset);
	current->offset = new_offset;
}

/// @brief Reset the arena, making all previously allocated memory available again.
/// @param arena Pointer to the arena to reset.
static void arena_reset(arena_t *arena) { arena_restore(arena, ARENA_HEADER_SIZE); }

/// @brief Allocate a single object from the arena.
#define ARENA_ALLOC(arena, type) (type *)arena_alloc(arena, sizeof(type), AlignOf(type))
#define ARENA_ZALLOC(arena, type) (type *)memset(arena_alloc(arena, sizeof(type), AlignOf(type)), 0, sizeof(type))
/// @brief Allocate an array from the arena.
#define ARENA_ALLOC_ARRAY(arena, type, count) (type *)arena_alloc(arena, sizeof(type) * (count), AlignOf(type))
/// @brief Allocate and zero-initialize an array from the arena.
#define ARENA_ZALLOC_ARRAY(arena, type, count) (type *)memset(arena_alloc(arena, sizeof(type) * (count), AlignOf(type)), 0, sizeof(type) * (count))