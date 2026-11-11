#include "bt_int.h"
#include "bt_platform_flags.h"
#include "bt_assert.h"

#define BT_ARRAY_MAIN_BUFFER_ALLOCATION_SIZE megabytes(512)
#define BT_ARRAY_FRAME_BUFFER_ALLOCATION_SIZE megabytes(3) // 3MB

#define BT_ARRAY_EDITOR_BUFFER_ALLOCATION_SIZE gigabytes(1) // 1GB
#define BT_ARRAY_EDITOR_FRAME_BUFFER_ALLOCATION_SIZE megabytes(32) // 32MB

// this is large but "reset" often
#define BT_ARRAY_IMPORTER_BUFFER_ALLOCATION_SIZE gigabytes(5) // 5GB

#include "bt_array.h"

#include "bt_profile.h"

#define BT_ARRAY_DEPOT_COUNT_MAX kilobytes(2) // 100% arbitrary -- this is for _all_ buffers
static bt_array_t *bt_array_depot;

// for long term storage
typedef bt_array_pointers_t bt_array_allocator_persistant_t;

// general purpose "on demand" allocator with no expected use
typedef bt_array_pointers_t bt_array_allocator_t;

// this is a short term buffer
typedef bt_array_pointers_t bt_array_allocator_transient_t;

// main buffers:
// 1. generally speaking, these are the "runtime" buffers
// as in, expected main_buffer is to handle the "main" loading
// portion of asset loading and creation
// 2. where frame_buffer will be better for immediate memory
// storage.
static bt_array_allocator_persistant_t array_main_buffer;
static bt_array_allocator_transient_t array_frame_buffer;

// 3. 'editor' is a runtime buffer, but it is not 
// storing (in RAM) the actual game assets. just representations of them. 
// editor memory will be the same as 'main' buffers but used differently 
// and excluded from 'shipping'/ 'no editor' builds.
static bt_array_allocator_persistant_t array_editor_main_buffer;
static bt_array_allocator_transient_t array_editor_frame_buffer;

// 4. 'importer' is a runtime but temporarily active buffer. it is
// used for getting raw assets processed and transformed into 
// bt_type such as fbx -> mesh, png -> text, wav -> audio, etc
static bt_array_allocator_persistant_t array_importer_main_buffer;

// 4. the idea of seperating these is, there is a very clear line to what is allocating
// what. 

// forward declare
static bt_bool bt_array_and_idx_valid(bt_array_t *arr, u32 idx);

// array util
 u8 *bt_memset(u8 *ptr, u8 v, u64 size) {
	 u8 *t = ptr;
    while(t - ptr < size) {*t++ = v;}
    return ptr;
}

void bt_memcpy(u8 *dest, u8 *src, u64 size) {
    u8 *d = dest;
    u8 *s = src;
    do {
        *d++ = *s++;
    } while(d - dest < size);

    for(int i = 0; i < size; ++i) {
        if(dest[i] != src[i]) {
            LOG_YELL("invalid memcpy!");
        }
    }
}

bt_bool bt_memcmp(u8 *a, u8 *b, u64 size) {
	if (size == 0) LOG_PANIC("invalid size [0] for memcmp");

    u8 *aa = a;
    u8 *bb = b;
    while(aa - b < size) {
        if(*aa++ != *bb++) {
            return bt_false;
        }
    }
    return bt_true;
}

u16 bt_strlen(u8 *str) {
    if(str == NULL) {
        LOG_YELL("invalid string for strlen");
        return 0;
    }

    u8 *s = str;
    for(;;) {
        if(*s++ == '\0') { break; }
        // give it 65k-ish iterations
        if(s - str >= UINT16_MAX) { LOG_PANIC("bt_strlen runaway!"); return 0; };
    } 
    return (u16)(s - str);
}

bt_bool bt_strcmp(u8 *lstr, u8 *rstr) {
    const u32 llen = bt_strlen(lstr);
    const u32 rlen = bt_strlen(rstr);

    // different lengths, not equal
    if(llen != rlen) {
        return bt_false;
    }

    u8 *l = lstr;
    u8 *r = rstr;

    // check each char
    for(int i = 0; i < llen; ++i) {
        if(l[i] != r[i]) {
            // dont match
            return bt_false;
        }
    }

    return bt_true;
}

u8 *bt_substr(u8 *source, u8 *sub) {
    u16 source_len = bt_strlen(source);
    u16 sub_len = bt_strlen(sub);

    u8 *src = source;
    u8 *s = sub;

    u8 found_sub_str = 0;
    while(src < source + source_len) {
        if(*src++ == *s++) {
            found_sub_str = 1;
            if((s - sub) + 1 >= sub_len) {
                break;
            }
        } else {
            found_sub_str = 0;
            s = sub;
        }
    }

    if(found_sub_str) {
        return src - sub_len;
    } 
    return NULL;

    /*
    for(int i = 0; i < source_len; ++i) {
        u16 count = 0;
        for(int j = 0; j < sub_len; ++i) {
            if(source[i] == sub[j]) {
                ++count;
                continue;
            }

            if(count == sub_len) {
                return &source[i];
            }
        }
    }
    return NULL;
    */
}

static bt_bool bt_array_and_idx_valid(bt_array_t *arr, u32 idx) {
    if(arr == NULL || arr->ptr == NULL) return                          bt_false; // bad memory
    if (arr->type_size <= 0) return                                     bt_false; // invalid type_size
    u32 count = arr->walking > arr->ptr ? arr->walking - arr->ptr : 0;
    if(count == 0) return                                               bt_true;  // valid but empty array
    if(idx < 0 || idx >= count) return                                  bt_false; // bad idx into valid memory
    return bt_true;
}
// -- array util

bt_bool bt_array_is_valid(bt_array_t *arr) {
    return bt_array_and_idx_valid(arr, 0);
}

void bt_array_mark_dirty(bt_array_t *arr) {
    arr->is_dirty = bt_true;
}

const char *bt_array_buffer_type_as_string(bt_array_buffer_type buffer_type) {
    static char buffer[255] = {0};
    bt_memset(buffer, 0, 255);
    char *ptr = &buffer[0];

    if(buffer_type & BT_ARRAY_BUFFER_TYPE_GAME) {
        bt_memcpy(ptr, "GAME", 4);
        ptr += 4;
    }
    if(buffer_type & BT_ARRAY_BUFFER_TYPE_EDITOR) {
        bt_memcpy(ptr, "EDITOR", 6);
        ptr += 6;
    }
    if(buffer_type & BT_ARRAY_BUFFER_TYPE_IMPORTER) {
        bt_memcpy(ptr, "IMPORTER", 8);
        ptr += 8;
    }
    if(buffer_type & BT_ARRAY_BUFFER_TYPE_FRAME) {
        bt_memcpy(ptr, "-FRAME", 6);
        ptr += 6;
    }
    return buffer;
}


void bt_array_init() {
#if defined(BT_WINDOWS)
    array_main_buffer.ptr = (u8*)VirtualAlloc(0, BT_ARRAY_MAIN_BUFFER_ALLOCATION_SIZE, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    array_frame_buffer.ptr = (u8*)VirtualAlloc(0, BT_ARRAY_FRAME_BUFFER_ALLOCATION_SIZE, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    array_editor_main_buffer.ptr = (u8*)VirtualAlloc(0, BT_ARRAY_EDITOR_BUFFER_ALLOCATION_SIZE, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    array_editor_frame_buffer.ptr = (u8*)VirtualAlloc(0, BT_ARRAY_EDITOR_BUFFER_ALLOCATION_SIZE, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    array_importer_main_buffer.ptr = (u8*)VirtualAlloc(0, BT_ARRAY_IMPORTER_BUFFER_ALLOCATION_SIZE, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);

    // depot
    bt_array_depot = (bt_array_t *)VirtualAlloc(0, BT_ARRAY_DEPOT_COUNT_MAX * sizeof(bt_array_t), MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
#elif defined(BT_LINUX)
    array_main_buffer.ptr = (u8*)mmap(NULL, BT_ARRAY_MAIN_BUFFER_ALLOCATION_SIZE, PROT_READ | PROT_WRITE, MAP_ANONYMOUS | MAP_PRIVATE, -1, 0);
    array_frame_buffer.ptr = (u8*)mmap(NULL, BT_ARRAY_FRAME_BUFFER_ALLOCATION_SIZE, PROT_READ | PROT_WRITE, MAP_ANONYMOUS | MAP_PRIVATE, -1, 0);
    array_editor_main_buffer.ptr = (u8*)mmap(NULL, BT_ARRAY_EDITOR_BUFFER_ALLOCATION_SIZE, PROT_READ | PROT_WRITE, MAP_ANONYMOUS | MAP_PRIVATE, -1, 0);
    array_editor_frame_buffer.ptr = (u8*)mmap(NULL, BT_ARRAY_EDITOR_BUFFER_ALLOCATION_SIZE, PROT_READ | PROT_WRITE, MAP_ANONYMOUS | MAP_PRIVATE, -1, 0);
    array_importer_main_buffer.ptr = (u8*)mmap(NULL, BT_ARRAY_IMPORTER_BUFFER_ALLOCATION_SIZE, PROT_READ | PROT_WRITE, MAP_ANONYMOUS | MAP_PRIVATE, -1, 0);

    // depot
    bt_array_depot = (bt_array_t*)mmap(NULL, BT_ARRAY_DEPOT_COUNT_MAX * sizeof(bt_array_t), PROT_READ | PROT_WRITE, MAP_ANONYMOUS | MAP_PRIVATE, -1, 0);
#else
    #pragma error("not implemeneted -- probably malloc")
#endif

    // main
    array_main_buffer.walking = array_main_buffer.ptr;
    array_main_buffer.end = array_main_buffer.ptr + BT_ARRAY_MAIN_BUFFER_ALLOCATION_SIZE - 1;

    // main -> frame
    array_frame_buffer.walking = array_frame_buffer.ptr;
    array_frame_buffer.end = array_frame_buffer.ptr + BT_ARRAY_FRAME_BUFFER_ALLOCATION_SIZE - 1;

    // editor
    array_editor_main_buffer.walking = array_editor_main_buffer.ptr;
    array_editor_main_buffer.end = array_editor_main_buffer.ptr + BT_ARRAY_EDITOR_BUFFER_ALLOCATION_SIZE - 1;

    // editor -> frame
    array_editor_frame_buffer.walking = array_editor_frame_buffer.ptr;
    array_editor_frame_buffer.end = array_editor_frame_buffer.ptr + BT_ARRAY_EDITOR_BUFFER_ALLOCATION_SIZE - 1;

    // importer
    array_importer_main_buffer.walking = array_importer_main_buffer.ptr;
    array_importer_main_buffer.end = array_importer_main_buffer.ptr + BT_ARRAY_IMPORTER_BUFFER_ALLOCATION_SIZE - 1;
}

void bt_array_frame() {
    array_frame_buffer.walking = array_frame_buffer.ptr; 
    array_editor_frame_buffer.walking = array_editor_frame_buffer.ptr; 
    
    for(u32 i = 0; i < BT_ARRAY_DEPOT_COUNT_MAX; ++i) {
        bt_array_t *arr = &bt_array_depot[i];
        if(arr->is_dirty) {
            // there is a step here im skipping, when it comes to freeing the actually memory.
            // this is about recycling bt_array_t pointers not the memory they point to
            
            arr->ptr = NULL;
            arr->walking = NULL;
            arr->end = NULL;
            arr->is_dirty = bt_false;
            arr->buffer_array = BT_ARRAY_BUFFER_TYPE_NONE;
            arr->type_size = 0;
        }
    }
}

void bt_array_shutdown() {
#if defined(BT_WINDOWS)
    VirtualFree(array_main_buffer.ptr, 0, MEM_FREE | MEM_RELEASE);
    VirtualFree(array_frame_buffer.ptr, 0, MEM_FREE | MEM_RELEASE);
    VirtualFree(array_editor_main_buffer.ptr, 0, MEM_FREE | MEM_RELEASE);
    VirtualFree(array_editor_frame_buffer.ptr, 0, MEM_FREE | MEM_RELEASE);
    VirtualFree(array_importer_main_buffer.ptr, 0, MEM_FREE | MEM_RELEASE);
    VirtualFree(array_importer_main_buffer.ptr, 0, MEM_FREE | MEM_RELEASE);

    // depot
    VirtualFree(bt_array_depot, 0, MEM_FREE | MEM_RELEASE);

#elif defined(BT_LINUX)
    munmap(array_main_buffer.ptr, BT_ARRAY_MAIN_BUFFER_ALLOCATION_SIZE);
    munmap(array_main_frame_buffer.ptr, BT_ARRAY_FRAME_BUFFER_ALLOCATION_SIZE);
    munmap(array_editor_buffer.ptr, BT_ARRAY_EDITOR_BUFFER_ALLOCATION_SIZE);
    munmap(array_editor_frame_buffer.ptr, BT_ARRAY_EDITOR_FRAME_BUFFER_ALLOCATION_SIZE);
    munmap(array_importer_main_buffer.ptr, BT_ARRAY_IMPORTER_BUFFER_ALLOCATION_SIZE);

    munmap(bt_array_depot, 0, BT_ARRAY_DEPOT_MAX_SIZE * sizeof(bt_array_t));
#else
    #pragma error("not implemented -- probably use malloc")
#endif
}

// this gives back a _whole_ internal buffer. like all of the game buffer or all of the editor_frame buffer
// this is _NOT_ how to make new arrays. see : bt_array_t *bt_array_make(u32 count, u16 type_size, bt_array_buffer_type buffer_type)
static bt_array_t *bt_array_internal_find_buffer(u32 *remaining_size, bt_array_buffer_type buffer_type) {
    // is a request for a "game" or "runtime" buffer. this is the intended "final" path for playing the game
    // ideally cooked builds will only have this buffer
    if(buffer_type & BT_ARRAY_BUFFER_TYPE_GAME) {
        if(buffer_type & BT_ARRAY_BUFFER_TYPE_FRAME) {
            *remaining_size = array_frame_buffer.ptr != array_frame_buffer.walking ? array_frame_buffer.walking - array_frame_buffer.ptr : array_frame_buffer.end - array_frame_buffer.ptr;
            return &array_frame_buffer;
        } else {
            *remaining_size = array_main_buffer.ptr != array_main_buffer.walking ? array_main_buffer.walking - array_main_buffer.ptr : array_main_buffer.end - array_main_buffer.ptr;
            return &array_main_buffer;
        }
    // is a request for editor only buffer (used for saving scenes, assets, general creation and "editor" type utils/tools)
    } else if(buffer_type & BT_ARRAY_BUFFER_TYPE_EDITOR) {
        if(buffer_type & BT_ARRAY_BUFFER_TYPE_FRAME) {
            *remaining_size = array_editor_frame_buffer.ptr != array_editor_frame_buffer.walking ? array_editor_frame_buffer.walking - array_editor_frame_buffer.ptr : array_editor_frame_buffer.end - array_editor_frame_buffer.ptr;
            return &array_editor_frame_buffer;
        } else {
            *remaining_size = array_editor_main_buffer.ptr != array_editor_main_buffer.walking ? array_editor_main_buffer.walking - array_editor_main_buffer.ptr : array_editor_main_buffer.end - array_editor_main_buffer.ptr;
            return &array_editor_main_buffer;
        }
    // is a temporary and _LARGE_ buffer used for importing and processing raw assets
    // this includes things like images, fbx, wav, etc.
    } else if(buffer_type & BT_ARRAY_BUFFER_TYPE_IMPORTER) {
        if(buffer_type & BT_ARRAY_BUFFER_TYPE_FRAME) {
            LOG_PANIC("importer does not support frame buffers");
            return NULL;
        } else {
           *remaining_size = array_importer_main_buffer.ptr != array_importer_main_buffer.walking ? array_importer_main_buffer.walking - array_importer_main_buffer.ptr : array_importer_main_buffer.end - array_importer_main_buffer.ptr;
           return &array_importer_main_buffer;
        }
    } else {
        LOG_PANIC("invalid buffer type!");
    }
}

bt_array_t *bt_array_make(u32 count, u16 type_size, bt_array_buffer_type buffer_type) {
    if(type_size == 0 || count == 0) {
        LOG_YELL("cant make an array with type size of 0 or count of 0");
        return NULL;
    }

    if(buffer_type == BT_ARRAY_BUFFER_TYPE_NONE) {
        LOG_PANIC("cannot make array of none buffer type");
        return NULL;
    }

    bt_array_t *result = NULL;
    u32 out_idx = 0;

    // try and find next
    u32 look_count = 0;
    for(u32 i = 0; i < BT_ARRAY_DEPOT_COUNT_MAX; ++i) {
        if(bt_array_depot[i].ptr == NULL) {
            result = &bt_array_depot[i];
            out_idx = i;
            break;
        }
        ++look_count;
    }
    
    if(result) {
        static u32 unused = 0;
        // find whichever buffer it is being asked for
        bt_array_t *internal_array = bt_array_internal_find_buffer(&unused, buffer_type);
        if(internal_array == NULL) {
            LOG_PANIC("cannot find internal buffer for %s", bt_array_buffer_type_as_string(buffer_type));
            return NULL;
        }

        // init result with mem
        result->ptr = internal_array->walking;
        *result->ptr = 0; // this is important. dont delete again
        result->walking = result->ptr;
        result->end = result->ptr + (type_size * count);
        result->type_size = type_size;
        result->is_dirty = false;
        result->buffer_array = buffer_type;

        // adjust back buffer range(s)
        internal_array->walking += type_size * count;
        *internal_array->walking++ = 0;

        if(internal_array->walking >= internal_array->end) {
            LOG_PANIC("array out of memory!");
            return NULL;
        }
    }else {
		LOG_PANIC("out of arrays! tell me if you see this");
        return NULL;
	}

    return result;
}

bt_array_t *bt_array_make_from_other(bt_array_t *other, u32 count, u16 type_size) {
    const u32 other_size = bt_array_length(other);
    if(other_size < count * type_size) {
        LOG_YELL("cannot allocate sub array. original array does not have enough space!. asked for: %d. array has %d", count * type_size, other_size);
        return NULL;
    }

    __debugbreak(); // not sure why i stopped here: todo
}

bt_bool bt_array_reset(bt_array_t *arr, bt_bool keep_walking_position) {
    // quick valid
    if(bt_array_is_valid(arr) == bt_false) {
        return bt_false;
    }

    // write the whole array 0
    for(u32 i = 0; i < bt_array_count(arr); ++i) {
        u8 *at = bt_array_at(arr, i);
        bt_memset(at, 0, arr->type_size);
    }

    // if the request to keep_walking_position is false, reset it to ->ptr
    if(bt_false == keep_walking_position) {
        arr->walking = arr->ptr;
    }
    return bt_true;
}

bt_bool bt_array_clear_at(bt_array_t *arr, u32 idx) {
    if(bt_array_is_valid(arr) == bt_false) {
        return bt_false;
    }

    if(idx >= bt_array_length(arr)) {
        return bt_false;
    }

    bt_memset(&arr->ptr[idx * arr->type_size], 0, arr->type_size);
}

bt_bool bt_array_return(bt_array_t *arr) {
	if (arr && arr->ptr) {
		for (u32 i = 0; i < BT_ARRAY_DEPOT_COUNT_MAX; ++i) {
			if (arr == &bt_array_depot[i]) {
				// this just marks this memory as "unused" in a way.
				// memory "cleanup" will sort the buffers
				arr->is_dirty = bt_true;
				return bt_true;
			}
		}
	}
	LOG_TELL("trying to free array pointer that doesnt exist in array storage");
	return bt_false;
}

bt_bool bt_array_push(bt_array_t *arr, u8 *in) {
    if(arr->walking < arr->end && arr->walking >= arr->ptr) {
        bt_memcpy(arr->walking, in, arr->type_size);
        arr->walking += arr->type_size;
        
        if(arr->walking > arr->end) {
            LOG_PANIC("add realloc in bt_array_push");
            return bt_false;
        }
        return bt_true;
    }
    LOG_YELL("unable to push array. array out of space");
    return bt_false;
}

const u8 *bt_array_next_available(bt_array_t *arr, u16 *out_idx) {
    u16 idx = 0;

    u8 *ptr = &arr->ptr[idx];
    for(;;) {
        u8 *curr_ptr = &arr->ptr[idx * arr->type_size];

        // if the current ptr has gone into the next without
        // idx being incremented. this field is empty, return it.
        if(ptr > curr_ptr + arr->type_size) {
            *out_idx = idx;
            return &arr->ptr[idx * arr->type_size];
        }

        // ran out of array space
        // break loop and return NULL
        if(ptr >= arr->end) {
            LOG_YELL("failed to get any available memory in array");
            break;
        }

        // soon as a non empty is found, jump to the next section
        // and increment the idx, signaling the advancement for next loop
        if(*ptr++ != '\0') {
            u16 diff = ptr - &arr->ptr[idx * arr->type_size];
            u16 to_next_block = arr->type_size - diff;
            ptr += to_next_block;
            ++idx;
        }
    }
    out_idx = UINT16_MAX;
    return NULL;
}

const u8 *bt_array_next(bt_array_t *arr) {
    if(arr->walking < arr->end) {
        return arr->walking;
    }
    LOG_PANIC("array out of bounds!");
}

bt_bool bt_array_commit(bt_array_t *arr, u8 *in) {   
    if(arr->walking != in) {
        LOG_PANIC("trying to write memory in an array that is not part of that array!");
        return bt_false;
    }

    arr->walking += arr->type_size;
    return bt_true;
}

bt_bool bt_array_commit_idx(bt_array_t *arr, u8 *in, u16 idx) {
    // if idx is 0, all is well

    // otherwise, check its bounds and yell if needed
    if(idx > 0 && idx >= bt_array_count(arr)) {
        LOG_YELL("trying to commit to an array but index is out of range of that array %d", idx);
        return bt_false;
    }

    // get the ptr from the index of the array
    u8 *ptr = &arr->ptr[idx * arr->type_size];

    // reminder: the memory that is coming in was given out as _const_
    // the changes done on the other end of the request of memory are not perminent 
    // until commit is called

    // check that the pointer coming back in to be written is the _same_ pointer
    // as the one at the array index. this is by design. it allows
    // the array system to decide if/when to write the memory
    if(in != ptr) {
        LOG_PANIC("trying to write memory in an array at index %d that is not part of that array!", idx);
        return bt_false;
    }

    // write memory in
    bt_memcpy(&arr->ptr[arr->type_size * idx], in, arr->type_size);

    // update the walking pointer so it is never "behind" the idx being set
    if(arr->walking < &arr->ptr[arr->type_size * idx]) {
        arr->walking = &arr->ptr[arr->type_size * idx];
    }

    return bt_true;
}

bt_bool bt_array_push_elements(bt_array_t *arr, u8 *in, u16 count) {
    if(arr->type_size > 0 && arr->ptr != NULL) {

        u64 size = count * arr->type_size;
        if(!size) LOG_PANIC("error pushing elements to arr. type_size or count is 0");

        u8 *start = arr->ptr;
        u8 *end = arr->ptr + size;

        u8 *src = in;
        while(start != end) {*start++ = *src++;}
        arr->walking = end;
        return bt_true;
    }
    return bt_false;
}

bt_bool bt_array_move_walking_count(bt_array_t *arr, u16 count) {
    bt_bool result = bt_false;
    if(count < 0) {
        LOG_TELL("trying to move array walking pointer by less than 0");
        return result;
    }

    if(bt_array_is_valid(arr)) {
        if(arr->walking + (count * arr->type_size) > arr->end) {
            LOG_YELL("unable to move walking pointer. not enough space!");
            return false;
        }

        if(count == 0) {
            arr->walking = arr->ptr;
        } else {
            arr->walking += (count * arr->type_size);
        }
        result = bt_true;
    }

    return result;
}

bt_bool bt_array_reset_walking_ptr(bt_array_t *arr) {
    if(bt_array_is_valid(arr) == bt_true) {
        arr->walking = arr->ptr;
        return bt_true;
    }
    return bt_false;
}

void bt_array_move_walking_sized(bt_array_t *arr, u32 size) {
    if(size <= 0) {
        LOG_TELL("cant move walking ptr zero size");
        return;
    }

    if(arr->walking + size >= arr->end) {
        LOG_YELL("cannot move walking pointer by bytes. out of space.");
        return;
    }

    arr->walking += size;
}

u32 bt_array_count(bt_array_t *arr) {
    u32 len = bt_array_length(arr);
    return len > 0 ? len / arr->type_size : 0;
}

u32 bt_array_type_size(bt_array_t *arr) {
    return arr->type_size;
}

u32 bt_array_total_count(bt_array_t *arr) {
    if(bt_array_is_valid(arr)) {
        return (arr->end - arr->ptr) / arr->type_size;
    }
    return 0;
}

const u8 *bt_array_at(bt_array_t *arr, u32 idx) {
    if(bt_array_and_idx_valid(arr, idx)) {
        return &arr->ptr[idx * arr->type_size];
    }
	LOG_PANIC("trying to access element of array but array is not valid!");
	return NULL;
}

const u8 *bt_array_ptr_read_only(bt_array_t *arr) {
    if(bt_array_and_idx_valid(arr, 0)) {
        return arr->ptr;
    }
    LOG_PANIC("trying to access ptr of array but array is not valid!");
    return NULL;
}

u8 *bt_array_ptr(bt_array_t *arr) {
    if(bt_array_and_idx_valid(arr, 0)) {
        #if 0 // array raw ptr warning
        LOG_TELL("you are getting the raw u8 pointer from an array. going out of range or a bad memory operation can ruin _ALL_ memory used");
        #endif
        return arr->ptr;
    }
    LOG_YELL("trying to access ptr of array but array is not valid!");
    return NULL;
}

const u8 *bt_array_last(bt_array_t *arr) {
    u8 *r = arr->walking;
    r -= arr->type_size;
    return r;
}

u32 bt_array_pop(bt_array_t *arr) {
    if(bt_array_is_valid(arr)) {
        if(arr->walking > arr->ptr) {
            arr->walking -= arr->type_size;
        }
        return bt_array_count(arr);
    }
    return 0;
}

u32 bt_array_length(bt_array_t *arr) {
    if(bt_array_is_valid(arr)) {
        return arr->walking > arr->ptr ? arr->walking - arr->ptr : 0;
    }
    return 0;
}

bt_bool bt_array_move_walking_ptr_to_last(bt_array_t *arr) {
    if(bt_array_is_valid(arr)) {
        arr->walking = arr->end;
        return bt_true;
    }
    return bt_false;
}