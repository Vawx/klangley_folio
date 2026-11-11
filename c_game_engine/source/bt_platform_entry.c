
#include "bt_platform_flags.h"
#include "bt_assert.h"
#include "bt_directory.h"
#include "bt_ecs.h"
#include "bt_array.h"
#include "bt_profile.h"
#include "bt_physics.h"
#include "bt_camera.h"

// if at anypoint there is a need for another platform that sokol doesnt exist, 
// it would need its own entry and setup similar to this.

#define SOKOL_IMPL
#if defined(BT_WINDOWS)
#pragma message("bt_platform_gfx: sokol_d3d11")
#define SOKOL_D3D11
#elif defined(BT_LINUX)
#pragma message("bt_platform_gfx: sokol_vulkan")
#define SOKOL_VULKAN
#elif defined(BT_ANDROID)
#pragma message("bt_platform_gfx: sokol_glcore")
#define SOKOL_GL_COLRE
#endif

#include "bt_platform_gfx.h"

#define SOKOL_APP_IMPL
#include "sokol/sokol_app.h"

#define SOKOL_IMPL
#include "sokol/sokol_time.h"

#include "bt_platform_entry_shared_types.h"

typedef struct bt_sokol_input_event_t {
	bt_sokol_input_action action;
	bt_sokol_input_device device_type;

	union {
		struct {
			bt_key keycode;
		};
		struct {
			bt_mouse_button mouse;
		};
	};

	bt_sokol_input_mod modifiers;

	s16 mouse_x;
	s16 mouse_y;
	s8 mouse_x_delta;
	s8 mouse_y_delta;
	s32 frame_id;
} bt_sokol_input_event_t;

typedef void (*bt_sokol_frame_bind_func)(r32 dt);

#define BT_SOKOL_FRAME_BINDING_LIMIT 32 // 32 each, pre phys, frame, and post phys
typedef struct bt_sokol_frame_func_binding_t {
	bt_sokol_frame_bind_func func[BT_SOKOL_FRAME_BINDING_LIMIT];
	u32 count;
} bt_sokol_frame_func_binding_t;

#define BT_SOKOL_MAX_FRAME_INPUT_EVENTS 16

typedef struct bt_platform_globals_sokol_globals_t {
    char root_dir[255];
    u32 root_dir_len;

	// this is per frame, not total.
	bt_sokol_input_event_t input_events[BT_SOKOL_MAX_FRAME_INPUT_EVENTS];

	// pre_physics is like a "normal" tick function    
	bt_sokol_frame_func_binding_t pre_phys_frame_funcs;

	// happens _after_ physics and before rendering
	bt_sokol_frame_func_binding_t post_phys_frame_funcs;

	// happens after rendering
	bt_sokol_frame_func_binding_t frame_end_funcs;

	// global members
	s16 mouse_x;
	s16 mouse_y;
	s16 mouse_dx;
	s16 mouse_dy;
	s8 mouse_scroll_x;
	s8 mouse_scroll_y;

	u16 window_width;
	u16 window_height;

	u8 input_frozen;
} bt_platform_globals_sokol_globals_t;

static bt_platform_globals_sokol_globals_t bt_platform_globals;

#define BT_INPUT_KEY_STATE(device, in_action, code, rst) \
for (int i = 0; i < BT_SOKOL_MAX_FRAME_INPUT_EVENTS; ++i) { \
	if (bt_platform_globals.input_events[i].device_type != device) { \
		continue; \
	} \
	if (bt_platform_globals.input_events[i].action != in_action) { \
		continue; \
	} \
	if (bt_platform_globals.input_events[i].keycode != code) { \
		continue; \
	} \
	rst = true; \
	break; \
}\

#define BT_INPUT_MOUSE_BUTTON_STATE(device, in_action, button, rst) \
for (int i = 0; i < BT_SOKOL_MAX_FRAME_INPUT_EVENTS; ++i) { \
	if (bt_platform_globals.input_events[i].device_type == (BT_INPUT_DEVICE_NONE)) { \
		continue; \
	} \
	if (bt_platform_globals.input_events[i].device_type != device) { \
		continue; \
	} \
	if (bt_platform_globals.input_events[i].action != in_action) { \
		continue; \
	} \
	if (bt_platform_globals.input_events[i].mouse != button) { \
		continue; \
	} \
	rst = true; \
}\

#define INPUT_EVENT_EMPTY(event) \
event.action = BT_INPUT_ACTION_NONE; \
event.device_type = BT_INPUT_DEVICE_NONE; \
event.keycode = BT_KEY_INVALID; \
event.mouse = BT_MOUSE_BUTTON_NONE; \
event.mouse_x = 0; \
event.mouse_y = 0; \
event.mouse_x_delta = 0; \
event.mouse_y_delta = 0; \
event.frame_id = 0; \

static void bt_platform_globals_sokol_log(const char *tag, u32 log_level, u32 log_item_id, const char *message_or_null, u32 line_nr, const char *filename_or_null, void *user_data) {
	if (log_level == 0) {
#if defined(BT_WINDOWS)
		char message[255] = {0};
		sprintf(&message[0], "closing with panic error: %s", message_or_null != NULL ? message_or_null : "none");
		MessageBox((HWND)sapp_win32_get_hwnd(), message, "close", MB_YESNO | MB_ICONQUESTION);
#endif
	} else {
		printf("sokol_log[%d]: %s", log_level, message_or_null != NULL ? message_or_null : "none");
	}
}

static bt_bool bt_sokol_key_pressed(bt_key k) {
	bt_bool rst = bt_false;
	BT_INPUT_KEY_STATE(BT_INPUT_DEVICE_KEYBOARD, BT_INPUT_ACTION_PRESSED, k, rst);
	return rst;
}

static bt_bool bt_sokol_key_held(bt_key k) {
	bt_bool rst = bt_false;
	BT_INPUT_KEY_STATE(BT_INPUT_DEVICE_KEYBOARD, BT_INPUT_ACTION_HELD, k, rst);
	return rst;
}

static bt_bool bt_sokol_key_released(bt_key k) {
	bt_bool rst = bt_false;
	BT_INPUT_KEY_STATE(BT_INPUT_DEVICE_KEYBOARD, BT_INPUT_ACTION_RELEASED, k, rst);
	return rst;
}

static bt_bool bt_sokol_button_pressed(bt_mouse_button k) {
	bt_bool rst = bt_false;
	BT_INPUT_MOUSE_BUTTON_STATE(BT_INPUT_DEVICE_MOUSE, BT_INPUT_ACTION_PRESSED, k, rst);
	return rst;
}

static bt_bool bt_sokol_button_held(bt_mouse_button k) {
	bt_bool rst = bt_false;
	BT_INPUT_MOUSE_BUTTON_STATE(BT_INPUT_DEVICE_MOUSE, BT_INPUT_ACTION_HELD, k, rst);
	return rst;
}

static bt_bool bt_sokol_button_released(bt_mouse_button k) {
	bt_bool rst = bt_false;
	BT_INPUT_MOUSE_BUTTON_STATE(BT_INPUT_DEVICE_MOUSE, BT_INPUT_ACTION_RELEASED, k, rst);
	return rst;
}

static void bt_platform_globals_sokol_event(const sapp_event *event) {
    bt_sokol_input_event_t internal_event = {0};

	internal_event.frame_id = event->frame_count;
	internal_event.keycode = (bt_key)event->key_code;

	bt_sokol_input_event_t bt_input_event = {0};

	// mouse movement delta on x
	bt_input_event.mouse_x_delta = event->mouse_dx;
	bt_input_event.mouse_y_delta = event->mouse_dy;

	bt_input_event.frame_id = event->frame_count;
	bt_input_event.keycode = (bt_key)event->key_code;

	bt_platform_globals.window_width = event->window_width;
	bt_platform_globals.window_height = event->window_height;

	switch (event->mouse_button) {
		case SAPP_MOUSEBUTTON_LEFT:	{
			bt_input_event.mouse = BT_MOUSE_BUTTON_LEFT;
		} break;
		case SAPP_MOUSEBUTTON_RIGHT: {
			bt_input_event.mouse = BT_MOUSE_BUTTON_RIGHT;
		} break;
		case SAPP_MOUSEBUTTON_MIDDLE: {
			bt_input_event.mouse = BT_MOUSE_BUTTON_MIDDLE;
		} break;
		default: {} // not valid mouse button input. bt_input_event.mouse wont be used
	}

	switch (event->type) {
		case SAPP_EVENTTYPE_INVALID: {} break;
		case SAPP_EVENTTYPE_KEY_DOWN:
		{
			if (bt_sokol_key_held(bt_input_event.keycode) ||
				bt_sokol_key_pressed(bt_input_event.keycode) ||
				bt_sokol_key_released(bt_input_event.keycode)) {
				break;
			}

			// ignore OS "super" keys. 
			// as of now i cant think of a reason to care (its already known when focus is lost) of this key
			// it is also being annoying and "sticks" because the window is lost and the input event for released
			// is lost so this key event for "up" or "released" never fires in _this_ window.
			// i dont know a fix for this and it doesnt seem important.
			// todo: find out if this is important
			if(bt_input_event.keycode == BT_KEY_LEFT_SUPER || bt_input_event.keycode == BT_KEY_RIGHT_SUPER) {
				break;
			}

			bt_input_event.action = BT_INPUT_ACTION_PRESSED;
			bt_input_event.device_type = BT_INPUT_DEVICE_KEYBOARD;
		} break;
		case SAPP_EVENTTYPE_KEY_UP:	{
			if (!bt_sokol_key_held(bt_input_event.keycode) &&
				!bt_sokol_key_pressed(bt_input_event.keycode) &&
				!bt_sokol_key_released(bt_input_event.keycode)) {
				break;
			}

			bt_input_event.action = BT_INPUT_ACTION_RELEASED;
			bt_input_event.device_type = BT_INPUT_DEVICE_KEYBOARD;

			// find the existing entry
			int v = -1;
			for (int j = 0; j < BT_SOKOL_MAX_FRAME_INPUT_EVENTS; ++j) {
				if (bt_platform_globals.input_events[j].device_type == BT_INPUT_DEVICE_KEYBOARD &&
					bt_platform_globals.input_events[j].action > BT_INPUT_ACTION_NONE &&
					bt_platform_globals.input_events[j].keycode == bt_input_event.keycode) {
					INPUT_EVENT_EMPTY(bt_platform_globals.input_events[j]);
					v = j;
					break;
				}
			}
			if (v == -1) {
				LOG_YELL("trying to remove existing KEYBOARD entry for %d but its not there", bt_input_event.keycode);
			}
		} break;
		case SAPP_EVENTTYPE_MOUSE_DOWN:	{
			if (bt_sokol_button_held(bt_input_event.mouse) ||
				bt_sokol_button_pressed(bt_input_event.mouse) ||
				bt_sokol_button_released(bt_input_event.mouse)) {
				break;
			}
			bt_input_event.action = BT_INPUT_ACTION_PRESSED;
			bt_input_event.device_type = BT_INPUT_DEVICE_MOUSE;
		} break;
		case SAPP_EVENTTYPE_MOUSE_UP:	{
			if (!bt_sokol_button_held(bt_input_event.mouse) &&
				!bt_sokol_button_pressed(bt_input_event.mouse) &&
				!bt_sokol_button_released(bt_input_event.mouse)) {
				// this is ignoreing mouse up events if it cant find a pressed, held, or released
				// event in input_events
				break;
			}
			bt_input_event.action = BT_INPUT_ACTION_RELEASED;
			bt_input_event.device_type = BT_INPUT_DEVICE_MOUSE;

			// find the existing entry
			int v = -1;
			for (int j = 0; j < BT_SOKOL_MAX_FRAME_INPUT_EVENTS; ++j) {
				if (bt_platform_globals.input_events[j].device_type == BT_INPUT_DEVICE_MOUSE &&
					bt_platform_globals.input_events[j].action > BT_INPUT_ACTION_NONE &&
					bt_platform_globals.input_events[j].mouse == bt_input_event.mouse) {
					INPUT_EVENT_EMPTY(bt_platform_globals.input_events[j]);
					v = j;
					break;
				}
			}
		} break;
		case SAPP_EVENTTYPE_MOUSE_SCROLL: {
			bt_platform_globals.mouse_scroll_x = event->scroll_x;
			bt_platform_globals.mouse_scroll_y = event->scroll_y;
		} break;
		case SAPP_EVENTTYPE_MOUSE_MOVE: {
			bt_input_event.device_type = BT_INPUT_DEVICE_MOUSE;
			bt_platform_globals.mouse_x = event->mouse_x;
			bt_platform_globals.mouse_y = event->mouse_y;
			bt_platform_globals.mouse_dx = event->mouse_dx;
			bt_platform_globals.mouse_dy = event->mouse_dy;
		} break;
		case SAPP_EVENTTYPE_MOUSE_ENTER: {

		} break;
		case SAPP_EVENTTYPE_MOUSE_LEAVE: {

		} break;
		case SAPP_EVENTTYPE_CHAR: {

		} break;
		case SAPP_EVENTTYPE_TOUCHES_BEGAN: {} break;
		case SAPP_EVENTTYPE_TOUCHES_MOVED: {} break;
		case SAPP_EVENTTYPE_TOUCHES_ENDED: {} break;
		case SAPP_EVENTTYPE_TOUCHES_CANCELLED: {} break;
		case SAPP_EVENTTYPE_RESIZED:
		{
		} break;
		case SAPP_EVENTTYPE_ICONIFIED: {} break;
		case SAPP_EVENTTYPE_RESTORED: {} break;
		case SAPP_EVENTTYPE_FOCUSED: {
			sapp_show_mouse(false);
		} break;
		case SAPP_EVENTTYPE_UNFOCUSED: {
			sapp_show_mouse(true);
		} break;
		case SAPP_EVENTTYPE_SUSPENDED: {} break;
		case SAPP_EVENTTYPE_RESUMED: {} break;
		case SAPP_EVENTTYPE_QUIT_REQUESTED:	{
			LOG_TELL("quitting requested...");
		} break;
		case SAPP_EVENTTYPE_CLIPBOARD_PASTED: {
		} break;
		case SAPP_EVENTTYPE_FILES_DROPPED: {
		} break;
		default: __debugbreak(); // what went wrong.
	}

	// did we capture an input event?
	if (bt_input_event.keycode != BT_KEY_INVALID ||
		bt_input_event.mouse != BT_MOUSE_BUTTON_NONE) {
		// check if event already exists, in any valid state

		bt_bool should_add = true;
		int found_valid_index = -1;
		for (int i = 0; i < BT_SOKOL_MAX_FRAME_INPUT_EVENTS; ++i) {
			if (bt_platform_globals.input_events[i].action == bt_input_event.action &&
				bt_platform_globals.input_events[i].device_type == bt_input_event.device_type &&
				bt_platform_globals.input_events[i].keycode == bt_input_event.keycode) {
				should_add = bt_false;
			} else if (found_valid_index == -1) {
				if (bt_platform_globals.input_events[i].action == BT_INPUT_ACTION_NONE &&
					bt_platform_globals.input_events[i].device_type == BT_INPUT_DEVICE_NONE &&
					bt_platform_globals.input_events[i].keycode == BT_KEY_INVALID) {
					found_valid_index = i;
				}
			}
		}

		if (!should_add || found_valid_index == -1) {
			return;
		}

		memcpy(&bt_platform_globals.input_events[found_valid_index], &bt_input_event, sizeof(bt_sokol_input_event_t));
	}
}

static void bt_internal_sokol_input_frame_end() {
	for (int i = 0; i < BT_SOKOL_MAX_FRAME_INPUT_EVENTS; ++i) {
		// no device? early out
		if (bt_platform_globals.input_events[i].device_type == BT_INPUT_DEVICE_NONE) {
			INPUT_EVENT_EMPTY(bt_platform_globals.input_events[i]);
			continue;
		}
		// no input type? early out
		if (bt_platform_globals.input_events[i].action == BT_INPUT_ACTION_NONE) {
			INPUT_EVENT_EMPTY(bt_platform_globals.input_events[i]);
			continue;
		}

		// is still pressed, make it hold
		if (bt_platform_globals.input_events[i].action == BT_INPUT_ACTION_PRESSED) {
			bt_platform_globals.input_events[i].action = BT_INPUT_ACTION_HELD;
			continue;
		}

		// action was released, clear it from input events
		if (bt_platform_globals.input_events[i].action == BT_INPUT_ACTION_RELEASED) {
			INPUT_EVENT_EMPTY(bt_platform_globals.input_events[i]);
			continue;
		}
	}
	
	// end of frame, reset input globals (these are updated at whenever events come through).
	bt_platform_globals.mouse_scroll_x = 0;
	bt_platform_globals.mouse_scroll_y = 0;
	bt_platform_globals.mouse_dx = 0;
	bt_platform_globals.mouse_dy = 0;

	if (bt_platform_globals.input_frozen) {
		for (int i = 0; i < BT_SOKOL_MAX_FRAME_INPUT_EVENTS; ++i) {
			if (bt_platform_globals.input_events[i].device_type != BT_INPUT_DEVICE_MOUSE) {
				memset(&bt_platform_globals.input_events[i], 0, sizeof(bt_sokol_input_event_t));
			}
		}
	}
}

static void bt_platform_globals_sokol_shutdown(void) {
	bt_platform_entry_shutdown();

	bt_audio_shutdown();
	bt_directory_shutdown();
	bt_array_shutdown();
	bt_platform_gfx_shutdown();
	bt_logger_shutdown();
}

static void bt_platform_globals_sokol_frame(void) {
	bt_debug_profiler_begin("sokol_frame");

	const r64 dt = sapp_frame_duration();
	
	const u64 start = stm_now();

	// do work : async loading
	bt_directory_frame();

	// physics step
	if(bt_physics_step(dt) == bt_false) {
		LOG_YELL("invalid physics step frame");
	}

	// tick ecs
	bt_ecs_frame(dt);

	// application hook frame
	bt_platform_entry_frame(dt);

	// render frame
	bt_platform_gfx_frame(dt);

	// this is the "collection" point for profiling records.
	static bt_bool print_profiler = bt_false;

	if(bt_key_pressed(BT_KEY_H)) {
		print_profiler = bt_true;
	}		

	// -----------------------------------------------------------
	// take care changing the order of the calls below this line
	// -----------------------------------------------------------
	
	// this clears "released" and transitions "pressed" to "held"
	bt_internal_sokol_input_frame_end();
	
	// profiler tick
	bt_debug_profiler_frame(print_profiler);
	print_profiler = bt_false;	

	// this clears the "frame buffer" in array. like a "scratch" buffer
	bt_array_frame();

	bt_debug_profiler_end("sokol_frame", bt_false);

	// maybe sleep? maybe use this time to do other stuff?
	// for now, platform agnostic "sleep"
	const u64 end = stm_since(start);
	const r64 milliseconds = stm_ms(end) * 0.001f;
	const r64 target_fps = BT_PLATFORM_GFX_TARGET_FRAMES_PER_SECOND;
	const r64 target_sleep = (1.f / target_fps) - milliseconds;

	const u64 sleep_start = stm_now();
	for(;;) {
		const u64 sleep_now = stm_now();
		const r64 sn_ms = stm_ms(sleep_now - sleep_start);
		const r64 gap = sn_ms * 0.001f;
		if(gap >= target_sleep) {
			break;
		}
	}
}

static void bt_platform_globals_sokol_init(void) {	
	// ------------------- DONT TOUCH/MOVE THIS --------------------------
	// important this memory is allocated before anything else happens
	bt_array_init();
	bt_logger_init();
	// ------------------- DONT TOUCH/MOVE THIS --------------------------

	// init uuids (relies on array and logger)
	bt_int_uuid_init();

	// high-res timing
	stm_setup();

	// init profiler
	bt_debug_profiler_init();
	
	bt_debug_profiler_begin("sokol_init");

	// init directories (relies on array, uuid, and logger)
	bt_directory_init(bt_platform_globals.root_dir, bt_platform_globals.root_dir_len);

	// relies on larger systems and complex logic in sokol to initialize
	bt_platform_gfx_init();

	// relies on logging
	bt_audio_init();

	// initiate entities systems
	bt_bool entity_init = bt_ecs_init();
	if(entity_init == bt_false) {
		LOG_PANIC("failed to init entities with error %s", bt_get_bool_false_reason(&entity_init));
	}

	// physics
	BT_GFX_WORLD_COORDINATE_CONSTANTS
	bt_physics_init(bt_world_forward, bt_world_right, bt_world_up);

	// init hook into "application"
    bt_platform_entry_init();

	bt_debug_profiler_end("sokol_init", bt_true);
}

sapp_desc sokol_main(int argc, char *argv[]) {
	sapp_desc desc = {0};
    
	//f_debug_memory_init(bt_sokol_mutex_lock, bt_sokol_mutex_unlock, bt_sokol_mutex_create());
	char *start = argv[0];
	char *end = strstr(argv[0], "\\build\\"); 
	BT_ASSERT(start != NULL && end != NULL);

	while (start != end) {
		bt_platform_globals.root_dir[bt_platform_globals.root_dir_len++] = *start == '\\' ? '/' : *start;
		++start;
	}
    
	desc.width = 1920;
	desc.height = 1080; 
	desc.init_cb = bt_platform_globals_sokol_init;
	desc.frame_cb = bt_platform_globals_sokol_frame;
	desc.cleanup_cb = bt_platform_globals_sokol_shutdown;
	desc.event_cb = bt_platform_globals_sokol_event;
	desc.logger.func = bt_platform_globals_sokol_log;
	desc.logger.user_data = &bt_platform_globals;
	desc.user_data = &bt_platform_globals;
	desc.window_title = "bt_window";
	desc.high_dpi = bt_true;
	desc.enable_clipboard = bt_true;
	desc.clipboard_size = 1024 * 1024;
	desc.enable_dragndrop = bt_true;
	desc.sample_count = 4;
	desc.swap_interval = 1;
#if _WIN32
	desc.win32.console_create = bt_true;
	desc.win32.console_attach = bt_true;
	desc.win32.console_utf8 = bt_false;
#endif
    
	return desc;
}

bt_bool bt_key_pressed(u16 k) {
	return bt_sokol_key_pressed((bt_key)k);
}

bt_bool bt_key_held(u16 k) {
	return bt_sokol_key_held((bt_key)k);	
}

bt_bool bt_key_released(u16 k) {
	return bt_sokol_key_released((bt_key)k);	
}

bt_bool bt_button_pressed(u8 k) {
	return bt_sokol_button_pressed((bt_mouse_button)k);
}

bt_bool bt_button_held(u8 k) {
	return bt_sokol_button_held((bt_mouse_button)k);	
}

bt_bool bt_button_released(u8 k) {
	return bt_sokol_button_released((bt_mouse_button)k);	
}

void bt_platform_yaw_pitch_from_mouse_movement(r32 *yaw, r32 *pitch) {
	r32 mx = 0.f;
	r32 my = 0.f;

	mx = bt_platform_globals.mouse_dx;
	my = bt_platform_globals.mouse_dy;

	r32 dt = sapp_frame_duration();

	*yaw += (10.f * dt) * mx;
	*pitch -= (8.f * dt) * my;
}