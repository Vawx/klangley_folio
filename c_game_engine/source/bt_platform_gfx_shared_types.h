#if !defined(_BT_PLATFORM_GFX_SHARED_TYPES_H_)
#define _BT_PLATFORM_GFX_SHARED_TYPES_H_

// probably move these to some sort of config 
#define BT_PLATFORM_GFX_TARGET_FRAMES_PER_SECOND 90.f

// these are the render pass "categories"
// each 
typedef enum bt_platform_gfx_pass {
	BT_PLATFORM_GFX_PASS_NONE,
	BT_PLATFORM_GFX_PASS_STATIC,
	BT_PLATFORM_GFX_PASS_DYNAMIC,
	BT_PLATFORM_GFX_PASS_ANIMATED,
	BT_PLATFORM_GFX_PASS_DEBUG,

	BT_PLATFORM_GFX_PASS_COUNT
} bt_platform_gfx_pass;

#endif



