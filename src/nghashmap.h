// This a copy of stb_ds.h but with ng_string_t
#ifndef INCLUDE_NG_DS_H
#define INCLUDE_NG_DS_H

#ifndef NG_NO_SHORT_NAMES
#define arrlen      ng_arrlen
#define arrlenu     ng_arrlenu
#define arrput      ng_arrput
#define arrpush     ng_arrput
#define arrpop      ng_arrpop
#define arrfree     ng_arrfree
#define arraddn     ng_arraddn // deprecated, use one of the following instead:
#define arraddnptr  ng_arraddnptr
#define arraddnindex ng_arraddnindex
#define arrsetlen   ng_arrsetlen
#define arrlast     ng_arrlast
#define arrins      ng_arrins
#define arrinsn     ng_arrinsn
#define arrdel      ng_arrdel
#define arrdeln     ng_arrdeln
#define arrdelswap  ng_arrdelswap
#define arrcap      ng_arrcap
#define arrsetcap   ng_arrsetcap

#define hmput       ng_hmput
#define hmputs      ng_hmputs
#define hmget       ng_hmget
#define hmget_ts    ng_hmget_ts
#define hmgets      ng_hmgets
#define hmgetp      ng_hmgetp
#define hmgetp_ts   ng_hmgetp_ts
#define hmgetp_null ng_hmgetp_null
#define hmgeti      ng_hmgeti
#define hmgeti_ts   ng_hmgeti_ts
#define hmdel       ng_hmdel
#define hmlen       ng_hmlen
#define hmlenu      ng_hmlenu
#define hmfree      ng_hmfree
#define hmdefault   ng_hmdefault
#define hmdefaults  ng_hmdefaults

#define shput       ng_shput
#define shputi      ng_shputi
#define shputs      ng_shputs
#define shget       ng_shget
#define shgeti      ng_shgeti
#define shgets      ng_shgets
#define shgetp      ng_shgetp
#define shgetp_null ng_shgetp_null
#define shdel       ng_shdel
#define shlen       ng_shlen
#define shlenu      ng_shlenu
#define shfree      ng_shfree
#define shdefault   ng_shdefault
#define shdefaults  ng_shdefaults
#define sh_new_arena  ng_sh_new_arena
#define sh_new_strdup ng_sh_new_strdup

#define stralloc    ng_stralloc
#define strreset    ng_strreset
#endif

#if defined(NG_REALLOC) && !defined(NG_FREE) || !defined(NG_REALLOC) && defined(NG_FREE)
#error "You must define both NG_REALLOC and NG_FREE, or neither."
#endif
#if !defined(NG_REALLOC) && !defined(NG_FREE)
#include <stdlib.h>
#define NG_REALLOC(c,p,s) realloc(p,s)
#define NG_FREE(c,p)      free(p)
#endif

#ifdef _MSC_VER
#define NG_NOTUSED(v)  (void)(v)
#else
#define NG_NOTUSED(v)  (void)sizeof(v)
#endif

#ifdef __cplusplus
extern "C" {
#endif

// for security against attackers, seed the library with a random number, at least time() but stronger is better
extern void ng_rand_seed(size_t seed);

// these are the hash functions used internally if you want to test them or use them for other purposes
extern size_t ng_hash_bytes(void *p, size_t len, size_t seed);
extern size_t ng_hash_string(ng_string_t str, size_t seed);

// this is a simple string arena allocator, initialize with e.g. 'ng_string_arena my_arena={0}'.
typedef struct ng_string_arena ng_string_arena;
extern char * ng_stralloc(ng_string_arena *a, char *str);
extern void   ng_strreset(ng_string_arena *a);

// have to #define NG_UNIT_TESTS to call this
extern void ng_unit_tests(void);

///////////////
//
// Everything below here is implementation details
//

extern void * ng_arrgrowf(void *a, size_t elemsize, size_t addlen, size_t min_cap);
extern void   ng_arrfreef(void *a);
extern void   ng_hmfree_func(void *p, size_t elemsize);
extern void * ng_hmget_key(void *a, size_t elemsize, void *key, size_t keysize, int mode);
extern void * ng_hmget_key_ts(void *a, size_t elemsize, void *key, size_t keysize, ptrdiff_t *temp, int mode);
extern void * ng_hmput_default(void *a, size_t elemsize);
extern void * ng_hmput_key(void *a, size_t elemsize, void *key, size_t keysize, int mode);
extern void * ng_hmdel_key(void *a, size_t elemsize, void *key, size_t keysize, size_t keyoffset, int mode);
extern void * ng_shmode_func(size_t elemsize, int mode);

#ifdef __cplusplus
}
#endif

#if defined(__GNUC__) || defined(__clang__)
#define NG_HAS_TYPEOF
#ifdef __cplusplus
//#define NG_HAS_LITERAL_ARRAY  // this is currently broken for clang
#endif
#endif

#if !defined(__cplusplus)
#if defined(__STDC_VERSION__) && __STDC_VERSION__ >= 199901L
#define NG_HAS_LITERAL_ARRAY
#endif
#endif

// this macro takes the address of the argument, but on gcc/clang can accept rvalues
#if defined(NG_HAS_LITERAL_ARRAY) && defined(NG_HAS_TYPEOF)
  #if __clang__
  #define NG_ADDRESSOF(typevar, value)     ((__typeof__(typevar)[1]){value}) // literal array decays to pointer to value
  #else
  #define NG_ADDRESSOF(typevar, value)     ((typeof(typevar)[1]){value}) // literal array decays to pointer to value
  #endif
#else
#define NG_ADDRESSOF(typevar, value)     &(value)
#endif

#define NG_OFFSETOF(var,field)           ((char *) &(var)->field - (char *) (var))

#define ng_header(t)  ((ng_array_header *) (t) - 1)
#define ng_temp(t)    ng_header(t)->temp
#define ng_temp_key(t) (*(ng_string_t *) ng_header(t)->hash_table)

#define ng_arrsetcap(a,n)   (ng_arrgrow(a,0,n))
#define ng_arrsetlen(a,n)   ((ng_arrcap(a) < (size_t) (n) ? ng_arrsetcap((a),(size_t)(n)),0 : 0), (a) ? ng_header(a)->length = (size_t) (n) : 0)
#define ng_arrcap(a)        ((a) ? ng_header(a)->capacity : 0)
#define ng_arrlen(a)        ((a) ? (ptrdiff_t) ng_header(a)->length : 0)
#define ng_arrlenu(a)       ((a) ?             ng_header(a)->length : 0)
#define ng_arrput(a,v)      (ng_arrmaybegrow(a,1), (a)[ng_header(a)->length++] = (v))
#define ng_arrpush          ng_arrput  // synonym
#define ng_arrpop(a)        (ng_header(a)->length--, (a)[ng_header(a)->length])
#define ng_arraddn(a,n)     ((void)(ng_arraddnindex(a, n)))    // deprecated, use one of the following instead:
#define ng_arraddnptr(a,n)  (ng_arrmaybegrow(a,n), (n) ? (ng_header(a)->length += (n), &(a)[ng_header(a)->length-(n)]) : (a))
#define ng_arraddnindex(a,n)(ng_arrmaybegrow(a,n), (n) ? (ng_header(a)->length += (n), ng_header(a)->length-(n)) : ng_arrlen(a))
#define ng_arraddnoff       ng_arraddnindex
#define ng_arrlast(a)       ((a)[ng_header(a)->length-1])
#define ng_arrfree(a)       ((void) ((a) ? NG_FREE(NULL,ng_header(a)) : (void)0), (a)=NULL)
#define ng_arrdel(a,i)      ng_arrdeln(a,i,1)
#define ng_arrdeln(a,i,n)   (memmove(&(a)[i], &(a)[(i)+(n)], sizeof *(a) * (ng_header(a)->length-(n)-(i))), ng_header(a)->length -= (n))
#define ng_arrdelswap(a,i)  ((a)[i] = ng_arrlast(a), ng_header(a)->length -= 1)
#define ng_arrinsn(a,i,n)   (ng_arraddn((a),(n)), memmove(&(a)[(i)+(n)], &(a)[i], sizeof *(a) * (ng_header(a)->length-(n)-(i))))
#define ng_arrins(a,i,v)    (ng_arrinsn((a),(i),1), (a)[i]=(v))

#define ng_arrmaybegrow(a,n)  ((!(a) || ng_header(a)->length + (n) > ng_header(a)->capacity) \
                                  ? (ng_arrgrow(a,n,0),0) : 0)

#define ng_arrgrow(a,b,c)   ((a) = ng_arrgrowf_wrapper((a), sizeof *(a), (b), (c)))

#define ng_hmput(t, k, v) \
    ((t) = ng_hmput_key_wrapper((t), sizeof *(t), (void*) NG_ADDRESSOF((t)->key, (k)), sizeof (t)->key, 0),   \
     (t)[ng_temp((t)-1)].key = (k),    \
     (t)[ng_temp((t)-1)].value = (v))

#define ng_hmputs(t, s) \
    ((t) = ng_hmput_key_wrapper((t), sizeof *(t), &(s).key, sizeof (s).key, NG_HM_BINARY), \
     (t)[ng_temp((t)-1)] = (s))

#define ng_hmgeti(t,k) \
    ((t) = ng_hmget_key_wrapper((t), sizeof *(t), (void*) NG_ADDRESSOF((t)->key, (k)), sizeof (t)->key, NG_HM_BINARY), \
      ng_temp((t)-1))

#define ng_hmgeti_ts(t,k,temp) \
    ((t) = ng_hmget_key_ts_wrapper((t), sizeof *(t), (void*) NG_ADDRESSOF((t)->key, (k)), sizeof (t)->key, &(temp), NG_HM_BINARY), \
      (temp))

#define ng_hmgetp(t, k) \
    ((void) ng_hmgeti(t,k), &(t)[ng_temp((t)-1)])

#define ng_hmgetp_ts(t, k, temp) \
    ((void) ng_hmgeti_ts(t,k,temp), &(t)[temp])

#define ng_hmdel(t,k) \
    (((t) = ng_hmdel_key_wrapper((t),sizeof *(t), (void*) NG_ADDRESSOF((t)->key, (k)), sizeof (t)->key, NG_OFFSETOF((t),key), NG_HM_BINARY)),(t)?ng_temp((t)-1):0)

#define ng_hmdefault(t, v) \
    ((t) = ng_hmput_default_wrapper((t), sizeof *(t)), (t)[-1].value = (v))

#define ng_hmdefaults(t, s) \
    ((t) = ng_hmput_default_wrapper((t), sizeof *(t)), (t)[-1] = (s))

#define ng_hmfree(p)        \
    ((void) ((p) != NULL ? ng_hmfree_func((p)-1,sizeof*(p)),0 : 0),(p)=NULL)

#define ng_hmgets(t, k)    (*ng_hmgetp(t,k))
#define ng_hmget(t, k)     (ng_hmgetp(t,k)->value)
#define ng_hmget_ts(t, k, temp)  (ng_hmgetp_ts(t,k,temp)->value)
#define ng_hmlen(t)        ((t) ? (ptrdiff_t) ng_header((t)-1)->length-1 : 0)
#define ng_hmlenu(t)       ((t) ?             ng_header((t)-1)->length-1 : 0)
#define ng_hmgetp_null(t,k)  (ng_hmgeti(t,k) == -1 ? NULL : &(t)[ng_temp((t)-1)])

#define ng_shput(t, k, v) \
    ((t) = ng_hmput_key_wrapper((t), sizeof *(t), (void*) (&k), sizeof (t)->key, NG_HM_STRING),   \
     (t)[ng_temp((t)-1)].value = (v))

#define ng_shputi(t, k, v) \
    ((t) = ng_hmput_key_wrapper((t), sizeof *(t), (void*) (&k), sizeof (t)->key, NG_HM_STRING),   \
     (t)[ng_temp((t)-1)].value = (v), ng_temp((t)-1))

#define ng_shputs(t, s) \
    ((t) = ng_hmput_key_wrapper((t), sizeof *(t), (void*) &(s).key, sizeof (s).key, NG_HM_STRING), \
     (t)[ng_temp((t)-1)] = (s), \
     (t)[ng_temp((t)-1)].key = ng_temp_key((t)-1)) // above line overwrites whole structure, so must rewrite key here if it was allocated internally

#define ng_pshput(t, p) \
    ((t) = ng_hmput_key_wrapper((t), sizeof *(t), (void*) &(p)->key, sizeof (p)->key, NG_HM_PTR_TO_STRING), \
     (t)[ng_temp((t)-1)] = (p))

#define ng_shgeti(t,k) \
     ((t) = ng_hmget_key_wrapper((t), sizeof *(t), (void*) (&k), sizeof (t)->key, NG_HM_STRING), \
      ng_temp((t)-1))

#define ng_pshgeti(t,k) \
     ((t) = ng_hmget_key_wrapper((t), sizeof *(t), (void*) (&k), sizeof (*(t))->key, NG_HM_PTR_TO_STRING), \
      ng_temp((t)-1))

#define ng_shgetp(t, k) \
    ((void) ng_shgeti(t,k), &(t)[ng_temp((t)-1)])

#define ng_pshget(t, k) \
    ((void) ng_pshgeti(t,k), (t)[ng_temp((t)-1)])

#define ng_shdel(t,k) \
    (((t) = ng_hmdel_key_wrapper((t),sizeof *(t), (void*) (&k), sizeof (t)->key, NG_OFFSETOF((t),key), NG_HM_STRING)),(t)?ng_temp((t)-1):0)
#define ng_pshdel(t,k) \
    (((t) = ng_hmdel_key_wrapper((t),sizeof *(t), (void*) (&k), sizeof (*(t))->key, NG_OFFSETOF(*(t),key), NG_HM_PTR_TO_STRING)),(t)?ng_temp((t)-1):0)

#define ng_sh_new_arena(t)  \
    ((t) = ng_shmode_func_wrapper(t, sizeof *(t), NG_SH_ARENA))
#define ng_sh_new_strdup(t) \
    ((t) = ng_shmode_func_wrapper(t, sizeof *(t), NG_SH_STRDUP))

#define ng_shdefault(t, v)  ng_hmdefault(t,v)
#define ng_shdefaults(t, s) ng_hmdefaults(t,s)

#define ng_shfree       ng_hmfree
#define ng_shlenu       ng_hmlenu

#define ng_shgets(t, k) (*ng_shgetp(t,k))
#define ng_shget(t, k)  (ng_shgetp(t,k)->value)
#define ng_shgetp_null(t,k)  (ng_shgeti(t,k) == -1 ? NULL : &(t)[ng_temp((t)-1)])
#define ng_shlen        ng_hmlen

typedef struct
{
  size_t      length;
  size_t      capacity;
  void      * hash_table;
  ptrdiff_t   temp;
} ng_array_header;

typedef struct ng_string_block
{
  struct ng_string_block *next;
  char storage[8];
} ng_string_block;

struct ng_string_arena
{
  ng_string_block *storage;
  size_t remaining;
  unsigned char block;
  unsigned char mode;  // this isn't used by the string arena itself
};

#define NG_HM_BINARY         0
#define NG_HM_STRING         1

enum
{
   NG_SH_NONE,
   NG_SH_DEFAULT,
   NG_SH_STRDUP,
   NG_SH_ARENA
};

#ifdef __cplusplus
// in C we use implicit assignment from these void*-returning functions to T*.
// in C++ these templates make the same code work
template<class T> static T * ng_arrgrowf_wrapper(T *a, size_t elemsize, size_t addlen, size_t min_cap) {
  return (T*)ng_arrgrowf((void *)a, elemsize, addlen, min_cap);
}
template<class T> static T * ng_hmget_key_wrapper(T *a, size_t elemsize, void *key, size_t keysize, int mode) {
  return (T*)ng_hmget_key((void*)a, elemsize, key, keysize, mode);
}
template<class T> static T * ng_hmget_key_ts_wrapper(T *a, size_t elemsize, void *key, size_t keysize, ptrdiff_t *temp, int mode) {
  return (T*)ng_hmget_key_ts((void*)a, elemsize, key, keysize, temp, mode);
}
template<class T> static T * ng_hmput_default_wrapper(T *a, size_t elemsize) {
  return (T*)ng_hmput_default((void *)a, elemsize);
}
template<class T> static T * ng_hmput_key_wrapper(T *a, size_t elemsize, void *key, size_t keysize, int mode) {
  return (T*)ng_hmput_key((void*)a, elemsize, key, keysize, mode);
}
template<class T> static T * ng_hmdel_key_wrapper(T *a, size_t elemsize, void *key, size_t keysize, size_t keyoffset, int mode){
  return (T*)ng_hmdel_key((void*)a, elemsize, key, keysize, keyoffset, mode);
}
template<class T> static T * ng_shmode_func_wrapper(T *, size_t elemsize, int mode) {
  return (T*)ng_shmode_func(elemsize, mode);
}
#else
#define ng_arrgrowf_wrapper            ng_arrgrowf
#define ng_hmget_key_wrapper           ng_hmget_key
#define ng_hmget_key_ts_wrapper        ng_hmget_key_ts
#define ng_hmput_default_wrapper       ng_hmput_default
#define ng_hmput_key_wrapper           ng_hmput_key
#define ng_hmdel_key_wrapper           ng_hmdel_key
#define ng_shmode_func_wrapper(t,e,m)  ng_shmode_func(e,m)
#endif

#endif // INCLUDE_STB_DS_H


//////////////////////////////////////////////////////////////////////////////
//
//   IMPLEMENTATION
//

#ifdef NG_DS_IMPLEMENTATION
#include <assert.h>
#include <string.h>

#ifndef NG_ASSERT
#define NG_ASSERT_WAS_UNDEFINED
#define NG_ASSERT(x)   ((void) 0)
#endif

#ifdef NG_STATISTICS
#define NG_STATS(x)   x
size_t ng_array_grow;
size_t ng_hash_grow;
size_t ng_hash_shrink;
size_t ng_hash_rebuild;
size_t ng_hash_probes;
size_t ng_hash_alloc;
size_t ng_rehash_probes;
size_t ng_rehash_items;
#else
#define NG_STATS(x)
#endif

//
// ng_arr implementation
//

//int *prev_allocs[65536];
//int num_prev;

void *ng_arrgrowf(void *a, size_t elemsize, size_t addlen, size_t min_cap)
{
  ng_array_header temp={0}; // force debugging
  void *b;
  size_t min_len = ng_arrlen(a) + addlen;
  (void) sizeof(temp);

  // compute the minimum capacity needed
  if (min_len > min_cap)
    min_cap = min_len;

  if (min_cap <= ng_arrcap(a))
    return a;

  // increase needed capacity to guarantee O(1) amortized
  if (min_cap < 2 * ng_arrcap(a))
    min_cap = 2 * ng_arrcap(a);
  else if (min_cap < 4)
    min_cap = 4;

  //if (num_prev < 65536) if (a) prev_allocs[num_prev++] = (int *) ((char *) a+1);
  //if (num_prev == 2201)
  //  num_prev = num_prev;
  b = NG_REALLOC(NULL, (a) ? ng_header(a) : 0, elemsize * min_cap + sizeof(ng_array_header));
  //if (num_prev < 65536) prev_allocs[num_prev++] = (int *) (char *) b;
  b = (char *) b + sizeof(ng_array_header);
  if (a == NULL) {
    ng_header(b)->length = 0;
    ng_header(b)->hash_table = 0;
    ng_header(b)->temp = 0;
  } else {
    NG_STATS(++ng_array_grow);
  }
  ng_header(b)->capacity = min_cap;

  return b;
}

void ng_arrfreef(void *a)
{
  NG_FREE(NULL, ng_header(a));
}

//
// ng_hm hash table implementation
//

#ifdef NG_INTERNAL_SMALL_BUCKET
#define NG_BUCKET_LENGTH      4
#else
#define NG_BUCKET_LENGTH      8
#endif

#define NG_BUCKET_SHIFT      (NG_BUCKET_LENGTH == 8 ? 3 : 2)
#define NG_BUCKET_MASK       (NG_BUCKET_LENGTH-1)
#define NG_CACHE_LINE_SIZE   64

#define NG_ALIGN_FWD(n,a)   (((n) + (a) - 1) & ~((a)-1))

typedef struct
{
   size_t    hash [NG_BUCKET_LENGTH];
   ptrdiff_t index[NG_BUCKET_LENGTH];
} ng_hash_bucket; // in 32-bit, this is one 64-byte cache line; in 64-bit, each array is one 64-byte cache line

typedef struct
{
  ng_string_t temp_key; // this MUST be the first field of the hash table
  size_t slot_count;
  size_t used_count;
  size_t used_count_threshold;
  size_t used_count_shrink_threshold;
  size_t tombstone_count;
  size_t tombstone_count_threshold;
  size_t seed;
  size_t slot_count_log2;
  ng_string_arena string;
  ng_hash_bucket *storage; // not a separate allocation, just 64-byte aligned storage after this struct
} ng_hash_index;

#define NG_INDEX_EMPTY    -1
#define NG_INDEX_DELETED  -2
#define NG_INDEX_IN_USE(x)  ((x) >= 0)

#define NG_HASH_EMPTY      0
#define NG_HASH_DELETED    1

static size_t ng_hash_seed=0x31415926;

void ng_rand_seed(size_t seed)
{
  ng_hash_seed = seed;
}

#define ng_load_32_or_64(var, temp, v32, v64_hi, v64_lo)                                          \
  temp = v64_lo ^ v32, temp <<= 16, temp <<= 16, temp >>= 16, temp >>= 16, /* discard if 32-bit */   \
  var = v64_hi, var <<= 16, var <<= 16,                                    /* discard if 32-bit */   \
  var ^= temp ^ v32

#define NG_SIZE_T_BITS           ((sizeof (size_t)) * 8)

static size_t ng_probe_position(size_t hash, size_t slot_count, size_t slot_log2)
{
  size_t pos;
  NG_NOTUSED(slot_log2);
  pos = hash & (slot_count-1);
  #ifdef NG_INTERNAL_BUCKET_START
  pos &= ~NG_BUCKET_MASK;
  #endif
  return pos;
}

static size_t ng_log2(size_t slot_count)
{
  size_t n=0;
  while (slot_count > 1) {
    slot_count >>= 1;
    ++n;
  }
  return n;
}

static ng_hash_index *ng_make_hash_index(size_t slot_count, ng_hash_index *ot)
{
  ng_hash_index *t;
  t = (ng_hash_index *) NG_REALLOC(NULL,0,(slot_count >> NG_BUCKET_SHIFT) * sizeof(ng_hash_bucket) + sizeof(ng_hash_index) + NG_CACHE_LINE_SIZE-1);
  t->storage = (ng_hash_bucket *) NG_ALIGN_FWD((size_t) (t+1), NG_CACHE_LINE_SIZE);
  t->slot_count = slot_count;
  t->slot_count_log2 = ng_log2(slot_count);
  t->tombstone_count = 0;
  t->used_count = 0;

  #if 0 // A1
  t->used_count_threshold        = slot_count*12/16; // if 12/16th of table is occupied, grow
  t->tombstone_count_threshold   = slot_count* 2/16; // if tombstones are 2/16th of table, rebuild
  t->used_count_shrink_threshold = slot_count* 4/16; // if table is only 4/16th full, shrink
  #elif 1 // A2
  //t->used_count_threshold        = slot_count*12/16; // if 12/16th of table is occupied, grow
  //t->tombstone_count_threshold   = slot_count* 3/16; // if tombstones are 3/16th of table, rebuild
  //t->used_count_shrink_threshold = slot_count* 4/16; // if table is only 4/16th full, shrink

  // compute without overflowing
  t->used_count_threshold        = slot_count - (slot_count>>2);
  t->tombstone_count_threshold   = (slot_count>>3) + (slot_count>>4);
  t->used_count_shrink_threshold = slot_count >> 2;

  #elif 0 // B1
  t->used_count_threshold        = slot_count*13/16; // if 13/16th of table is occupied, grow
  t->tombstone_count_threshold   = slot_count* 2/16; // if tombstones are 2/16th of table, rebuild
  t->used_count_shrink_threshold = slot_count* 5/16; // if table is only 5/16th full, shrink
  #else // C1
  t->used_count_threshold        = slot_count*14/16; // if 14/16th of table is occupied, grow
  t->tombstone_count_threshold   = slot_count* 2/16; // if tombstones are 2/16th of table, rebuild
  t->used_count_shrink_threshold = slot_count* 6/16; // if table is only 6/16th full, shrink
  #endif
  // Following statistics were measured on a Core i7-6700 @ 4.00Ghz, compiled with clang 7.0.1 -O2
    // Note that the larger tables have high variance as they were run fewer times
  //     A1            A2          B1           C1
  //    0.10ms :     0.10ms :     0.10ms :     0.11ms :      2,000 inserts creating 2K table
  //    0.96ms :     0.95ms :     0.97ms :     1.04ms :     20,000 inserts creating 20K table
  //   14.48ms :    14.46ms :    10.63ms :    11.00ms :    200,000 inserts creating 200K table
  //  195.74ms :   196.35ms :   203.69ms :   214.92ms :  2,000,000 inserts creating 2M table
  // 2193.88ms :  2209.22ms :  2285.54ms :  2437.17ms : 20,000,000 inserts creating 20M table
  //   65.27ms :    53.77ms :    65.33ms :    65.47ms : 500,000 inserts & deletes in 2K table
  //   72.78ms :    62.45ms :    71.95ms :    72.85ms : 500,000 inserts & deletes in 20K table
  //   89.47ms :    77.72ms :    96.49ms :    96.75ms : 500,000 inserts & deletes in 200K table
  //   97.58ms :    98.14ms :    97.18ms :    97.53ms : 500,000 inserts & deletes in 2M table
  //  118.61ms :   119.62ms :   120.16ms :   118.86ms : 500,000 inserts & deletes in 20M table
  //  192.11ms :   194.39ms :   196.38ms :   195.73ms : 500,000 inserts & deletes in 200M table

  if (slot_count <= NG_BUCKET_LENGTH)
    t->used_count_shrink_threshold = 0;
  // to avoid infinite loop, we need to guarantee that at least one slot is empty and will terminate probes
  NG_ASSERT(t->used_count_threshold + t->tombstone_count_threshold < t->slot_count);
  NG_STATS(++ng_hash_alloc);
  if (ot) {
    t->string = ot->string;
    // reuse old seed so we can reuse old hashes so below "copy out old data" doesn't do any hashing
    t->seed = ot->seed;
  } else {
    size_t a,b,temp;
    memset(&t->string, 0, sizeof(t->string));
    t->seed = ng_hash_seed;
    // LCG
    // in 32-bit, a =          2147001325   b =  715136305
    // in 64-bit, a = 2862933555777941757   b = 3037000493
    ng_load_32_or_64(a,temp, 2147001325, 0x27bb2ee6, 0x87b0b0fd);
    ng_load_32_or_64(b,temp,  715136305,          0, 0xb504f32d);
    ng_hash_seed = ng_hash_seed  * a + b;
  }

  {
    size_t i,j;
    for (i=0; i < slot_count >> NG_BUCKET_SHIFT; ++i) {
      ng_hash_bucket *b = &t->storage[i];
      for (j=0; j < NG_BUCKET_LENGTH; ++j)
        b->hash[j] = NG_HASH_EMPTY;
      for (j=0; j < NG_BUCKET_LENGTH; ++j)
        b->index[j] = NG_INDEX_EMPTY;
    }
  }

  // copy out the old data, if any
  if (ot) {
    size_t i,j;
    t->used_count = ot->used_count;
    for (i=0; i < ot->slot_count >> NG_BUCKET_SHIFT; ++i) {
      ng_hash_bucket *ob = &ot->storage[i];
      for (j=0; j < NG_BUCKET_LENGTH; ++j) {
        if (NG_INDEX_IN_USE(ob->index[j])) {
          size_t hash = ob->hash[j];
          size_t pos = ng_probe_position(hash, t->slot_count, t->slot_count_log2);
          size_t step = NG_BUCKET_LENGTH;
          NG_STATS(++ng_rehash_items);
          for (;;) {
            size_t limit,z;
            ng_hash_bucket *bucket;
            bucket = &t->storage[pos >> NG_BUCKET_SHIFT];
            NG_STATS(++ng_rehash_probes);

            for (z=pos & NG_BUCKET_MASK; z < NG_BUCKET_LENGTH; ++z) {
              if (bucket->hash[z] == 0) {
                bucket->hash[z] = hash;
                bucket->index[z] = ob->index[j];
                goto done;
              }
            }

            limit = pos & NG_BUCKET_MASK;
            for (z = 0; z < limit; ++z) {
              if (bucket->hash[z] == 0) {
                bucket->hash[z] = hash;
                bucket->index[z] = ob->index[j];
                goto done;
              }
            }

            pos += step;                  // quadratic probing
            step += NG_BUCKET_LENGTH;
            pos &= (t->slot_count-1);
          }
        }
       done:
        ;
      }
    }
  }

  return t;
}

#define NG_ROTATE_LEFT(val, n)   (((val) << (n)) | ((val) >> (NG_SIZE_T_BITS - (n))))
#define NG_ROTATE_RIGHT(val, n)  (((val) >> (n)) | ((val) << (NG_SIZE_T_BITS - (n))))

size_t ng_hash_string(ng_string_t string, size_t seed)
{
  size_t hash = seed;
  uint8_t* str = string.data;
  uint8_t* end = string.data + string.size;
  while (str != end)
     hash = NG_ROTATE_LEFT(hash, 9) + (uint8_t) *str++;

  // Thomas Wang 64-to-32 bit mix function, hopefully also works in 32 bits
  hash ^= seed;
  hash = (~hash) + (hash << 18);
  hash ^= hash ^ NG_ROTATE_RIGHT(hash,31);
  hash = hash * 21;
  hash ^= hash ^ NG_ROTATE_RIGHT(hash,11);
  hash += (hash << 6);
  hash ^= NG_ROTATE_RIGHT(hash,22);
  return hash+seed;
}

#ifdef NG_SIPHASH_2_4
#define NG_SIPHASH_C_ROUNDS 2
#define NG_SIPHASH_D_ROUNDS 4
typedef int NG_SIPHASH_2_4_can_only_be_used_in_64_bit_builds[sizeof(size_t) == 8 ? 1 : -1];
#endif

#ifndef NG_SIPHASH_C_ROUNDS
#define NG_SIPHASH_C_ROUNDS 1
#endif
#ifndef NG_SIPHASH_D_ROUNDS
#define NG_SIPHASH_D_ROUNDS 1
#endif

#ifdef _MSC_VER
#pragma warning(push)
#pragma warning(disable:4127) // conditional expression is constant, for do..while(0) and sizeof()==
#endif

static size_t ng_siphash_bytes(void *p, size_t len, size_t seed)
{
  unsigned char *d = (unsigned char *) p;
  size_t i,j;
  size_t v0,v1,v2,v3, data;

  // hash that works on 32- or 64-bit registers without knowing which we have
  // (computes different results on 32-bit and 64-bit platform)
  // derived from siphash, but on 32-bit platforms very different as it uses 4 32-bit state not 4 64-bit
  v0 = ((((size_t) 0x736f6d65 << 16) << 16) + 0x70736575) ^  seed;
  v1 = ((((size_t) 0x646f7261 << 16) << 16) + 0x6e646f6d) ^ ~seed;
  v2 = ((((size_t) 0x6c796765 << 16) << 16) + 0x6e657261) ^  seed;
  v3 = ((((size_t) 0x74656462 << 16) << 16) + 0x79746573) ^ ~seed;

  #ifdef NG_TEST_SIPHASH_2_4
  // hardcoded with key material in the siphash test vectors
  v0 ^= 0x0706050403020100ull ^  seed;
  v1 ^= 0x0f0e0d0c0b0a0908ull ^ ~seed;
  v2 ^= 0x0706050403020100ull ^  seed;
  v3 ^= 0x0f0e0d0c0b0a0908ull ^ ~seed;
  #endif

  #define NG_SIPROUND() \
    do {                   \
      v0 += v1; v1 = NG_ROTATE_LEFT(v1, 13);  v1 ^= v0; v0 = NG_ROTATE_LEFT(v0,NG_SIZE_T_BITS/2); \
      v2 += v3; v3 = NG_ROTATE_LEFT(v3, 16);  v3 ^= v2;                                                 \
      v2 += v1; v1 = NG_ROTATE_LEFT(v1, 17);  v1 ^= v2; v2 = NG_ROTATE_LEFT(v2,NG_SIZE_T_BITS/2); \
      v0 += v3; v3 = NG_ROTATE_LEFT(v3, 21);  v3 ^= v0;                                                 \
    } while (0)

  for (i=0; i+sizeof(size_t) <= len; i += sizeof(size_t), d += sizeof(size_t)) {
    data = d[0] | (d[1] << 8) | (d[2] << 16) | (d[3] << 24);
    data |= (size_t) (d[4] | (d[5] << 8) | (d[6] << 16) | (d[7] << 24)) << 16 << 16; // discarded if size_t == 4

    v3 ^= data;
    for (j=0; j < NG_SIPHASH_C_ROUNDS; ++j)
      NG_SIPROUND();
    v0 ^= data;
  }
  data = len << (NG_SIZE_T_BITS-8);
  switch (len - i) {
    case 7: data |= ((size_t) d[6] << 24) << 24; // fall through
    case 6: data |= ((size_t) d[5] << 20) << 20; // fall through
    case 5: data |= ((size_t) d[4] << 16) << 16; // fall through
    case 4: data |= (d[3] << 24); // fall through
    case 3: data |= (d[2] << 16); // fall through
    case 2: data |= (d[1] << 8); // fall through
    case 1: data |= d[0]; // fall through
    case 0: break;
  }
  v3 ^= data;
  for (j=0; j < NG_SIPHASH_C_ROUNDS; ++j)
    NG_SIPROUND();
  v0 ^= data;
  v2 ^= 0xff;
  for (j=0; j < NG_SIPHASH_D_ROUNDS; ++j)
    NG_SIPROUND();

#ifdef NG_SIPHASH_2_4
  return v0^v1^v2^v3;
#else
  return v1^v2^v3; // slightly stronger since v0^v3 in above cancels out final round operation? I tweeted at the authors of SipHash about this but they didn't reply
#endif
}

size_t ng_hash_bytes(void *p, size_t len, size_t seed)
{
#ifdef NG_SIPHASH_2_4
  return ng_siphash_bytes(p,len,seed);
#else
  unsigned char *d = (unsigned char *) p;

  if (len == 4) {
    unsigned int hash = d[0] | (d[1] << 8) | (d[2] << 16) | (d[3] << 24);
    #if 0
    // HASH32-A  Bob Jenkin's hash function w/o large constants
    hash ^= seed;
    hash -= (hash<<6);
    hash ^= (hash>>17);
    hash -= (hash<<9);
    hash ^= seed;
    hash ^= (hash<<4);
    hash -= (hash<<3);
    hash ^= (hash<<10);
    hash ^= (hash>>15);
    #elif 1
    // HASH32-BB  Bob Jenkin's presumably-accidental version of Thomas Wang hash with rotates turned into shifts.
    // Note that converting these back to rotates makes it run a lot slower, presumably due to collisions, so I'm
    // not really sure what's going on.
    hash ^= seed;
    hash = (hash ^ 61) ^ (hash >> 16);
    hash = hash + (hash << 3);
    hash = hash ^ (hash >> 4);
    hash = hash * 0x27d4eb2d;
    hash ^= seed;
    hash = hash ^ (hash >> 15);
    #else  // HASH32-C   -  Murmur3
    hash ^= seed;
    hash *= 0xcc9e2d51;
    hash = (hash << 17) | (hash >> 15);
    hash *= 0x1b873593;
    hash ^= seed;
    hash = (hash << 19) | (hash >> 13);
    hash = hash*5 + 0xe6546b64;
    hash ^= hash >> 16;
    hash *= 0x85ebca6b;
    hash ^= seed;
    hash ^= hash >> 13;
    hash *= 0xc2b2ae35;
    hash ^= hash >> 16;
    #endif
    // Following statistics were measured on a Core i7-6700 @ 4.00Ghz, compiled with clang 7.0.1 -O2
    // Note that the larger tables have high variance as they were run fewer times
    //  HASH32-A   //  HASH32-BB  //  HASH32-C
    //    0.10ms   //    0.10ms   //    0.10ms :      2,000 inserts creating 2K table
    //    0.96ms   //    0.95ms   //    0.99ms :     20,000 inserts creating 20K table
    //   14.69ms   //   14.43ms   //   14.97ms :    200,000 inserts creating 200K table
    //  199.99ms   //  195.36ms   //  202.05ms :  2,000,000 inserts creating 2M table
    // 2234.84ms   // 2187.74ms   // 2240.38ms : 20,000,000 inserts creating 20M table
    //   55.68ms   //   53.72ms   //   57.31ms : 500,000 inserts & deletes in 2K table
    //   63.43ms   //   61.99ms   //   65.73ms : 500,000 inserts & deletes in 20K table
    //   80.04ms   //   77.96ms   //   81.83ms : 500,000 inserts & deletes in 200K table
    //  100.42ms   //   97.40ms   //  102.39ms : 500,000 inserts & deletes in 2M table
    //  119.71ms   //  120.59ms   //  121.63ms : 500,000 inserts & deletes in 20M table
    //  185.28ms   //  195.15ms   //  187.74ms : 500,000 inserts & deletes in 200M table
    //   15.58ms   //   14.79ms   //   15.52ms : 200,000 inserts creating 200K table with varying key spacing

    return (((size_t) hash << 16 << 16) | hash) ^ seed;
  } else if (len == 8 && sizeof(size_t) == 8) {
    size_t hash = d[0] | (d[1] << 8) | (d[2] << 16) | (d[3] << 24);
    hash |= (size_t) (d[4] | (d[5] << 8) | (d[6] << 16) | (d[7] << 24)) << 16 << 16; // avoid warning if size_t == 4
    hash ^= seed;
    hash = (~hash) + (hash << 21);
    hash ^= NG_ROTATE_RIGHT(hash,24);
    hash *= 265;
    hash ^= NG_ROTATE_RIGHT(hash,14);
    hash ^= seed;
    hash *= 21;
    hash ^= NG_ROTATE_RIGHT(hash,28);
    hash += (hash << 31);
    hash = (~hash) + (hash << 18);
    return hash;
  } else {
    return ng_siphash_bytes(p,len,seed);
  }
#endif
}
#ifdef _MSC_VER
#pragma warning(pop)
#endif


static int ng_is_key_equal(void *a, size_t elemsize, void *key, size_t keysize, size_t keyoffset, int mode, size_t i)
{
  if (mode >= NG_HM_STRING) {
    ng_string_t k = *(ng_string_t*)key;
    return str_equals(k, * (ng_string_t *) ((char *) a + elemsize*i + keyoffset));
  } else
    return 0==memcmp(key, (char *) a + elemsize*i + keyoffset, keysize);
}

#define NG_HASH_TO_ARR(x,elemsize) ((char*) (x) - (elemsize))
#define NG_ARR_TO_HASH(x,elemsize) ((char*) (x) + (elemsize))

#define ng_hash_table(a)  ((ng_hash_index *) ng_header(a)->hash_table)

void ng_hmfree_func(void *a, size_t elemsize)
{
  if (a == NULL) return;
  if (ng_hash_table(a) != NULL) {
    if (ng_hash_table(a)->string.mode == NG_SH_STRDUP) {
      size_t i;
      // skip 0th element, which is default
      for (i=1; i < ng_header(a)->length; ++i)
        NG_FREE(NULL, *(char**) ((char *) a + elemsize*i));
    }
    ng_strreset(&ng_hash_table(a)->string);
  }
  NG_FREE(NULL, ng_header(a)->hash_table);
  NG_FREE(NULL, ng_header(a));
}

static ptrdiff_t ng_hm_find_slot(void *a, size_t elemsize, void *key, size_t keysize, size_t keyoffset, int mode)
{
  void *raw_a = NG_HASH_TO_ARR(a,elemsize);
  ng_hash_index *table = ng_hash_table(raw_a);
  size_t hash = mode >= NG_HM_STRING ? ng_hash_string(*(ng_string_t*)key,table->seed) : ng_hash_bytes(key, keysize,table->seed);
  size_t step = NG_BUCKET_LENGTH;
  size_t limit,i;
  size_t pos;
  ng_hash_bucket *bucket;

  if (hash < 2) hash += 2; // stored hash values are forbidden from being 0, so we can detect empty slots

  pos = ng_probe_position(hash, table->slot_count, table->slot_count_log2);

  for (;;) {
    NG_STATS(++ng_hash_probes);
    bucket = &table->storage[pos >> NG_BUCKET_SHIFT];

    // start searching from pos to end of bucket, this should help performance on small hash tables that fit in cache
    for (i=pos & NG_BUCKET_MASK; i < NG_BUCKET_LENGTH; ++i) {
      if (bucket->hash[i] == hash) {
        if (ng_is_key_equal(a, elemsize, key, keysize, keyoffset, mode, bucket->index[i])) {
          return (pos & ~NG_BUCKET_MASK)+i;
        }
      } else if (bucket->hash[i] == NG_HASH_EMPTY) {
        return -1;
      }
    }

    // search from beginning of bucket to pos
    limit = pos & NG_BUCKET_MASK;
    for (i = 0; i < limit; ++i) {
      if (bucket->hash[i] == hash) {
        if (ng_is_key_equal(a, elemsize, key, keysize, keyoffset, mode, bucket->index[i])) {
          return (pos & ~NG_BUCKET_MASK)+i;
        }
      } else if (bucket->hash[i] == NG_HASH_EMPTY) {
        return -1;
      }
    }

    // quadratic probing
    pos += step;
    step += NG_BUCKET_LENGTH;
    pos &= (table->slot_count-1);
  }
  /* NOTREACHED */
}

void * ng_hmget_key_ts(void *a, size_t elemsize, void *key, size_t keysize, ptrdiff_t *temp, int mode)
{
  size_t keyoffset = 0;
  if (a == NULL) {
    // make it non-empty so we can return a temp
    a = ng_arrgrowf(0, elemsize, 0, 1);
    ng_header(a)->length += 1;
    memset(a, 0, elemsize);
    *temp = NG_INDEX_EMPTY;
    // adjust a to point after the default element
    return NG_ARR_TO_HASH(a,elemsize);
  } else {
    ng_hash_index *table;
    void *raw_a = NG_HASH_TO_ARR(a,elemsize);
    // adjust a to point to the default element
    table = (ng_hash_index *) ng_header(raw_a)->hash_table;
    if (table == 0) {
      *temp = -1;
    } else {
      ptrdiff_t slot = ng_hm_find_slot(a, elemsize, key, keysize, keyoffset, mode);
      if (slot < 0) {
        *temp = NG_INDEX_EMPTY;
      } else {
        ng_hash_bucket *b = &table->storage[slot >> NG_BUCKET_SHIFT];
        *temp = b->index[slot & NG_BUCKET_MASK];
      }
    }
    return a;
  }
}

void * ng_hmget_key(void *a, size_t elemsize, void *key, size_t keysize, int mode)
{
  ptrdiff_t temp;
  void *p = ng_hmget_key_ts(a, elemsize, key, keysize, &temp, mode);
  ng_temp(NG_HASH_TO_ARR(p,elemsize)) = temp;
  return p;
}

void * ng_hmput_default(void *a, size_t elemsize)
{
  // three cases:
  //   a is NULL <- allocate
  //   a has a hash table but no entries, because of shmode <- grow
  //   a has entries <- do nothing
  if (a == NULL || ng_header(NG_HASH_TO_ARR(a,elemsize))->length == 0) {
    a = ng_arrgrowf(a ? NG_HASH_TO_ARR(a,elemsize) : NULL, elemsize, 0, 1);
    ng_header(a)->length += 1;
    memset(a, 0, elemsize);
    a=NG_ARR_TO_HASH(a,elemsize);
  }
  return a;
}

static char *ng_strdup(char *str);

void *ng_hmput_key(void *a, size_t elemsize, void *key, size_t keysize, int mode)
{
  size_t keyoffset=0;
  void *raw_a;
  ng_hash_index *table;

  if (a == NULL) {
    a = ng_arrgrowf(0, elemsize, 0, 1);
    memset(a, 0, elemsize);
    ng_header(a)->length += 1;
    // adjust a to point AFTER the default element
    a = NG_ARR_TO_HASH(a,elemsize);
  }

  // adjust a to point to the default element
  raw_a = a;
  a = NG_HASH_TO_ARR(a,elemsize);

  table = (ng_hash_index *) ng_header(a)->hash_table;

  if (table == NULL || table->used_count >= table->used_count_threshold) {
    ng_hash_index *nt;
    size_t slot_count;

    slot_count = (table == NULL) ? NG_BUCKET_LENGTH : table->slot_count*2;
    nt = ng_make_hash_index(slot_count, table);
    if (table)
      NG_FREE(NULL, table);
    else
      nt->string.mode = mode >= NG_HM_STRING ? NG_SH_DEFAULT : 0;
    ng_header(a)->hash_table = table = nt;
    NG_STATS(++ng_hash_grow);
  }

  // we iterate hash table explicitly because we want to track if we saw a tombstone
  {
    size_t hash = mode >= NG_HM_STRING ? ng_hash_string(*(ng_string_t*)key,table->seed) : ng_hash_bytes(key, keysize,table->seed);
    size_t step = NG_BUCKET_LENGTH;
    size_t pos;
    ptrdiff_t tombstone = -1;
    ng_hash_bucket *bucket;

    // stored hash values are forbidden from being 0, so we can detect empty slots to early out quickly
    if (hash < 2) hash += 2;

    pos = ng_probe_position(hash, table->slot_count, table->slot_count_log2);

    for (;;) {
      size_t limit, i;
      NG_STATS(++ng_hash_probes);
      bucket = &table->storage[pos >> NG_BUCKET_SHIFT];

      // start searching from pos to end of bucket
      for (i=pos & NG_BUCKET_MASK; i < NG_BUCKET_LENGTH; ++i) {
        if (bucket->hash[i] == hash) {
          if (ng_is_key_equal(raw_a, elemsize, key, keysize, keyoffset, mode, bucket->index[i])) {
            ng_temp(a) = bucket->index[i];
            //if (mode >= NG_HM_STRING)
              //ng_temp_key(a) = * (ng_string_t *) ((char *) raw_a + elemsize*bucket->index[i] + keyoffset);
            return NG_ARR_TO_HASH(a,elemsize);
          }
        } else if (bucket->hash[i] == 0) {
          pos = (pos & ~NG_BUCKET_MASK) + i;
          goto found_empty_slot;
        } else if (tombstone < 0) {
          if (bucket->index[i] == NG_INDEX_DELETED)
            tombstone = (ptrdiff_t) ((pos & ~NG_BUCKET_MASK) + i);
        }
      }

      // search from beginning of bucket to pos
      limit = pos & NG_BUCKET_MASK;
      for (i = 0; i < limit; ++i) {
        if (bucket->hash[i] == hash) {
          if (ng_is_key_equal(raw_a, elemsize, key, keysize, keyoffset, mode, bucket->index[i])) {
            ng_temp(a) = bucket->index[i];
            return NG_ARR_TO_HASH(a,elemsize);
          }
        } else if (bucket->hash[i] == 0) {
          pos = (pos & ~NG_BUCKET_MASK) + i;
          goto found_empty_slot;
        } else if (tombstone < 0) {
          if (bucket->index[i] == NG_INDEX_DELETED)
            tombstone = (ptrdiff_t) ((pos & ~NG_BUCKET_MASK) + i);
        }
      }

      // quadratic probing
      pos += step;
      step += NG_BUCKET_LENGTH;
      pos &= (table->slot_count-1);
    }
   found_empty_slot:
    if (tombstone >= 0) {
      pos = tombstone;
      --table->tombstone_count;
    }
    ++table->used_count;

    {
      ptrdiff_t i = (ptrdiff_t) ng_arrlen(a);
      // we want to do ng_arraddn(1), but we can't use the macros since we don't have something of the right type
      if ((size_t) i+1 > ng_arrcap(a))
        *(void **) &a = ng_arrgrowf(a, elemsize, 1, 0);
      raw_a = NG_ARR_TO_HASH(a,elemsize);

      NG_ASSERT((size_t) i+1 <= ng_arrcap(a));
      ng_header(a)->length = i+1;
      bucket = &table->storage[pos >> NG_BUCKET_SHIFT];
      bucket->hash[pos & NG_BUCKET_MASK] = hash;
      bucket->index[pos & NG_BUCKET_MASK] = i-1;
      ng_temp(a) = i-1;

      switch (table->string.mode) {
          case NG_SH_STRDUP:  NG_ASSERT(0); break;
          case NG_SH_ARENA:   NG_ASSERT(0); break;
          case NG_SH_DEFAULT: ng_temp_key(a) = *(ng_string_t *) ((char *) a + elemsize*i) = *(ng_string_t *) key; break;
          default:            memcpy((char *) a + elemsize*i, key, keysize); break;
      }
    }
    return NG_ARR_TO_HASH(a,elemsize);
  }
}

void * ng_shmode_func(size_t elemsize, int mode)
{
  void *a = ng_arrgrowf(0, elemsize, 0, 1);
  ng_hash_index *h;
  memset(a, 0, elemsize);
  ng_header(a)->length = 1;
  ng_header(a)->hash_table = h = (ng_hash_index *) ng_make_hash_index(NG_BUCKET_LENGTH, NULL);
  h->string.mode = (unsigned char) mode;
  return NG_ARR_TO_HASH(a,elemsize);
}

void * ng_hmdel_key(void *a, size_t elemsize, void *key, size_t keysize, size_t keyoffset, int mode)
{
  if (a == NULL) {
    return 0;
  } else {
    ng_hash_index *table;
    void *raw_a = NG_HASH_TO_ARR(a,elemsize);
    table = (ng_hash_index *) ng_header(raw_a)->hash_table;
    ng_temp(raw_a) = 0;
    if (table == 0) {
      return a;
    } else {
      ptrdiff_t slot;
      slot = ng_hm_find_slot(a, elemsize, key, keysize, keyoffset, mode);
      if (slot < 0)
        return a;
      else {
        ng_hash_bucket *b = &table->storage[slot >> NG_BUCKET_SHIFT];
        int i = slot & NG_BUCKET_MASK;
        ptrdiff_t old_index = b->index[i];
        ptrdiff_t final_index = (ptrdiff_t) ng_arrlen(raw_a)-1-1; // minus one for the raw_a vs a, and minus one for 'last'
        NG_ASSERT(slot < (ptrdiff_t) table->slot_count);
        --table->used_count;
        ++table->tombstone_count;
        ng_temp(raw_a) = 1;
        NG_ASSERT(table->used_count >= 0);
        //NG_ASSERT(table->tombstone_count < table->slot_count/4);
        b->hash[i] = NG_HASH_DELETED;
        b->index[i] = NG_INDEX_DELETED;

        if (mode == NG_HM_STRING && table->string.mode == NG_SH_STRDUP)
          NG_FREE(NULL, *(char**) ((char *) a+elemsize*old_index));

        // if indices are the same, memcpy is a no-op, but back-pointer-fixup will fail, so skip
        if (old_index != final_index) {
          // swap delete
          memmove((char*) a + elemsize*old_index, (char*) a + elemsize*final_index, elemsize);

          // now find the slot for the last element
          if (mode == NG_HM_STRING)
            slot = ng_hm_find_slot(a, elemsize, (ng_string_t*) ((char *) a+elemsize*old_index + keyoffset), keysize, keyoffset, mode);
          else
            slot = ng_hm_find_slot(a, elemsize,  (char* ) a+elemsize*old_index + keyoffset, keysize, keyoffset, mode);
          NG_ASSERT(slot >= 0);
          b = &table->storage[slot >> NG_BUCKET_SHIFT];
          i = slot & NG_BUCKET_MASK;
          NG_ASSERT(b->index[i] == final_index);
          b->index[i] = old_index;
        }
        ng_header(raw_a)->length -= 1;

        if (table->used_count < table->used_count_shrink_threshold && table->slot_count > NG_BUCKET_LENGTH) {
          ng_header(raw_a)->hash_table = ng_make_hash_index(table->slot_count>>1, table);
          NG_FREE(NULL, table);
          NG_STATS(++ng_hash_shrink);
        } else if (table->tombstone_count > table->tombstone_count_threshold) {
          ng_header(raw_a)->hash_table = ng_make_hash_index(table->slot_count   , table);
          NG_FREE(NULL, table);
          NG_STATS(++ng_hash_rebuild);
        }

        return a;
      }
    }
  }
  /* NOTREACHED */
}

static char *ng_strdup(char *str)
{
  // to keep replaceable allocator simple, we don't want to use strdup.
  // rolling our own also avoids problem of strdup vs _strdup
  size_t len = strlen(str)+1;
  char *p = (char*) NG_REALLOC(NULL, 0, len);
  memmove(p, str, len);
  return p;
}

#ifndef NG_STRING_ARENA_BLOCKSIZE_MIN
#define NG_STRING_ARENA_BLOCKSIZE_MIN  512u
#endif
#ifndef NG_STRING_ARENA_BLOCKSIZE_MAX
#define NG_STRING_ARENA_BLOCKSIZE_MAX  (1u<<20)
#endif

char *ng_stralloc(ng_string_arena *a, char *str)
{
  char *p;
  size_t len = strlen(str)+1;
  if (len > a->remaining) {
    // compute the next blocksize
    size_t blocksize = a->block;

    // size is 512, 512, 1024, 1024, 2048, 2048, 4096, 4096, etc., so that
    // there are log(SIZE) allocations to free when we destroy the table
    blocksize = (size_t) (NG_STRING_ARENA_BLOCKSIZE_MIN) << (blocksize>>1);

    // if size is under 1M, advance to next blocktype
    if (blocksize < (size_t)(NG_STRING_ARENA_BLOCKSIZE_MAX))
      ++a->block;

    if (len > blocksize) {
      // if string is larger than blocksize, then just allocate the full size.
      // note that we still advance string_block so block size will continue
      // increasing, so e.g. if somebody only calls this with 1000-long strings,
      // eventually the arena will start doubling and handling those as well
      ng_string_block *sb = (ng_string_block *) NG_REALLOC(NULL, 0, sizeof(*sb)-8 + len);
      memmove(sb->storage, str, len);
      if (a->storage) {
        // insert it after the first element, so that we don't waste the space there
        sb->next = a->storage->next;
        a->storage->next = sb;
      } else {
        sb->next = 0;
        a->storage = sb;
        a->remaining = 0; // this is redundant, but good for clarity
      }
      return sb->storage;
    } else {
      ng_string_block *sb = (ng_string_block *) NG_REALLOC(NULL, 0, sizeof(*sb)-8 + blocksize);
      sb->next = a->storage;
      a->storage = sb;
      a->remaining = blocksize;
    }
  }

  NG_ASSERT(len <= a->remaining);
  p = a->storage->storage + a->remaining - len;
  a->remaining -= len;
  memmove(p, str, len);
  return p;
}

void ng_strreset(ng_string_arena *a)
{
  ng_string_block *x,*y;
  x = a->storage;
  while (x) {
    y = x->next;
    NG_FREE(NULL, x);
    x = y;
  }
  memset(a, 0, sizeof(*a));
}

#endif

//////////////////////////////////////////////////////////////////////////////
//
//   UNIT TESTS
//

#ifdef NG_UNIT_TESTS
#include <stdio.h>
#ifdef NG_ASSERT_WAS_UNDEFINED
#undef NG_ASSERT
#endif
#ifndef NG_ASSERT
#define NG_ASSERT assert
#include <assert.h>
#endif

typedef struct { int key,b,c,d; } ng_struct;
typedef struct { int key[2],b,c,d; } ng_struct2;

static char buffer[256];
char *strkey(int n)
{
#if defined(_WIN32) && defined(__STDC_WANT_SECURE_LIB__)
   sprintf_s(buffer, sizeof(buffer), "test_%d", n);
#else
   sprintf(buffer, "test_%d", n);
#endif
   return buffer;
}

void ng_unit_tests(void)
{
#if defined(_MSC_VER) && _MSC_VER <= 1200 && defined(__cplusplus)
  // VC6 C++ doesn't like the template<> trick on unnamed structures, so do nothing!
  NG_ASSERT(0);
#else
  const int testsize = 100000;
  const int testsize2 = testsize/20;
  int *arr=NULL;
  struct { int   key;        int value; }  *intmap  = NULL;
  struct { char *key;        int value; }  *strmap  = NULL, s;
  struct { ng_struct key; int value; }  *map     = NULL;
  ng_struct                             *map2    = NULL;
  ng_struct2                            *map3    = NULL;
  ng_string_arena                        sa      = { 0 };
  int key3[2] = { 1,2 };
  ptrdiff_t temp;

  int i,j;

  NG_ASSERT(arrlen(arr)==0);
  for (i=0; i < 20000; i += 50) {
    for (j=0; j < i; ++j)
      arrpush(arr,j);
    arrfree(arr);
  }

  for (i=0; i < 4; ++i) {
    arrpush(arr,1); arrpush(arr,2); arrpush(arr,3); arrpush(arr,4);
    arrdel(arr,i);
    arrfree(arr);
    arrpush(arr,1); arrpush(arr,2); arrpush(arr,3); arrpush(arr,4);
    arrdelswap(arr,i);
    arrfree(arr);
  }

  for (i=0; i < 5; ++i) {
    arrpush(arr,1); arrpush(arr,2); arrpush(arr,3); arrpush(arr,4);
    ng_arrins(arr,i,5);
    NG_ASSERT(arr[i] == 5);
    if (i < 4)
      NG_ASSERT(arr[4] == 4);
    arrfree(arr);
  }

  i = 1;
  NG_ASSERT(hmgeti(intmap,i) == -1);
  hmdefault(intmap, -2);
  NG_ASSERT(hmgeti(intmap, i) == -1);
  NG_ASSERT(hmget (intmap, i) == -2);
  for (i=0; i < testsize; i+=2)
    hmput(intmap, i, i*5);
  for (i=0; i < testsize; i+=1) {
    if (i & 1) NG_ASSERT(hmget(intmap, i) == -2 );
    else       NG_ASSERT(hmget(intmap, i) == i*5);
    if (i & 1) NG_ASSERT(hmget_ts(intmap, i, temp) == -2 );
    else       NG_ASSERT(hmget_ts(intmap, i, temp) == i*5);
  }
  for (i=0; i < testsize; i+=2)
    hmput(intmap, i, i*3);
  for (i=0; i < testsize; i+=1)
    if (i & 1) NG_ASSERT(hmget(intmap, i) == -2 );
    else       NG_ASSERT(hmget(intmap, i) == i*3);
  for (i=2; i < testsize; i+=4)
    hmdel(intmap, i); // delete half the entries
  for (i=0; i < testsize; i+=1)
    if (i & 3) NG_ASSERT(hmget(intmap, i) == -2 );
    else       NG_ASSERT(hmget(intmap, i) == i*3);
  for (i=0; i < testsize; i+=1)
    hmdel(intmap, i); // delete the rest of the entries
  for (i=0; i < testsize; i+=1)
    NG_ASSERT(hmget(intmap, i) == -2 );
  hmfree(intmap);
  for (i=0; i < testsize; i+=2)
    hmput(intmap, i, i*3);
  hmfree(intmap);

  #if defined(__clang__) || defined(__GNUC__)
  #ifndef __cplusplus
  intmap = NULL;
  hmput(intmap, 15, 7);
  hmput(intmap, 11, 3);
  hmput(intmap,  9, 5);
  NG_ASSERT(hmget(intmap, 9) == 5);
  NG_ASSERT(hmget(intmap, 11) == 3);
  NG_ASSERT(hmget(intmap, 15) == 7);
  #endif
  #endif

  for (i=0; i < testsize; ++i)
    stralloc(&sa, strkey(i));
  strreset(&sa);

  {
    s.key = "a", s.value = 1;
    shputs(strmap, s);
    NG_ASSERT(*strmap[0].key == 'a');
    NG_ASSERT(strmap[0].key == s.key);
    NG_ASSERT(strmap[0].value == s.value);
    shfree(strmap);
  }

  {
    s.key = "a", s.value = 1;
    sh_new_strdup(strmap);
    shputs(strmap, s);
    NG_ASSERT(*strmap[0].key == 'a');
    NG_ASSERT(strmap[0].key != s.key);
    NG_ASSERT(strmap[0].value == s.value);
    shfree(strmap);
  }

  {
    s.key = "a", s.value = 1;
    sh_new_arena(strmap);
    shputs(strmap, s);
    NG_ASSERT(*strmap[0].key == 'a');
    NG_ASSERT(strmap[0].key != s.key);
    NG_ASSERT(strmap[0].value == s.value);
    shfree(strmap);
  }

  for (j=0; j < 2; ++j) {
    NG_ASSERT(shgeti(strmap,"foo") == -1);
    if (j == 0)
      sh_new_strdup(strmap);
    else
      sh_new_arena(strmap);
    NG_ASSERT(shgeti(strmap,"foo") == -1);
    shdefault(strmap, -2);
    NG_ASSERT(shgeti(strmap,"foo") == -1);
    for (i=0; i < testsize; i+=2)
      shput(strmap, strkey(i), i*3);
    for (i=0; i < testsize; i+=1)
      if (i & 1) NG_ASSERT(shget(strmap, strkey(i)) == -2 );
      else       NG_ASSERT(shget(strmap, strkey(i)) == i*3);
    for (i=2; i < testsize; i+=4)
      shdel(strmap, strkey(i)); // delete half the entries
    for (i=0; i < testsize; i+=1)
      if (i & 3) NG_ASSERT(shget(strmap, strkey(i)) == -2 );
      else       NG_ASSERT(shget(strmap, strkey(i)) == i*3);
    for (i=0; i < testsize; i+=1)
      shdel(strmap, strkey(i)); // delete the rest of the entries
    for (i=0; i < testsize; i+=1)
      NG_ASSERT(shget(strmap, strkey(i)) == -2 );
    shfree(strmap);
  }

  {
    struct { char *key; char value; } *hash = NULL;
    char name[4] = "jen";
    shput(hash, "bob"   , 'h');
    shput(hash, "sally" , 'e');
    shput(hash, "fred"  , 'l');
    shput(hash, "jen"   , 'x');
    shput(hash, "doug"  , 'o');

    shput(hash, name    , 'l');
    shfree(hash);
  }

  for (i=0; i < testsize; i += 2) {
    ng_struct s = { i,i*2,i*3,i*4 };
    hmput(map, s, i*5);
  }

  for (i=0; i < testsize; i += 1) {
    ng_struct s = { i,i*2,i*3  ,i*4 };
    ng_struct t = { i,i*2,i*3+1,i*4 };
    if (i & 1) NG_ASSERT(hmget(map, s) == 0);
    else       NG_ASSERT(hmget(map, s) == i*5);
    if (i & 1) NG_ASSERT(hmget_ts(map, s, temp) == 0);
    else       NG_ASSERT(hmget_ts(map, s, temp) == i*5);
    //NG_ASSERT(hmget(map, t.key) == 0);
  }

  for (i=0; i < testsize; i += 2) {
    ng_struct s = { i,i*2,i*3,i*4 };
    hmputs(map2, s);
  }
  hmfree(map);

  for (i=0; i < testsize; i += 1) {
    ng_struct s = { i,i*2,i*3,i*4 };
    ng_struct t = { i,i*2,i*3+1,i*4 };
    if (i & 1) NG_ASSERT(hmgets(map2, s.key).d == 0);
    else       NG_ASSERT(hmgets(map2, s.key).d == i*4);
    //NG_ASSERT(hmgetp(map2, t.key) == 0);
  }
  hmfree(map2);

  for (i=0; i < testsize; i += 2) {
    ng_struct2 s = { { i,i*2 }, i*3,i*4, i*5 };
    hmputs(map3, s);
  }
  for (i=0; i < testsize; i += 1) {
    ng_struct2 s = { { i,i*2}, i*3, i*4, i*5 };
    ng_struct2 t = { { i,i*2}, i*3+1, i*4, i*5 };
    if (i & 1) NG_ASSERT(hmgets(map3, s.key).d == 0);
    else       NG_ASSERT(hmgets(map3, s.key).d == i*5);
    //NG_ASSERT(hmgetp(map3, t.key) == 0);
  }
#endif
}
#endif
