#include "bt_int_shared_types.h"
#include "bt_array.h"
#include "bt_math.h"
#include "bt_assert.h"

#include "bt_platform_flags.h"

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

#include "sokol/sokol_app.h"
#include "sokol/sokol_gfx.h"
#include "sokol/sokol_log.h"
#include "sokol/sokol_glue.h"

#include "cimgui/cimgui.h"
#define SOKOL_IMGUI_IMPL
#include "cimgui/sokol/sokol_imgui.h"

#include "bt_imgui_shared_types.h"

typedef void (*bt_imgui_widget_input_activated)(void *widget_context);

typedef struct bt_imgui_widget_button_t {
	bt_imgui_widget_input_activated activated_response_func;
	const char *button_text;
} bt_imgui_widget_button_t;

typedef struct bt_imgui_widget_text_show_t {
	const char *text;
	const u32 len;
} bt_imgui_widget_text_show_t;

typedef struct bt_imgui_widget_text_input_t {
	u8 *text; // direct pointer to wherever this text lives in memory
	u32 *len; // direct reference to the data driving pointer length. this is expected to be external
} bt_imgui_widget_text_input_t;

typedef struct bt_imgui_widget_number_show_t {
	const r64 value;
	bt_bool show_as_floating; // default is integer
} bt_imgui_widget_number_show_t;

typedef struct bt_imgui_widget_number_input_t {
	r64 *value;
	bt_bool show_as_floating; // default is integer
} bt_imgui_widget_number_input_t;

typedef struct bt_imgui_widget_vector_show_t {
	bt_v3_t value;
	bt_bool show_as_floating; // default is integer
} bt_imgui_widget_vector_show_t;

typedef struct bt_imgui_widget_vector_input_t {
	r64 *value;
	bt_bool show_as_floating; // default is integer
} bt_imgui_widget_vector_input_t;

typedef struct bt_imgui_widget_t {
	bt_v2_t size; // size of the widget

	bt_imgui_widget_type type;
	union {
		bt_imgui_widget_button_t button;
		bt_imgui_widget_text_show_t text_show;
		bt_imgui_widget_text_input_t text_input;
		bt_imgui_widget_number_show_t number_show;
		bt_imgui_widget_number_input_t number_input;
		bt_imgui_widget_vector_show_t vector_show;
		bt_imgui_widget_vector_input_t vector_input;
	};
} bt_imgui_widget_t;

#define BT_IMGUI_DEFAULT_WINDOW_WIDGET_MAX 32

typedef struct bt_imgui_window_t {
	bt_v2_t position;
	bt_v2_t size;
	const char *title;

	bt_array_t *widgets; // bt_imgui_widget_t
} bt_imgui_window_t;

typedef struct bt_imgui_globals_t {
	// these are set _per frame_.
	// as in, other systems will tell this one if they want to show their
	// UI. the way they do this is by adding that request to this array
	bt_array_t *windows; // bt_imgui_window_t
} bt_imgui_globals_t;

static bt_imgui_globals_t bt_imgui_globals;

void bt_imgui_init() {
	simgui_setup(&(simgui_desc_t){ 0 });

	bt_imgui_globals.windows = bt_array_make(32, sizeof(bt_imgui_window_t), BT_ARRAY_BUFFER_TYPE_EDITOR);
}

void bt_imgui_frame() {
	simgui_new_frame(&(simgui_frame_desc_t){
		.width = sapp_width(),
		.height = sapp_height(),
		.delta_time = sapp_frame_duration(),
		.dpi_scale = sapp_dpi_scale(),
	});

	for(u32 i = 0; i < bt_array_count(bt_imgui_globals.windows); ++i) {
		// bt -> imgui translation
		const bt_imgui_window_t *window = bt_array_at(bt_imgui_globals.windows, i);
		igSetNextWindowPos(window->position.img_v2, ImGuiCond_FirstUseEver);
		igSetNextWindowSize(window->size.img_v2, ImGuiCond_FirstUseEver);
		igBegin(window->title, 0, ImGuiWindowFlags_None);
		for(u32 j = 0; j < bt_array_count(window->widgets); ++j) {
			bt_imgui_widget_t *widget = bt_array_at(window->widgets, j);
			igPushItemWidth(widget->size.x);
			switch(widget->type) {
				case BT_IMGUI_WIDGET_TYPE_BUTTON: {
					if(igButton(widget->button.button_text)) {
						if(widget->button.activated_response_func) {
							widget->button.activated_response_func(widget);
						} else {
							LOG_YELL("button click is failing because there is no activated response function (nothing to call when clicked)");
							continue;
						}
					}
				} break;
				case BT_IMGUI_WIDGET_TYPE_TEXT_SHOW: {
					char *start = widget->text_show.text;
					char *end = widget->text_show.text + widget->text_show.len;
					igTextUnformattedEx(start, end);
				} break;
				case BT_IMGUI_WIDGET_TYPE_TEXT_INPUT: {

				} break;
				case BT_IMGUI_WIDGET_TYPE_TEXT_LONG_INPUT: {
					char *start = widget->text_input.text;
					char *end = widget->text_input.text + *widget->text_input.len;
					igTextUnformattedEx(start, end);
				} break;
				case BT_IMGUI_WIDGET_TYPE_NUMBER_SHOW: {

				} break;
				case BT_IMGUI_WIDGET_TYPE_NUMBER_INPUT: {

				} break;
				case BT_IMGUI_WIDGET_TYPE_VECTOR_SHOW: {

				} break;
				case BT_IMGUI_WIDGET_TYPE_VECTOR_INPUT: {

				} break;
			}
			igPopItemWidth();
			igNewLine();
			igEnd();
		}
	}

	// sokol imgui render
	simgui_render();
}

void bt_imgui_sokol_event(const sapp_event *event) {
	simgui_handle_event(event);
}

const bt_imgui_window_t *bt_imgui_make_window(bt_v2_t position, bt_v2_t size, const char *title) {
	bt_imgui_window_t *window = bt_array_next(bt_imgui_globals.windows);
	glm_vec2_copy(position.v2, window->position.v2);
	glm_vec2_copy(size.v2, window->size.v2);
	window->title = title;

	window->widgets = bt_array_make(BT_IMGUI_DEFAULT_WINDOW_WIDGET_MAX, sizeof(bt_imgui_widget_t), BT_ARRAY_BUFFER_TYPE_EDITOR);

	bt_array_commit(bt_imgui_globals.windows, window);
	return window;
}

const bt_imgui_widget_t *bt_imgui_make_widget(bt_imgui_window_t *parent, bt_v2_t size, bt_imgui_widget_type type) {
	switch(type){
		case BT_IMGUI_WIDGET_TYPE_BUTTON: {

		} break;
		case BT_IMGUI_WIDGET_TYPE_TEXT_SHOW: {
			bt_imgui_widget_t *widget = bt_array_next(parent->widgets);
			widget->type = type;
			glm_vec2_copy(size.v2, widget->size.v2);
			u32 *ii = &widget->text_show.len;
			*ii = 14;
			widget->text_show.text = "this is a test";
			bt_array_commit(parent->widgets, widget);
		} break;
		case BT_IMGUI_WIDGET_TYPE_TEXT_INPUT: {

		} break;
		case BT_IMGUI_WIDGET_TYPE_TEXT_LONG_INPUT: {
			bt_imgui_widget_t *widget = bt_array_next(parent->widgets);
			widget->type = type;
			glm_vec2_copy(size.v2, widget->size.v2);
			const u32 tt = 1024;
			bt_memcpy(&widget->text_show.len, &tt, sizeof(u32));
			bt_memset(&widget->text_show.text, "4", sizeof(u32) * 1024);
			bt_array_commit(parent->widgets, widget);
		} break;
		case BT_IMGUI_WIDGET_TYPE_NUMBER_SHOW: {

		} break;
		case BT_IMGUI_WIDGET_TYPE_NUMBER_INPUT: {

		} break;
		case BT_IMGUI_WIDGET_TYPE_VECTOR_SHOW: {

		} break;
		case BT_IMGUI_WIDGET_TYPE_VECTOR_INPUT: {

		} break;
		case BT_IMGUI_WIDGET_TYPE_ICON: {

		} break;
	}
}
