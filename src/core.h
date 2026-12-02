/// @file core.h
/// @brief Core definitions and utilities.

/// @brief Some useful constants.
/// PI constant
#ifndef M_PI
#define M_PI 3.14159265358979323846 /* pi */
#endif

#ifndef NG_ASSERT
#include <assert.h>
#define NG_ASSERT(c) assert(c)
#endif

#ifndef NG_STATIC_ASSERT
#define NG_STATIC_ASSERT3(cond, msg) typedef char static_assertion_##msg[(!!(cond)) * 2 - 1]
#define NG_STATIC_ASSERT2(cond, line) NG_STATIC_ASSERT3(cond, static_assertion_at_line_##line)
#define NG_STATIC_ASSERT1(cond, line) NG_STATIC_ASSERT2(cond, line)
#define NG_STATIC_ASSERT(cond) NG_STATIC_ASSERT1(cond, __LINE__)
#endif

const float flt_max = 3.40282347e+38F;
const float flt_min = -3.40282347e+38F;

/// @brief Get the number of elements in a static array.
#define NG_ARRAY_SIZE(a) (sizeof(a) / sizeof((a)[0]))
/// @brief Get the maximum of two values.
#define NG_MAX(a, b) ((a) > (b) ? (a) : (b))
/// @brief Get the minimum of two values.
#define NG_MIN(a, b) ((a) < (b) ? (a) : (b))
/// @brief Swap the byte order of a 32-bit integer.
#define NG_SWAP32(a) ((((a) >> 24) & 0xff) | (((a) >> 8) & 0xff00) | (((a) & 0xff00) << 8) | (((a) & 0xff) << 24))
/// @brief Clamp a value between a minimum and maximum.
#define NG_CLAMP(v, min, max) (NG_MAX(NG_MIN(v, max), min))
#define ng_swap(Type, a, b) \
	do {                    \
		Type tmp = (a);     \
		(a) = (b);          \
		(b) = tmp;          \
	} while (0)
#define NG_TEST_BIT(var, pos) ((var) & (1 << (pos)))
#define NG_SET_BIT(var, pos) ((var) |= (1 << (pos)))
#define NG_CLEAR_BIT(var, pos) ((var) &= ~(1 << (pos)))

/// @brief Convert kilobytes to bytes.
#define KB(n) (((uint64_t)(n)) << 10)
/// @brief Convert megabytes to bytes.
#define MB(n) (((uint64_t)(n)) << 20)
/// @brief Convert gigabytes to bytes.
#define GB(n) (((uint64_t)(n)) << 30)
/// @brief Convert terabytes to bytes.
#define TB(n) (((uint64_t)(n)) << 40)

/// @brief Get the alignment of a type.
#if _MSC_VER
#define AlignOf(T) __alignof(T)
#elif __clang__
#define AlignOf(T) __alignof(T)
#elif defined(__GNUC__) || defined(__GNUG__)
#define AlignOf(T) __alignof__(T)
#else
#error AlignOf not defined for this compiler.
#endif

NG_STATIC_ASSERT(sizeof(uint8_t) == sizeof(int8_t));
NG_STATIC_ASSERT(sizeof(uint16_t) == sizeof(int16_t));
NG_STATIC_ASSERT(sizeof(uint32_t) == sizeof(int32_t));
NG_STATIC_ASSERT(sizeof(uint64_t) == sizeof(int64_t));

NG_STATIC_ASSERT(sizeof(uint8_t) == 1);
NG_STATIC_ASSERT(sizeof(uint16_t) == 2);
NG_STATIC_ASSERT(sizeof(uint32_t) == 4);
NG_STATIC_ASSERT(sizeof(uint64_t) == 8);

#define NS_IN_SEC 1000000000LL
#define timespec_diff_ns(x, y) \
	(int64_t)((((x).tv_sec - (y).tv_sec) * NS_IN_SEC) + (x).tv_nsec - (y).tv_nsec)

// With NG_DEBUG, logs how much the main arena grew during `call`; otherwise just runs it.
#ifdef NG_DEBUG
#define PHASE(name, call)                                                                      \
	do {                                                                                       \
		int64_t p0_ = (int64_t)arena_pos(state->arena);                                        \
		call;                                                                                  \
		int64_t d_ = (int64_t)arena_pos(state->arena) - p0_;                                   \
		if (d_ != 0) {                                                                         \
			char buf[64];                                                                      \
			ng_string_t size_str = str_format_size(buf, 64, (uint64_t)d_);                     \
			fprintf(stderr, "[arena] %-22s +%.*s\n", name, (int)size_str.size, size_str.data); \
		}                                                                                      \
	} while (0)
#else
#define PHASE(name, call) call
#endif
