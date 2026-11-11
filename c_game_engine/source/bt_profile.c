#include "bt_platform_flags.h"
#include "bt_int_shared_types.h"
#include "bt_array.h"
#include "bt_assert.h"

#include "sokol/sokol_app.h"

#include "stb/stb_sprintf.h"

#if defined(BT_WINDOWS) 
static u64 bt_profile_timestamp() {
    LARGE_INTEGER counter;
    QueryPerformanceCounter(&counter);
    return (u64)counter.QuadPart;
}

static u64 bt_profile_frequency() {
    static LARGE_INTEGER freq;
    QueryPerformanceFrequency(&freq);
    return freq.QuadPart;
}
#else
#pragma error("implement non windows high res timing!")
#endif

typedef void (*bt_profile_start_scope)(const char *name, const char *file, const u32 line);
typedef void (*bt_profile_end_scope)(const char *name);

typedef enum bt_debug_profiler_event_type {
    BT_DEBUG_PROFILER_EVENT_TYPE_NONE,
    BT_DEBUG_PROFILER_EVENT_TYPE_BEGIN,
    BT_DEBUG_PROFILER_EVENT_TYPE_END,
} bt_debug_profiler_event_type;

#define BT_DEBUG_PROFILER_RECORDS_MAX       256
#define BT_DEBUG_PROFILER_ONGOING_EVENT_MAX 512

typedef struct bt_debug_profiler_event_t {
    bt_debug_profiler_event_type type;
    u64 ticks;
    const char *name;
} bt_debug_profiler_event_t;

typedef struct bt_debug_profiler_record_t {
    u64 start;
    u64 end;
    char name[32];
} bt_debug_profiler_record_t;

typedef struct bt_debug_profiler_t {
    // holds events that have begun but not ended
    bt_array_t *ongoing_events; // bt_debug_profiler_event_t
    
    // this frames finished records
    bt_array_t *records; // bt_debug_profiler_record_t 

    // cpu query frequency
    u64 platform_query_frequency;
} bt_debug_profiler_t;

// global debug profiler object
static bt_debug_profiler_t bt_debug_profiler;

static r64 bt_debug_profiler_ticks_to_ms(u64 ticks, u64 freq) {
    r64 result = ((r64)ticks * (r64)1000.f / (r64)freq);
    if(result > 15.f) {
        LOG_YELL("long profiler tick detected %.2fms", result);
    }
    return result;
}

static void bt_profile_print_entry(r64 ms, const char *name, u8 indent_count) {
    const char *str_template = "[%s]: %.06fms : %.04f fps";
    char str_template_buffer[32] = {0};

    char *st_temp = str_template_buffer;
    for(u8 i = 0; i < indent_count; ++i) {
        *st_temp++ = ' ';
    }
    bt_memcpy(st_temp, str_template, 26);
    r64 dt = sapp_frame_duration();
    LOG_YELL(st_temp, name, ms, 1.f / dt);
}

void bt_debug_profiler_begin(const char *name) {
    u16 idx = 0;
    bt_debug_profiler_event_t *event = (bt_debug_profiler_event_t *)bt_array_next_available(bt_debug_profiler.ongoing_events, &idx);
    if(event == NULL) {
        return;
    }

    if(idx >= bt_array_count(bt_debug_profiler.ongoing_events)) {
        LOG_YELL("profiler trying to begin an event but the found index is out of bounds!");
        return;
    }

    bt_memset(event, 0, sizeof(bt_debug_profiler_event_t));
    event->name = name;
    event->ticks = bt_profile_timestamp();
    event->type = BT_DEBUG_PROFILER_EVENT_TYPE_BEGIN;
    bt_array_commit_idx(bt_debug_profiler.ongoing_events, event, idx);
}

void bt_debug_profiler_end(const char *name, bt_bool broadcast) {
    if(name == NULL) return; // null name
    if(name[0] == '\0') return; // invalid name

    bt_debug_profiler_event_t *event = NULL;
    for(int i = 0; i < bt_array_count(bt_debug_profiler.ongoing_events); ++i) {
        event = bt_array_at(bt_debug_profiler.ongoing_events, i);
        
        // is valid event?
        if(event->type != BT_DEBUG_PROFILER_EVENT_TYPE_NONE) {
            if(bt_strcmp(name, event->name)) {
                u16 idx = 0;
                bt_debug_profiler_record_t *record = (bt_debug_profiler_record_t *)bt_array_next_available(bt_debug_profiler.records, &idx);
                if(record == NULL) {
                    LOG_PANIC("invalid record found in profiler records. this is bad");
                    return;
                }

                bt_memcpy(&record->name, name, bt_strlen(name));
                record->start = event->ticks;
                record->end = bt_profile_timestamp();
                bt_array_commit_idx(bt_debug_profiler.records, record, idx);

                if(broadcast) {
                    r64 ms = bt_debug_profiler_ticks_to_ms(record->end - record->start, bt_debug_profiler.platform_query_frequency);
                    bt_profile_print_entry(ms, record->name, 0);
                }
                bt_array_clear_at(bt_debug_profiler.ongoing_events, i);      
                return;
            }
        }
    }
}

void bt_debug_profiler_init() {
    bt_debug_profiler.ongoing_events = bt_array_make(BT_DEBUG_PROFILER_RECORDS_MAX, sizeof(bt_debug_profiler_event_t), BT_ARRAY_BUFFER_TYPE_GAME);
    bt_debug_profiler.records = bt_array_make(BT_DEBUG_PROFILER_ONGOING_EVENT_MAX, sizeof(bt_debug_profiler_record_t), BT_ARRAY_BUFFER_TYPE_GAME);

    if(bt_array_move_walking_ptr_to_last(bt_debug_profiler.ongoing_events) == bt_false) {
        LOG_PANIC("failed to initialize profiler events!");
    }

    if(bt_array_move_walking_ptr_to_last(bt_debug_profiler.records) == bt_false) {
        LOG_PANIC("failed to initialize profiler records!");
    }

    bt_debug_profiler.platform_query_frequency = bt_profile_frequency();
}

void bt_debug_profiler_frame(bt_bool print) {
    if(print == bt_true) {
        printf("\n");
        printf("========================================================================================================================\n");
        printf(" BT PROFILE\n");
        printf("========================================================================================================================\n");

        for(int i = 0; i < bt_array_count(bt_debug_profiler.records); ++i) {
            bt_debug_profiler_record_t *record = (bt_debug_profiler_record_t *)bt_array_at(bt_debug_profiler.records, i);
            if(record->name[0] == '\0') {
                // no name record
                continue;
            }

            if(record->start > 0 && record->end > 0) {
                if(record->start > record->end) {
                    LOG_YELL("cannot handle record! start time is greater than end time.");
                    return;
                }

                r64 ms = bt_debug_profiler_ticks_to_ms(record->end - record->start, bt_debug_profiler.platform_query_frequency);
                bt_profile_print_entry(ms, record->name, 0);
            }
        }

        printf("========================================================================================================================\n");
    }
   
    bt_array_reset(bt_debug_profiler.records, bt_true);
}
