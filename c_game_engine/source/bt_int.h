/* date = August 5th 2026 10:18 pm */

#ifndef BT_INT_H
#define BT_INT_H

#include "bt_int_shared_types.h"
#include "bt_version.h"

extern const char *bt_get_bool_false_reason(bt_bool_t *b);

// uuid
extern void bt_int_uuid_init();

// please be careful with uuids. they are the core to how assets are loaded
// searched for, and cared after.
extern bt_int_uuid_t bt_int_uuid_make();

// uuid to string, to print
extern const char *bt_int_uuid_to_string(bt_int_uuid_t *in);

// quick valid check (been initialized)
extern bt_bool bt_int_uuid_is_valid(bt_int_uuid_t *in);

// compares two uuids
extern bt_bool bt_int_uuid_is_equal(bt_int_uuid_t *l, bt_int_uuid_t *r);

// increment the id instance count by 1. 
extern void bt_int_uuid_increment_instance_count(bt_int_uuid_t *id);

// returns the id instance count (how many copies of it exist)
extern const u16 bt_int_uuid_instance_count(const bt_int_uuid_t *id);

#endif //BT_INT_H
