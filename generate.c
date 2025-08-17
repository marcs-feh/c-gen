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
		usize new_cap = max(16, sb->cap * 2);
		void* new_data = arena_realloc_array(sb->arena, sb->buf, sb->cap, new_cap);
		if(!new_data){ return false; }
		sb->buf = new_data;
		sb->cap = new_cap;
	}

	mem_copy(&sb->buf[sb->len], s.v, s.len);
	sb->len += s.len;
	return true;
}

// String str_replace(String str, String sub, isize count, Arena* arena){usize restore = arena->offset;
// 	StringBuilder sb = str_builder_create(arena);

// 	str_find_all(str, sub, arena);
// 	while(count){
// 		isize pos = str_find();
// 		count -= 1;
// 	}
// }

#define $S(X) (int)(X).len, (X).v

typedef struct ByteBuffer ByteBuffer;

struct ByteBuffer {
	u8* v;
	usize len;
};

ByteBuffer file_read(String path, Arena* arena){
	FILE* handle = NULL;
	usize file_size = 0;
	ByteBuffer result = {0};
	usize restore_offset = arena->offset;

	/* Open file */ {
		ArenaRegion reg = arena_region_begin(arena);
		cstring path_temp = str_clone_to_cstring(path, arena);

		handle = fopen(path_temp, "rb");
		arena_region_end(reg);
	}

	if(!handle){ goto error; }

	/* Get file size */ {
		fseek(handle, 0, SEEK_END);
		usize end = ftell(handle);
		rewind(handle);
		usize begin = ftell(handle);
		file_size = end - begin;
	}

	result.v = arena_make(arena, u8, file_size + 1);
	if(!result.v){ goto error; }

	if(fread(result.v, 1, file_size, handle) < 0){
		goto error;
	}

	result.v[file_size] = 0;
	result.len = file_size;

	fclose(handle);

	return result;

error:
	fclose(handle);
	arena->offset = restore_offset;
	return result;
}

int main(){
	init();

	ByteBuffer file_raw = file_read(Str("cgen.c"), &main_arena);

	String file = {(char const*)file_raw.v, file_raw.len};

	String pattern = Str("\n");
	StringFindResult matches = str_find_all(file, pattern, 0, &main_arena);

	for(usize i = 0; i < matches.len; i++){
		String m = slice(file, (usize)(matches.v[i]), (usize)(matches.v[i] + pattern.len));
		printf("%td > ''%.*s''\n", matches.v[i], $S(m));
	}
	printf("Matched %td\n", matches.len);
}

