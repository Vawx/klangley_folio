

#include "bt_math.h"
#include "bt_platform_flags.h"
#include "bt_array.h"
#include "bt_assert.h"
#include "bt_directory.h"

#include "bt_audio_shared_types.h"

#define BT_AUDIO_WAV_GLOBAL_MAX          512
#define BT_AUDIO_WAV_INSTANCE_GLOBAL_MAX BT_AUDIO_WAV_GLOBAL_MAX * 2

#include "sokol/sokol_app.h"
#define SOKOL_AUDIO_IMPL
#include "sokol/sokol_audio.h"

#define BT_AUDIO_MAX_IDS 64

typedef struct bt_audio_wav_header_t {
	u8  chunk_id[4];      // Must contain "RIFF"
	u32 chunk_size;       // Total file size minus 8 bytes
	u8  format[4];        // Must contain "WAVE"
	u8  subchunk_1_id[4]; // Must contain "fmt "
	u32 subchunk_1_size;  // 16 for PCM
	u16 audio_format;     // 1 for PCM (uncompressed)
	u16 num_Channels;     // 1 = Mono, 2 = Stereo
	u32 sample_Rate;      // e.g., 44100
	u32 byte_Rate;        // sampleRate * numChannels * bitsPerSample/8
	u16 block_align;      // numChannels * bitsPerSample/8
	u16 bits_per_sample;  // e.g., 16-bit
	u8  subchunk_2_id[4]; // Must contain "data"
	u32 subchunk_2_size;  // Total bytes of actual audio data
} bt_audio_wav_header_t;

typedef struct bt_audio_wav_t {
	bt_array_t *audio_data;
	const bt_audio_wav_header_t header;
	const bt_int_uuid_t *id;
} bt_audio_wav_t;

typedef struct bt_audio_wav_instance_state_t {
	u32 current_idx;
	u32 target_idx;
	bt_bool is_playing;

	const u16 *src_ptr;
} bt_audio_wav_instance_state_t;

typedef struct bt_audio_wav_instance_t {
	const bt_audio_wav_t *parent;
	const bt_audio_channel audio_channel;

	const r32 play_length;
	const bt_v3_t pos;
	const r32 rad;

	bt_audio_wav_instance_state_t state;

	u64 last_active_frame;

	// idx of this instance, relative to its parent
	// instances are still held in their own array
	// but with parent and instances array, search is easy
	const u16 idx;
} bt_audio_wav_instance_t;

// this is a "listening point" where 
// there are left and right audio locations
// to listen from and then a density and
// radius to occlude those two left and right locations
// this acts like a "head", or each one as an "ear"
typedef struct bt_audio_listener_t {
	r32 density;
	r32 radius;

	r32 left_filter;
	r32 right_filter;

	r32 left_gain;
	r32 right_gain;
} bt_audio_listener_t;

#define BT_AUDIO_MAX_CONCURRENT_WAV_COUNT 16
typedef struct bt_audio_globals_t {

	// parent "source" objects
	bt_array_t *wavs; // bt_audio_wav_t

	// instances of source objects
	bt_array_t *wav_instances; // bt_audio_wav_instance_t

	// this is the "independant" music track. 
	// it doesnt do any mixing of its own
	// and is added to the buffer stream at the end of
	// the game audio mixing
	bt_audio_wav_t music_wav;
} bt_audio_globals_t;

// stores audio related global data
static bt_audio_globals_t bt_audio_globals;

static void bt_internal_audio_sokol_log(const char *tag, u32 log_level, u32 log_item_id, const char *message_or_null, u32 line_nr, const char *filename_or_null, void *user_data) {
	if (log_level == 0) {
		#if _WIN32
		char message[255] = { 0 };
		wchar_t wtext[255];
		mbstowcs(wtext, message, strlen(message) + 1);
		LPWSTR ptr = wtext;
		sprintf(&message[0], "closing with panic error: %s", message_or_null != NULL ? message_or_null : "none");
		MessageBox((HWND)sapp_win32_get_hwnd(), ptr, L"close", MB_YESNO | MB_ICONQUESTION);
		#endif
	} else {
		LOG_YELL("sokol_log[%d]: %s", log_level, message_or_null != NULL ? message_or_null : "none");
	}
}

static void bt_sokol_audio_stream_func(float *buffer, int num_frames, int num_channels, void *user_data) {
	// NOTE: THIS IS ITS OWN THREAD. take care in which data from user_data is being set or called on
	
	bt_audio_globals_t *globals = (bt_audio_globals_t *)user_data;

	if (num_channels < 2) {
		LOG_YELL("bad audio stream!");
		return;
	}

	// zero out buffer before
	for(int j = 0; j < num_frames; ++j) {
		buffer[j * 2 + 0] = 0.f;
		buffer[j * 2 + 1] = 0.f;	
	}	

	for(u32 i = 0; i < bt_array_count(bt_audio_globals.wav_instances); ++i) {
		bt_audio_wav_instance_t *instance = bt_array_at(bt_audio_globals.wav_instances, i);
		if(instance->parent && instance->state.is_playing) {
			for(u32 j = 0; j < num_frames; ++j) {
				if(instance->state.current_idx >= instance->state.target_idx) {
					instance->state.is_playing = bt_false;
					instance->state.current_idx = 0;
					continue;
				}

				s16 data_left = instance->state.src_ptr[instance->state.current_idx++];
				s16 data_right = instance->state.src_ptr[instance->state.current_idx++];
				
				
				// convert -32769-32768 to floating point
				// which is what our buffer expects
				r32 left_ear_norm = ((r32)data_left / 32768.f);
				r32 right_ear_norm = ((r32)data_right / 32768.f);			

				// left
				buffer[2 * j + 0] += left_ear_norm;

				// right
				buffer[2 * j + 1] += right_ear_norm;
			}
		}
	}
}

void bt_audio_gameplay_frame(r32 dt) {
	
}

bt_bool_t bt_audio_load_wav(const bt_int_uuid_t *id, u8 *ptr, u64 ptr_size) {
	static bt_bool_t result = {0};
	
	const bt_directory_t *dir = bt_directory_from_uuid(id, BT_DIRECTORY_SUB_FOLDER_AUDIO);
	if(bt_directory_loaded(dir) == bt_true) {
		result.v = bt_true;
		LOG_TELL("audio asset already loaded [%s]", bt_directory_path(dir));
		return result;
	}

	if(bt_int_uuid_is_valid(id) == bt_false) {
		bt_memcpy(result.reason, "invalid uuid", 12);
		result.v = bt_false;
		return result;
	}

	if(ptr == NULL || ptr_size <= 0) {
		bt_memcpy(result.reason, "invalid wav mem", 15);
		result.v = bt_false;
		return result;
	}
	
	// new parent
	bt_audio_wav_t *wav = bt_array_next(bt_audio_globals.wavs);

	bt_memcpy(&wav->header, ptr, sizeof(bt_audio_wav_header_t));
	if(bt_substr(wav->header.chunk_id, "RIFF") == NULL) {
		bt_memcpy(result.reason, "invalid wav file", 16);
		result.v = bt_false;
		return result;
	}
	const u32 num_samples = wav->header.subchunk_2_size / sizeof(u16);

	// populate memory with wav data
	wav->audio_data = bt_array_make(ptr_size, sizeof(u8), BT_ARRAY_BUFFER_TYPE_GAME);
	u8 *audio_data_ptr = bt_array_ptr(wav->audio_data);
	bt_memcpy(audio_data_ptr, ptr, ptr_size);

	// set parent id
	wav->id = id;

	bt_array_commit(bt_audio_globals.wavs, wav);
	result.v = bt_true;
	return result;
}

void bt_audio_init() {
	saudio_desc audio_desc = { 0 };
	audio_desc.sample_rate = 22050;
	audio_desc.num_channels = 2;
	audio_desc.buffer_frames = 1024;
	audio_desc.num_packets = 8;
	audio_desc.packet_frames = 128;
	audio_desc.stream_cb = bt_sokol_audio_stream_func;
	audio_desc.logger.func = bt_internal_audio_sokol_log;
	audio_desc.allocator.alloc_fn = malloc;
	audio_desc.allocator.free_fn = free;
	audio_desc.user_data = &bt_audio_globals;
	saudio_setup(&audio_desc); 

	bt_audio_globals.wavs = bt_array_make(BT_AUDIO_WAV_GLOBAL_MAX, sizeof(bt_audio_wav_t), BT_ARRAY_BUFFER_TYPE_GAME);
	bt_audio_globals.wav_instances = bt_array_make(BT_AUDIO_WAV_INSTANCE_GLOBAL_MAX, sizeof(bt_audio_wav_instance_t), BT_ARRAY_BUFFER_TYPE_GAME);
}

void bt_audio_shutdown() {
	saudio_shutdown();
}

static bt_audio_wav_t *bt_audio_internal_find_instance_parent(const bt_int_uuid_t *id) {
	const bt_directory_t *dir = bt_directory_from_uuid(id, BT_DIRECTORY_SUB_FOLDER_AUDIO);
	if(bt_directory_valid_quick(dir) == bt_true) {
		for(u32 i = 0; i < bt_array_count(bt_audio_globals.wavs); ++i) {
			const bt_audio_wav_t *parent = bt_array_at(bt_audio_globals.wavs, i);
			if(bt_int_uuid_is_equal(parent->id, id) == bt_true) {
				return parent;
			}
		}
	}

	LOG_PANIC("failed to find audio instance parent. this shouldnt happen as there shouldnt be an audio instance of something that doesnt exist:[%s]", dir);
	return NULL;
}

static r32 bt_audio_internal_get_parent_play_length(const bt_audio_wav_t *parent) {
	// duration_second = data_size / (sample_rate × num_channels × bytes_per_sample​);
	// subchunk_2_size / (sample_Rate * num_Channels * bits_per_sample);
	return parent->header.subchunk_2_size / (parent->header.sample_Rate * parent->header.num_Channels * parent->header.bits_per_sample);
}

static const bt_audio_wav_t *bt_audio_get_audio_parent_from_id(const bt_int_uuid_t *id) {
	for(s32 i = 0; i < bt_array_count(bt_audio_globals.wavs); ++i) {
		const bt_audio_wav_t *wav = bt_array_at(bt_audio_globals.wavs, i);
		if(bt_int_uuid_is_equal(wav->id, id) == bt_true) {
			return wav;
		}
	}
	LOG_YELL("cannot find audio parent for id %s", bt_int_uuid_to_string(id));
	return NULL;
}

const bt_audio_wav_instance_t *bt_audio_play(const bt_int_uuid_t *id, bt_v3_t location, bt_audio_channel channel) {
	const bt_directory_t *dir = bt_directory_from_uuid(id, BT_DIRECTORY_SUB_FOLDER_AUDIO);
	bt_bool valid = bt_directory_valid_quick(dir) == bt_true;
	bt_bool loaded = bt_directory_loaded(dir) == bt_true;

	if(valid && loaded) {
		static u32 out_idx = 0;
		bt_audio_wav_instance_t *instance = bt_array_next_available(bt_audio_globals.wav_instances, &out_idx);
		instance->parent = bt_audio_get_audio_parent_from_id(id);
		if(instance->parent == NULL) {
			LOG_YELL("cannot load audio file %s", bt_directory_path(dir));
			return NULL;
		}

		bt_memcpy(&instance->audio_channel, &channel, sizeof(bt_audio_channel));
		bt_memcpy(&instance->idx, &out_idx, sizeof(instance->idx));
		const r32 len = bt_audio_internal_get_parent_play_length(instance->parent);
		bt_memcpy(&instance->play_length, &len, sizeof(r32));
		r32 *rad_ptr = &instance->rad;
		*rad_ptr = 1024.f;
		bt_memcpy(&instance->rad, rad_ptr, sizeof(r32));

		instance->state.is_playing = bt_true;
		instance->parent = bt_audio_internal_find_instance_parent(id);
		instance->last_active_frame = sapp_frame_count();
		instance->state.target_idx = instance->parent->header.subchunk_2_size;
		instance->state.src_ptr = bt_directory_asset_loaded_memory(dir);
		glm_vec3_copy(location.v3, instance->pos.v3);

		bt_array_commit(bt_audio_globals.wav_instances, instance);
		return instance;
	}
	LOG_YELL("failed to play audio as its directory / id are not valid and/or not loaded into memory. make sure the audio needed to play is loaded before trying to make an instance from it.");
	return NULL;
}

void bt_audio_stop(const bt_audio_wav_instance_t *instance, bt_audio_channel channel) {
	for(u32 i = 0; i < bt_array_count(bt_audio_globals.wav_instances); ++i) {
		bt_audio_wav_instance_t *local_instance = bt_array_at(bt_audio_globals.wav_instances, i);
		if(instance == local_instance) {
			local_instance->state.is_playing = bt_false;
			local_instance->state.current_idx = 0;
			local_instance->last_active_frame = sapp_frame_count();
			break;
		}
	}
}

void bt_audio_pause(const bt_audio_wav_instance_t *instance, bt_audio_channel channel) {
	for(u32 i = 0; i < bt_array_count(bt_audio_globals.wav_instances); ++i) {
		bt_audio_wav_instance_t *local_instance = bt_array_at(bt_audio_globals.wav_instances, i);
		if(instance == local_instance) {
			local_instance->state.is_playing = bt_false;
			local_instance->last_active_frame = sapp_frame_count();
			break;
		}
	}
}

void bt_audio_restart(bt_audio_wav_instance_t *instance, bt_audio_channel channel) {
	if(instance->parent && instance->audio_channel > BT_AUDIO_CHANNEL_NONE && instance->audio_channel < BT_AUDIO_CHANNEL_COUNT) {
		instance->last_active_frame = sapp_frame_count();
		instance->state.is_playing = bt_true;
		instance->state.current_idx = 0;
	}
}

r32 bt_audio_play_length(const bt_audio_wav_instance_t *instance) {
	return bt_audio_internal_get_parent_play_length(instance->parent);
}

const u16 *bt_audio_wav_ptr(const bt_int_uuid_t *id) {
	for(u32 i = 0; i < bt_array_count(bt_audio_globals.wavs); ++i) {
		bt_audio_wav_t *wav = bt_array_at(bt_audio_globals.wavs, i);
		if(bt_int_uuid_is_equal(wav->id, id) == bt_true) {
			return bt_array_ptr(wav->audio_data);
		}
	}
	return NULL;
}
