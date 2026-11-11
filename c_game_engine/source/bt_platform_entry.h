/* date = August 5th 2026 11:31 pm */

#ifndef BT_PLATFORM_ENTRY_H
#define BT_PLATFORM_ENTRY_H

#include "bt_math.h"

// bt_app default api
extern void bt_platform_entry_init();
extern void bt_platform_entry_frame(double dt);
extern void bt_platform_entry_shutdown();

extern bt_bool bt_key_pressed(u16 k);
extern bt_bool bt_key_held(u16 k);
extern bt_bool bt_key_released(u16 k);
extern bt_bool bt_button_pressed(u8 k);
extern bt_bool bt_button_held(u8 k);
extern bt_bool bt_button_released(u8 k);

// returns yaw and pitch of this last frames delta movement
// of the input mouse / device.
extern void bt_platform_yaw_pitch_from_mouse_movement(r32 *yaw, r32 *pitch);


#endif //BT_PLATFORM_ENTRY_H
