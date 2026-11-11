#if !defined(_BT_PROFILE_H_)
#define _BT_PROFILE_H_

#include "bt_int_shared_types.h"

extern void bt_debug_profiler_init();
extern void bt_debug_profiler_frame(bt_bool print);
extern void bt_debug_profiler_begin(const char *name);
extern void bt_debug_profiler_end(const char *name, bt_bool broadcast);

#endif

