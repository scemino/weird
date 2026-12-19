// Conservative mark & sweep heap for the objects referenced by ng_value_t
// (strings, arrays, dictionaries, rects, quads).
//
// The heap is one reserved region split in 64 KB pages. A page holds blocks of a single
// power-of-two size (32 B .. 32 KB, one free list per size); bigger objects take a span of
// whole pages. Every block starts with an 8-byte header.
//
// Collection happens at a safe point (start of a frame, nothing native is running):
// the caller marks the roots with gc_mark_range (any word that points inside a live
// block keeps it alive, interior pointers included), then calls gc_finish.

#define GC_PAGE_SHIFT 16
#define GC_PAGE_SIZE (1u << GC_PAGE_SHIFT)
#define GC_MAX_PAGES 16384 // 1 GB of address space
#define GC_MIN_BLOCK 32
#define GC_CLASSES 11 // 32 B .. 32 KB
#define GC_MAX_SMALL (GC_MIN_BLOCK << (GC_CLASSES - 1))
#define GC_STACK_SIZE (4u << 20)
#ifndef GC_MIN_THRESHOLD
#define GC_MIN_THRESHOLD MB(64)
#endif

typedef enum gc_kind_t {
	GC_ATOMIC, // no pointers inside (string bytes, rect, quad)
	GC_SCAN,   // may contain pointers
	GC_DICT,   // like GC_SCAN, plus the entries of the (malloc'd) hash map
} gc_kind_t;

typedef struct gc_hdr_t {
	uint8_t kind;
	uint8_t mark; // 0 white, 1 grey, 2 black
	uint8_t used;
	uint32_t size; // payload size
} gc_hdr_t;

typedef struct gc_t {
	uint8_t *base;
	uint32_t pages;                // pages handed out so far
	uint32_t block[GC_MAX_PAGES];  // block size of the page, 0 when free
	uint32_t head[GC_MAX_PAGES];   // first page of the span; for a free span head: next free span + 1
	uint32_t npages[GC_MAX_PAGES]; // span length, valid on span heads
	void *free_list[GC_CLASSES];
	uint32_t free_span; // first free span + 1
	gc_hdr_t **stack;
	uint32_t top;
	uint8_t overflow;
	uint64_t allocated; // bytes allocated since the last collection
	uint64_t live;      // bytes reachable after the last collection
	uint64_t collections;
	uint64_t threshold;
} gc_t;

static gc_t gc;

static uint32_t gc_pages_alloc(uint32_t n) {
	uint32_t *link = &gc.free_span;
	while (*link) {
		uint32_t p = *link - 1;
		if (gc.npages[p] >= n) {
			if (gc.npages[p] > n) { // keep the remainder as a free span
				uint32_t r = p + n;
				gc.npages[r] = gc.npages[p] - n;
				gc.head[r] = gc.head[p];
				*link = r + 1;
			} else {
				*link = gc.head[p];
			}
			return p;
		}
		link = &gc.head[p];
	}
	NG_ASSERT(gc.pages + n <= GC_MAX_PAGES && "GC heap exhausted");
	uint32_t p = gc.pages;
	gc.pages += n;
	return p;
}

static void gc_init(void) {
	gc.base = (uint8_t *)arena_os_reserve((uint64_t)GC_MAX_PAGES << GC_PAGE_SHIFT);
	gc.stack = (gc_hdr_t **)arena_os_reserve(GC_STACK_SIZE * sizeof(gc_hdr_t *));
	NG_ASSERT(gc.base && gc.stack && "Failed to reserve the GC heap");
	gc.threshold = GC_MIN_THRESHOLD;
}

static void gc_carve(uint32_t c) {
	uint32_t bs = GC_MIN_BLOCK << c;
	uint32_t p = gc_pages_alloc(1);
	gc.block[p] = bs;
	gc.head[p] = p;
	gc.npages[p] = 1;
	uint8_t *page = gc.base + ((uint64_t)p << GC_PAGE_SHIFT);
	for (uint32_t off = 0; off + bs <= GC_PAGE_SIZE; off += bs) {
		gc_hdr_t *h = (gc_hdr_t *)(page + off);
		h->used = 0;
		h->mark = 0;
		*(void **)(h + 1) = gc.free_list[c];
		gc.free_list[c] = h;
	}
}

/// @brief Allocate a zeroed object. Its memory is reclaimed once it is unreachable.
static void *gc_alloc(gc_kind_t kind, uint64_t size) {
	if (!gc.base)
		gc_init();
	uint64_t need = size + sizeof(gc_hdr_t);
	gc_hdr_t *h;
	if (need > GC_MAX_SMALL) {
		uint32_t n = (uint32_t)((need + GC_PAGE_SIZE - 1) >> GC_PAGE_SHIFT);
		uint32_t p = gc_pages_alloc(n);
		for (uint32_t i = 0; i < n; i++) {
			gc.block[p + i] = n << GC_PAGE_SHIFT;
			gc.head[p + i] = p;
		}
		gc.npages[p] = n;
		h = (gc_hdr_t *)(gc.base + ((uint64_t)p << GC_PAGE_SHIFT));
		gc.allocated += (uint64_t)n << GC_PAGE_SHIFT;
	} else {
		uint32_t c = 0, bs = GC_MIN_BLOCK;
		while (bs < need) {
			bs <<= 1;
			c++;
		}
		if (!gc.free_list[c])
			gc_carve(c);
		h = (gc_hdr_t *)gc.free_list[c];
		gc.free_list[c] = *(void **)(h + 1);
		gc.allocated += bs;
	}
	h->kind = kind;
	h->mark = 0;
	h->used = 1;
	h->size = (uint32_t)size;
	memset(h + 1, 0, size);
	return h + 1;
}

static uint8_t gc_wanted(void) { return gc.allocated > gc.threshold; }

/// Returns the live block containing the address, or 0.
static gc_hdr_t *gc_find(uintptr_t w) {
	uintptr_t base = (uintptr_t)gc.base;
	if (!gc.base || w < base || w >= base + ((uintptr_t)gc.pages << GC_PAGE_SHIFT))
		return 0;
	uint32_t p = (uint32_t)((w - base) >> GC_PAGE_SHIFT);
	uint32_t bs = gc.block[p];
	if (!bs)
		return 0;
	uintptr_t start = base + ((uintptr_t)gc.head[p] << GC_PAGE_SHIFT);
	gc_hdr_t *h = (gc_hdr_t *)(bs <= GC_MAX_SMALL ? start + (w - start) / bs * bs : start);
	return h->used ? h : 0;
}

static void gc_push(gc_hdr_t *h) {
	if (gc.top < GC_STACK_SIZE)
		gc.stack[gc.top++] = h;
	else
		gc.overflow = 1; // the block stays grey, gc_rescan picks it up
}

static void gc_mark_ptr(uintptr_t w) {
	gc_hdr_t *h = gc_find(w);
	if (!h || h->mark)
		return;
	if (h->kind == GC_ATOMIC) {
		h->mark = 2;
		return;
	}
	h->mark = 1;
	gc_push(h);
}

/// @brief Mark every block referenced by a word of [begin, end).
static void gc_mark_range(const void *begin, const void *end) {
	uintptr_t *p = (uintptr_t *)(((uintptr_t)begin + 7) & ~(uintptr_t)7);
	for (; (const uint8_t *)(p + 1) <= (const uint8_t *)end; p++)
		gc_mark_ptr(*p);
}

// The entries of a dictionary's hash map are malloc'd: mark them explicitly.
static void gc_mark_dict_map(const ng_dictionary_t *d) {
	if (d->map)
		gc_mark_range(d->map - 1, d->map + ng_shlenu(d->map)); // entry -1 is the hash map scratch slot
}

static void gc_scan(gc_hdr_t *h) {
	h->mark = 2;
	uint8_t *payload = (uint8_t *)(h + 1);
	gc_mark_range(payload, payload + h->size);
	if (h->kind == GC_DICT)
		gc_mark_dict_map((ng_dictionary_t *)payload);
}

static void gc_drain(void) {
	while (gc.top)
		gc_scan(gc.stack[--gc.top]);
}

// After a mark stack overflow: grey blocks are found again by walking the heap.
static void gc_rescan(void) {
	for (uint32_t p = 0; p < gc.pages;) {
		uint32_t bs = gc.block[p];
		uint8_t *page = gc.base + ((uint64_t)p << GC_PAGE_SHIFT);
		if (!bs) {
			p += gc.npages[p];
		} else if (bs <= GC_MAX_SMALL) {
			for (uint32_t off = 0; off + bs <= GC_PAGE_SIZE; off += bs) {
				gc_hdr_t *h = (gc_hdr_t *)(page + off);
				if (h->used && h->mark == 1)
					gc_push(h);
				if (gc.top == GC_STACK_SIZE) // drain early, the walk continues afterwards
					gc_drain();
			}
			p++;
		} else {
			if (((gc_hdr_t *)page)->mark == 1)
				gc_push((gc_hdr_t *)page);
			p += gc.npages[p];
		}
	}
	gc_drain();
}

static void gc_release_block(gc_hdr_t *h) {
	if (h->kind == GC_DICT)
		ng_shfree(((ng_dictionary_t *)(h + 1))->map);
	h->used = 0;
}

/// Frees what is unmarked, rebuilds the free lists and returns the live bytes.
static uint64_t gc_sweep(void) {
	memset(gc.free_list, 0, sizeof(gc.free_list));
	uint32_t *tail = &gc.free_span;
	*tail = 0;
	uint32_t run = 0, run_len = 0;
	uint64_t live = 0;

	for (uint32_t p = 0; p < gc.pages;) {
		uint32_t bs = gc.block[p];
		uint32_t n = 1;
		uint8_t is_free = 0;
		uint8_t *page = gc.base + ((uint64_t)p << GC_PAGE_SHIFT);
		if (!bs) {
			n = gc.npages[p];
			is_free = 1;
		} else if (bs <= GC_MAX_SMALL) {
			uint32_t alive = 0;
			for (uint32_t off = 0; off + bs <= GC_PAGE_SIZE; off += bs) {
				gc_hdr_t *h = (gc_hdr_t *)(page + off);
				if (!h->used)
					continue;
				if (h->mark) {
					h->mark = 0;
					alive++;
				} else {
					gc_release_block(h);
				}
			}
			live += (uint64_t)alive * bs;
			is_free = !alive;
			if (alive) {
				uint32_t c = 0;
				while ((GC_MIN_BLOCK << c) < bs)
					c++;
				for (uint32_t off = 0; off + bs <= GC_PAGE_SIZE; off += bs) {
					gc_hdr_t *h = (gc_hdr_t *)(page + off);
					if (!h->used) {
						*(void **)(h + 1) = gc.free_list[c];
						gc.free_list[c] = h;
					}
				}
			}
		} else {
			gc_hdr_t *h = (gc_hdr_t *)page;
			n = gc.npages[p];
			if (h->mark) {
				h->mark = 0;
				live += (uint64_t)n << GC_PAGE_SHIFT;
			} else {
				gc_release_block(h);
				is_free = 1;
			}
		}

		if (is_free) {
			// The span holds no live data and no free-list links (those live in
			// partially used pages): let the OS drop its pages instead of keeping
			// the high-water mark resident. Small spans are kept for cheap reuse.
			if (((uint64_t)n << GC_PAGE_SHIFT) >= MB(1))
				arena_os_discard(gc.base + ((uint64_t)p << GC_PAGE_SHIFT), (uint64_t)n << GC_PAGE_SHIFT);
			if (!run_len)
				run = p;
			run_len += n;
			for (uint32_t i = 0; i < n; i++)
				gc.block[p + i] = 0;
		} else if (run_len) {
			gc.npages[run] = run_len;
			*tail = run + 1;
			tail = &gc.head[run];
			*tail = 0;
			run_len = 0;
		}
		p += n;
	}
	if (run_len) // trailing free pages go back to the bump area
		gc.pages = run;
	return live;
}

/// @brief Finish a collection once the roots are marked: trace, sweep and set the next trigger.
static void gc_finish(void) {
	gc_drain();
	while (gc.overflow) {
		gc.overflow = 0;
		gc_rescan();
	}
	uint64_t live = gc_sweep();
	gc.live = live;
	gc.collections++;
	gc.allocated = 0;
	gc.threshold = NG_MAX((uint64_t)GC_MIN_THRESHOLD, live);
}
