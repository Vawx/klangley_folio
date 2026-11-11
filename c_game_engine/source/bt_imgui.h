#if !defined(_BT_IMGUI_H_)
#define _BT_IMGUI_H_

#include "bt_math.h"

#include "bt_imgui_shared_types.h"

typedef void bt_imgui_window_t;
typedef void bt_imgui_widget_t;

extern void bt_imgui_init();
extern void bt_imgui_frame();
extern void bt_imgui_sokol_event(const void *event);

extern const bt_imgui_window_t *bt_imgui_make_window(bt_v2_t position, bt_v2_t size, const char *title);
extern const bt_imgui_widget_t *bt_imgui_make_widget(bt_imgui_window_t *parent, bt_v2_t size, bt_imgui_widget_type type);
extern void bt_imgui_push_widget_to_window(bt_imgui_window_t *window, bt_imgui_widget_t *widget);


#endif

