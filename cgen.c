#pragma once

#include <stddef.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdbool.h>

#define alignof(x) _Alignof(x)

#ifndef typeof
 #if defined(__clang__) || defined(__GCC__)
  #define typeof(x) __typeof__(x)
 #elif defined(_MSC_VER)
  #define typeof(x) __typeof(x)
 #endif
#endif

#ifndef attribute_noreturn
 #if defined(__clang__) || defined(__GCC__) || defined(_MSC_VER)
  #define attribute_noreturn _Noreturn
 #else
  #define attribute_noreturn
 #endif
#endif

#define STB_SPRINTF_IMPLEMENTATION
#include "stb_sprintf.h"

//// External dependencies
extern attribute_noreturn void abort();
#include <stdio.h>

static inline
void error_write(char const* msg, int n){
	fprintf(stderr, "%.*s", n, msg);
}

attribute_noreturn void trap(){
	abort();
}

//// Basic types & Utilities
#define i8 int8_t
#define u8 uint8_t

#define i16 int16_t
#define u16 uint16_t

#define i32 int32_t
#define u32 uint32_t

#define i64 int64_t
#define u64 uint64_t

#define f32 float
#define f64 double

#define rune int32_t
#define uintptr uintptr_t

#define usize size_t
#define isize ptrdiff_t

#define cstring char const *

usize cstring_len(cstring cs) {
	usize n = 0;
	while(cs[n] != 0){
		n += 1;
	}
	return n;
}

typedef struct String String;

struct String {
	char const* v;
	usize       len;
};

#define Str(lit) ((String){.v = "" lit "", .len = sizeof(lit) - 1 })

#define min(x, y) (((x) < (y)) ? (x) : (y))
#define max(x, y) (((x) > (y)) ? (x) : (y))
#define clamp(lo, x, hi) min(max((lo), (x)), (hi))

//// Assertions
attribute_noreturn void panic_ex(char const* filename, int line, char const* msg){
	char buf[256] = {0};
	int n = stbsp_snprintf(&buf[0], sizeof(buf), "(%s:%d) Panic: %s", filename, line, msg);
	error_write(msg, n);
	trap();
}

bool ensure_ex(char const* filename, int line, bool pred, char const* msg){
	if(!pred){
		char buf[256] = {0};
		int n = stbsp_snprintf(&buf[0], sizeof(buf), "(%s:%d) assertion_failed: %s", filename, line, msg);
		error_write(buf, n);
		trap();
	}
	return pred;
}

#define ensure(pred, msg) ensure_ex(__FILE__, __LINE__, (pred), (msg))

#define panic(msg) panic_ex(__FILE__, __LINE__, (msg))

//// Memory
extern void* memmove(void* dest, void const* src, size_t n);
extern void* memcpy(void* dest, void const* src, size_t n);
extern void* memset(void* dest, int v, size_t n);
extern int   memcmp(void const* lhs, void const* rhs, size_t n);

void* mem_copy(void* dest, void const* src, isize n){
	return memmove(dest, src, n);
}

void* mem_copy_no_overlap(void* dest, void const* src, isize n){
	return memcpy(dest, src, n);
}

void* mem_zero(void* dest, isize n){
	return memset(dest, 0, n);
}

void* mem_set(void* dest, u8 v, isize n){
	return memset(dest, v, n);
}

isize mem_compare(void const* lhs, void const* rhs, isize n){
	return memcmp(lhs, rhs, n);
}

bool mem_valid_alignment(usize align){
	return (align) && ((align & (align - 1)) == 0);
}

uintptr mem_align_forward_ptr(uintptr p, uintptr a){
	ensure(mem_valid_alignment(a), "Alignment must be a power of 2 greater than 0");
	uintptr mod = p & (a - 1); /* Fast modulo for powers of 2 */
	if(mod > 0){
		p += (a - mod);
	}
	return p;
}

//// Arena
typedef struct Arena Arena;
typedef struct ArenaRegion ArenaRegion;

struct Arena {
	void* data;
	usize offset;
	usize capacity;
	void* last_allocation;
	i32   region_count;
};

struct ArenaRegion {
	Arena* arena;
	usize  offset;
};

void arena_reset(Arena* a){
	ensure(a->region_count == 0, "Arena has dangling regions");
	a->offset = 0;
	a->last_allocation = NULL;
}

bool arena_owns(Arena* a, void* p){
	uintptr ptr = (uintptr)p;
	uintptr lo = (uintptr)a->data;
	uintptr hi = lo + a->capacity;

	return (ptr >= lo) && (ptr <= hi);
}

void* arena_alloc(Arena* a, usize size, usize align){
	if(size == 0){ return NULL; }
	uintptr base = (uintptr)a->data;
	uintptr current = base + (uintptr)a->offset;

	usize available = a->capacity - (current - base);

	uintptr aligned  = mem_align_forward_ptr(current, align);
	uintptr padding  = aligned - current;
	uintptr required = padding + size;

	if(required > available){
		return NULL; /* Out of memory */
	}

	a->offset += required;
	void* allocation = (void*)aligned;
	a->last_allocation = allocation;
	mem_zero(allocation, size);

	return allocation;
}

bool arena_resize(Arena* a, void* ptr, usize new_size){
	if(ptr == NULL){ return false; }
	ensure(arena_owns(a, ptr), "Pointer not owned by arena");

	uintptr base = (uintptr)a->data;

	if(ptr == a->last_allocation){
		uintptr last_alloc = (uintptr)a->last_allocation;

		if((last_alloc + new_size) > (base + a->capacity)){
			return false; /* No space left */
		}

		a->offset = (last_alloc + new_size) - base;
		// TODO: fill excess with 0s when increasing the allocation size
		return true;
	}

	return false;
}

void* arena_realloc(Arena* a, void* ptr, usize old_size, usize new_size, usize align){
	if(ptr == NULL){
		return arena_alloc(a, new_size, align);
	}
	ensure(arena_owns(a, ptr), "Pointer not owned by arena");

	bool in_place = arena_resize(a, ptr, new_size);
	if(in_place){
		return ptr;
	}
	else {
		void* new_data = arena_alloc(a, new_size, align);
		if(new_data == NULL){ return NULL; } /* Out of memory */
		mem_copy(new_data, ptr, min(old_size, new_size));

		return new_data;
	}
}

Arena arena_from_buffer(u8* buf, usize buflen){
	Arena a;
	a.data = (void*)buf;
	a.offset = 0;
	a.capacity = buflen;
	a.last_allocation = NULL;
	a.region_count = 0;
	return a;
}

ArenaRegion arena_region_begin(Arena* a){
	ArenaRegion reg = {
		.arena = a,
		.offset = a->offset,
	};
	a->region_count += 1;
	return reg;
}

void arena_region_end(ArenaRegion reg){
	ensure(reg.arena->region_count > 0, "Arena has a improper region counter");
	ensure(reg.arena->offset >= reg.offset, "Arena has a lower offset than region");

	reg.arena->offset = reg.offset;
	reg.arena->region_count -= 1;
}

String arena_vprintf(Arena* arena, char const* fmt, va_list args){
	void* base = (void*)((uintptr)arena->data + arena->offset);
	usize size = arena->capacity - arena->offset;

	int n = stbsp_vsnprintf((char*)base, size - 1, fmt, args);
	if(n > 0){
		arena->offset += n + 1; /* Account for NULL terminator */
		return (String){(char const*)base, n};
	}
	return (String){0};
}

String arena_printf(Arena* arena, char const* fmt, ...){
	va_list args;
	va_start(args, fmt);
	String res = arena_vprintf(arena, fmt, args);
	va_end(args);
	return res;
}

#define arena_make(arena, type, count) arena_alloc((arena), sizeof(type) * (count), alignof(type))

#define arena_resize_array(arena, ptr, new_count) \
	arena_resize((arena), (ptr), sizeof((ptr)[0]) * (new_count))

#define arena_realloc_array(arena, ptr, old_count, new_count) \
	arena_realloc((arena), (ptr), sizeof(ptr[0]) * (old_count), sizeof(ptr[0]) * (new_count), alignof(typeof(ptr[0])))

//// String
#define RUNE_ERROR ((rune)0xfffd)

typedef struct RuneDecoded RuneDecoded;
typedef struct RuneEncoded RuneEncoded;

struct RuneDecoded {
	rune codepoint;
	u32  size;
};

struct RuneEncoded {
	u8  bytes[4];
	u32 size;
};

#define slice(s, start, end) \
 	(ensure((end) <= (s).len && (end) >= (start), "Invalid slicing indices"), \
 		(typeof(s)){&(s).v[(start)], (end) - (start)})

#define take(s, count) \
	(ensure((count) <= (s).len, "Cannot take more than string length"), \
		(typeof(s)){(s).v, (count)})

#define skip(s, count) \
	(ensure((count) <= (s).len, "Cannot skip more than string length"), \
		(typeof(s)){&(s).v[(count)], (s).len - (count)})

// String take(String s, usize count) {
// 	ensure(count <= s.len, "Cannot take more than string length");
// 	return String(s.data, count);
// }

// String skip(String s, usize count) {
// 	ensure(count <= s.len, "Cannot skip more than string length");
// 	return String(&s.data[count], s.len - count);
// }

String str_clone(String s, Arena* a){
	String res = {};
	char* buf = arena_make(a, char, s.len);
	if(buf == NULL){ return res; }

	mem_copy_no_overlap(buf, s.v, s.len);

	res.v = (char const*)buf;
	res.len = s.len;

	return res;
}

cstring str_clone_to_cstring(String s, Arena* a){
	char* buf = arena_make(a, char, s.len + 1);
	if(buf){
		mem_copy(buf, s.v, s.len);
		buf[s.len] = 0;
	}
	return (cstring)buf;
}

#define MASKX 0x3f /* 0011_1111 */
#define MASK2 0x1f /* 0001_1111 */
#define MASK3 0x0f /* 0000_1111 */
#define MASK4 0x07 /* 0000_0111 */

#define CONT_LO 0x80
#define CONT_HI 0xbf

struct UTF8AcceptRange { u8 lo, hi; };
 
static const
struct UTF8AcceptRange utf8_accept_ranges[5] = {
	{0x80, 0xbf},
	{0xa0, 0xbf},
	{0x80, 0x9f},
	{0x90, 0xbf},
	{0x80, 0x8f},
};

static const u8 utf8_accept_sizes[256] = {
	0xf0,0xf0,0xf0,0xf0,0xf0,0xf0,0xf0,0xf0,0xf0,0xf0,0xf0,0xf0,0xf0,0xf0,0xf0,0xf0,
	0xf0,0xf0,0xf0,0xf0,0xf0,0xf0,0xf0,0xf0,0xf0,0xf0,0xf0,0xf0,0xf0,0xf0,0xf0,0xf0,
	0xf0,0xf0,0xf0,0xf0,0xf0,0xf0,0xf0,0xf0,0xf0,0xf0,0xf0,0xf0,0xf0,0xf0,0xf0,0xf0,
	0xf0,0xf0,0xf0,0xf0,0xf0,0xf0,0xf0,0xf0,0xf0,0xf0,0xf0,0xf0,0xf0,0xf0,0xf0,0xf0,
	0xf0,0xf0,0xf0,0xf0,0xf0,0xf0,0xf0,0xf0,0xf0,0xf0,0xf0,0xf0,0xf0,0xf0,0xf0,0xf0,
	0xf0,0xf0,0xf0,0xf0,0xf0,0xf0,0xf0,0xf0,0xf0,0xf0,0xf0,0xf0,0xf0,0xf0,0xf0,0xf0,
	0xf0,0xf0,0xf0,0xf0,0xf0,0xf0,0xf0,0xf0,0xf0,0xf0,0xf0,0xf0,0xf0,0xf0,0xf0,0xf0,
	0xf0,0xf0,0xf0,0xf0,0xf0,0xf0,0xf0,0xf0,0xf0,0xf0,0xf0,0xf0,0xf0,0xf0,0xf0,0xf0,
	0xf1,0xf1,0xf1,0xf1,0xf1,0xf1,0xf1,0xf1,0xf1,0xf1,0xf1,0xf1,0xf1,0xf1,0xf1,0xf1,
	0xf1,0xf1,0xf1,0xf1,0xf1,0xf1,0xf1,0xf1,0xf1,0xf1,0xf1,0xf1,0xf1,0xf1,0xf1,0xf1,
	0xf1,0xf1,0xf1,0xf1,0xf1,0xf1,0xf1,0xf1,0xf1,0xf1,0xf1,0xf1,0xf1,0xf1,0xf1,0xf1,
	0xf1,0xf1,0xf1,0xf1,0xf1,0xf1,0xf1,0xf1,0xf1,0xf1,0xf1,0xf1,0xf1,0xf1,0xf1,0xf1,
	0xf1,0xf1,0x02,0x02,0x02,0x02,0x02,0x02,0x02,0x02,0x02,0x02,0x02,0x02,0x02,0x02,
	0x02,0x02,0x02,0x02,0x02,0x02,0x02,0x02,0x02,0x02,0x02,0x02,0x02,0x02,0x02,0x02,
	0x13,0x03,0x03,0x03,0x03,0x03,0x03,0x03,0x03,0x03,0x03,0x03,0x03,0x23,0x03,0x03,
	0x34,0x04,0x04,0x04,0x44,0xf1,0xf1,0xf1,0xf1,0xf1,0xf1,0xf1,0xf1,0xf1,0xf1,0xf1,
};

RuneDecoded rune_decode(u8 const* buf, u32 buflen){
	RuneDecoded result = {};
	const RuneDecoded error = { .codepoint = RUNE_ERROR, .size = 1 };

	if(buflen < 1){
		return result;
	}

	u8 b0 = buf[0];
	u8 x = utf8_accept_sizes[b0];

	// ASCII or invalid
	if(x >= 0xf0){
		u32 mask = ((rune)(x) << 31) >> 31; // Either all 0's or all 1's to avoid branching
		result.codepoint = ((rune)(b0) & ~mask) | (RUNE_ERROR & mask);
		result.size = 1;
		return result;
	}

	u8 sz = x & 7;
	struct UTF8AcceptRange accept = utf8_accept_ranges[x >> 4];

	if(buflen < sz){
		return error;
	}

	u8 b1 = buf[1];
	if(b1 < accept.lo || accept.hi < b1){
		return error;
	}
	if(sz == 2){
		result.codepoint = ((rune)(b0 & MASK2) << 6) | ((rune)(b1 & MASKX));
		result.size = 2;
		return result;
	}

	u8 b2 = buf[2];
	if(b2 < CONT_LO || CONT_HI < b2){
		return error;
	}

	if(sz == 3){
		result.codepoint = ((rune)(b0 & MASK3) << 12) | ((rune)(b1 & MASKX) << 6) | (rune)(b2 & MASKX);
		result.size = 3;
		return result;
	}

	u8 b3 = buf[3];
	if(b3 < CONT_LO || CONT_HI < b3){
		return error;
	}

	result.codepoint = ((rune)(b0 & MASK4) << 18) | ((rune)(b1 & MASKX) << 12) | ((rune)(b2 & MASKX) << 6) | (rune)(b3 & MASKX);
	result.size = 4;
	return result;
}

RuneEncoded rune_encode(rune r){
	const u8 mask = 0x3f;
	RuneEncoded result = {};

	if(r <= 0x7f){ // 1-wide (ASCII)
		result.bytes[0] = (u8)r;
		result.size = 1;
		return result;
	}

	if(r <= 0x7ff){ // 2-wide
		result.bytes[0] = 0xc0 |  (u8)(r >> 6);
		result.bytes[1] = 0x80 | ((u8)(r) & mask);
		result.size = 2;
		return result;
	}

	// Surrogate or invalid -> Encode the error rune
	if((r > 0x10ffff) || ((0xd800 <= r) && (r <= 0xdfff))){
		r = 0xfffd;
	}

	if(r <= 0xffff){ // 3-wide
		result.bytes[0] = 0xe0 |  (u8)(r >> 12);
		result.bytes[1] = 0x80 | ((u8)(r >> 6) & mask);
		result.bytes[2] = 0x80 | ((u8)(r)      & mask);
		result.size = 3;
		return result;
	}
	else { // 4-wide
		result.bytes[0] = 0xf0 |  (u8)(r >> 18);
		result.bytes[1] = 0x80 | ((u8)(r >> 12) & mask);
		result.bytes[2] = 0x80 | ((u8)(r >> 6)  & mask);
		result.bytes[3] = 0x80 | ((u8)(r)       & mask);
		result.size = 4;
		return result;
	}
}

typedef struct StringFindResult StringFindResult;

struct StringFindResult {
	isize* v;
	usize  len;
};

isize str_find(String str, String sub, usize offset){
	if(sub.len > str.len){ return -1; }
	ensure(offset <= str.len, "Invalid search offset");

	for(usize i = offset; i <= (str.len - sub.len); i += 1){
		if(mem_compare(&str.v[i], sub.v, sub.len) == 0){
			return i;
		}
	}

	return -1;
}

StringFindResult str_find_all(String str, String sub, usize offset, Arena* arena){
	struct {
		isize* v;
		usize len;
		usize cap;
	} matches;

	matches.cap = 8;
	matches.len = 0;
	matches.v = arena_make(arena, usize, matches.cap);

	usize arena_restore = arena->offset;
	StringFindResult result = {0};

	while(1){
		isize pos = str_find(str, sub, offset);
		if(pos < 0){
			break;
		}

		/* Append match */ {
			if(matches.len >= matches.cap){
				usize new_cap = max(16, (matches.cap * 125) / 100);
				bool ok = arena_resize_array(arena, matches.v, new_cap);
				if(!ok){
					arena->offset = arena_restore;
					return result;
				}
				matches.cap = new_cap;
			}
			matches.v[matches.len] = pos;
			matches.len += 1;
		}

		offset = pos + 1;
		if(offset >= str.len){
			break;
		}
	}

	arena_resize_array(arena, matches.v, matches.len);
	result.v   = matches.v;
	result.len = matches.len;

	return result;
}

String str_repeat(String str, usize count, Arena* a){
	String res = {0};
	char* buf = arena_make(a, char, count * str.len);
	if(!buf){ return res; }

	for(usize i = 0; i < count; i += 1){
		usize offset = i * str.len;
		mem_copy(&buf[offset], str.v, str.len);
	}

	res.v = buf;
	res.len = str.len * count;
	return res;
	}

