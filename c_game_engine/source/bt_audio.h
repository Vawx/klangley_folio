#if !defined(_BT_AUDIO_H_)
#define _BT_AUDIO_H_

#include "bt_math.h"
#include "bt_audio_shared_types.h"

typedef void bt_ecs_dynamic_transform_instance_t;

static const float bt_audio_channel_volumes[BT_AUDIO_CHANNEL_COUNT] = {
	0.f,  // BT_AUDIO_CHANNEL_NONE
	0.65, // BT_AUDIO_CHANNEL_MUSIC
	1.f,  // BT_AUDIO_CHANNEL_PLAYER
	0.8f, // BT_AUDIO_CHANNEL_FOLEY
	0.5f, // BT_AUDIO_CHANNEL_ENEMY
	0.5f, // BT_AUDIO_CHANNEL_UI
};

// instance ptr
typedef void bt_audio_wav_instance_t;

// runtime api
extern void bt_audio_init();
extern void bt_audio_shutdown();
extern void bt_audio_gameplay_frame(r32 dt);

// it is expected that the ptr and ptr_size of the actual file memory and its size
extern bt_bool_t bt_audio_load_wav(const bt_int_uuid_t *id, u8 *ptr, u64 ptr_size);


// play audio at location, on channel, with id
extern const bt_audio_wav_instance_t *bt_audio_play(const bt_int_uuid_t *id, bt_v3_t location, bt_audio_channel channel);

// stop audio with id on channel. this also resets the audio timing back to 0.
extern void bt_audio_stop(const bt_audio_wav_instance_t *id, bt_audio_channel channel);

// pause audio with id on channel. this does NOT reset the audio timing back to 0.
extern void bt_audio_pause(const bt_audio_wav_instance_t *id, bt_audio_channel channel);

// restart audio with id on channel. this completely restarts an instance, if possible
extern void bt_audio_restart(bt_audio_wav_instance_t *id, bt_audio_channel channel);

// returns audio play length (in seconds) of id
extern r32 bt_audio_play_length(const bt_audio_wav_instance_t *id);

// gets the pointer holding the audio wav data. this data
// is fed directly into the audio stream
extern const u16 *bt_audio_wav_ptr(const bt_int_uuid_t *id);

#endif