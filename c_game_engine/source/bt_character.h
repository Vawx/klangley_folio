#if !defined(_BT_CHARACTER_H_)
#define _BT_CHARACTER_H_

#include "bt_math.h"
#include "bt_character_shared_types.h"

// to represent and alter the state of character movement
// this could be player driven input or logic driven "ai"
typedef void bt_character_brain_t;

// init character at position
extern const bt_character_brain_t *bt_character_init(const bt_int_uuid_t *id, const bt_world_transform_t *starting_transform);
extern void bt_character_tick(bt_character_brain_t *character);
extern void bt_character_destroy(bt_character_brain_t *character);

// set a move direction (the character is wanting to move).
// this can be sent as one bit field, once per frame. as in, a call to "jump" and "crouch" (or whatever) can be sent together
// @dir: direction to move character. can be bitwise AND. see bt_character_move_direction
extern void bt_character_move_directional(bt_character_brain_t *brain, bt_character_move_direction dir);

#endif

