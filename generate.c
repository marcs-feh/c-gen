#include "cgen.c"

static Arena main_arena = {0};
static Arena scratch_arena = {0};

void init(){
	#define scratch_arena_size (1ull  * 1024ull * 1024ull)
	#define main_arena_size    (16ull * 1024ull * 1024ull)

	static u8 scratch_arena_memory[scratch_arena_size] = {0};
	static u8 main_arena_memory[scratch_arena_size] = {0};

	scratch_arena = arena_from_buffer(&scratch_arena_memory[0], scratch_arena_size);
	main_arena = arena_from_buffer(&main_arena_memory[0], main_arena_size);

	#undef scratch_arena_size
	#undef main_arena_size
}


isize str_find(String str, String sub){
	if(sub.len > str.len){ return -1; }

	for(usize i = 0; i <= (str.len - sub.len); i += 1){
		if(mem_compare(&str.v[i], sub.v, sub.len) == 0){
			return i;
		}
	}

	return -1;
}

usize str_find_all(String str, String sub, isize** matches_out, Arena* arena){
	struct {
		isize* v;
		usize len;
		usize cap;
	} matches;

	matches.cap = 2;
	matches.len = 0;
	matches.v   = arena_make(arena, usize, matches.cap);

	String current = str;

	isize pos = -2;
	while(1){
		pos = str_find(current, sub);
		if(pos < 0){
			break;
		}

		/* Append match */ {
			if(matches.len >= matches.cap){
				usize new_cap = max(16, matches.cap * 2);
				bool ok = arena_resize_array(arena, matches.v, new_cap);
				if(!ok){
					panic("Unimlpemnted");
				}
				matches.cap = new_cap;
			}
			matches.v[matches.len] = pos;
			matches.len += 1;
		}

		current = skip(current, (usize)pos + 1);
		if(current.len < sub.len){
			break;
		}
	}

	arena_resize(arena, matches.v, matches.len * sizeof(matches.v[0]));
	*matches_out = matches.v;
	return matches.len;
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

typedef struct StringBuilder StringBuilder;

struct StringBuilder {
	u8* buf;
	usize len;
	usize cap;
	Arena* arena;
};

StringBuilder str_builder_create(Arena* a){
	StringBuilder sb = {0};
	sb.arena = a;
	return sb;
}

bool str_builder_append(StringBuilder* sb, String s){
	if((sb->len + s.len) >= sb->cap){
		usize new_cap = max(16, (sb->cap * 100) / 50);
		void* new_data = arena_realloc_array(sb->arena, sb->buf, sb->cap, new_cap);
		if(!new_data){ return false; }
		sb->buf = new_data;
		sb->cap = new_cap;
	}

	mem_copy(&sb->buf[sb->len], s.v, s.len);
	sb->len += s.len;
	return true;
}


// String str_replace(String str, String sub, isize count, Arena* arena){
// 	usize restore = arena->offset;
// 	StringBuilder str_builder_create(arena);

// 	while(count){
// 		isize pos = str_find();
// 		count -= 1;
// 	}
// }

#define $S(X) (int)(X).len, (X).v

int main(){
	init();

	String s = Str("Hellope!");
	printf("String: '%.*s'\n", $S(s));
	s = take(s, s.len);

	int rep = 78;
	String repeated = str_repeat(s, rep, &main_arena);
	printf("Rep(%d): '%.*s'\n",rep, $S(repeated));


}