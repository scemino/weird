/// @file core.h
/// @brief Core definitions and utilities.

/// @brief Some useful constants.
/// PI constant
#ifndef M_PI
#define M_PI		3.14159265358979323846	/* pi */
#endif

#ifndef NG_ASSERT
    #include <assert.h>
    #define NG_ASSERT(c) assert(c)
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
