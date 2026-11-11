#include "bt_math.h"
#include "bt_array.h"

#include "bt_color_types.h"

#define BT_COLOR_RED_IMPL        (bt_v4_t){1.f, 0.f, 0.f, 1.f}
#define BT_COLOR_GREEN_IMPL      (bt_v4_t){0.f, 1.f, 0.f, 1.f}
#define BT_COLOR_BLUE_IMPL       (bt_v4_t){0.f, 0.f, 1.f, 1.f}
#define BT_COLOR_YELLOW_IMPL     (bt_v4_t){1.f, 1.f, 0.f, 1.f}
#define BT_COLOR_MAGENTA_IMPL    (bt_v4_t){1.f, 0.f, 1.f, 1.f}
#define BT_COLOR_CYAN_IMPL       (bt_v4_t){0.f, 1.f, 1.f, 1.f}
#define BT_COLOR_ORANGE_IMPL     (bt_v4_t){1.f, 0.5f, 0.f, 1.f}
#define BT_COLOR_PURPLE_IMPL     (bt_v4_t){0.5f, 0.f, 1.f, 1.f}
#define BT_COLOR_LIME_IMPL       (bt_v4_t){0.5f, 1.f, 0.f, 1.f}
#define BT_COLOR_PINK_IMPL       (bt_v4_t){1.f, 0.4f, 0.7f, 1.f}
#define BT_COLOR_BROWN_IMPL      (bt_v4_t){0.6f, 0.3f, 0.f, 1.f}
#define BT_COLOR_GRAY_IMPL       (bt_v4_t){0.5f, 0.5f, 0.5f, 1.f}
#define BT_COLOR_WHITE_IMPL      (bt_v4_t){1.f, 1.f, 1.f, 1.f}
#define BT_COLOR_BLACK_IMPL      (bt_v4_t){0.f, 0.f, 0.f, 1.f}
#define BT_COLOR_SKY_BLUE_IMPL   (bt_v4_t){0.f, 0.5f, 1.f, 1.f}
#define BT_COLOR_EMERALD_IMPL    (bt_v4_t){0.f, 0.7f, 0.3f, 1.f}

void bt_v4_color(u8 color_id, bt_v4_t *out) {
	switch(color_id) {
		case BT_COLOR_RED: {
			bt_memcpy(out->v4, (u8*)&BT_COLOR_RED_IMPL, sizeof(bt_v4_t));
		} break;
		case BT_COLOR_GREEN: {
			bt_memcpy(out->v4, (u8*)&BT_COLOR_GREEN_IMPL, sizeof(bt_v4_t));
		} break;
		case BT_COLOR_BLUE: {
			bt_memcpy(out->v4, (u8*)&BT_COLOR_BLUE_IMPL, sizeof(bt_v4_t));
		} break;
		case BT_COLOR_YELLOW: {
			bt_memcpy(out->v4, (u8*)&BT_COLOR_YELLOW_IMPL, sizeof(bt_v4_t));
		} break;
		case BT_COLOR_MAGENTA: {
			bt_memcpy(out->v4, (u8*)&BT_COLOR_MAGENTA_IMPL, sizeof(bt_v4_t));
		} break;
		case BT_COLOR_CYAN: {
			bt_memcpy(out->v4, (u8*)&BT_COLOR_CYAN_IMPL, sizeof(bt_v4_t));
		} break;
		case BT_COLOR_ORANGE: {
			bt_memcpy(out->v4, (u8*)&BT_COLOR_ORANGE_IMPL, sizeof(bt_v4_t));
		} break;
		case BT_COLOR_PURPLE: {
			bt_memcpy(out->v4, (u8*)&BT_COLOR_PURPLE_IMPL, sizeof(bt_v4_t));
		} break;
		case BT_COLOR_LIME: {
			bt_memcpy(out->v4, (u8*)&BT_COLOR_LIME_IMPL, sizeof(bt_v4_t));
		} break;
		case BT_COLOR_PINK: {
			bt_memcpy(out->v4, (u8*)&BT_COLOR_PINK_IMPL, sizeof(bt_v4_t));
		} break;
		case BT_COLOR_BROWN: {
			bt_memcpy(out->v4, (u8*)&BT_COLOR_BROWN_IMPL, sizeof(bt_v4_t));
		} break;
		case BT_COLOR_GRAY: {
			bt_memcpy(out->v4, (u8*)&BT_COLOR_GRAY_IMPL, sizeof(bt_v4_t));
		} break; 
		case BT_COLOR_WHITE: {
			bt_memcpy(out->v4, (u8*)&BT_COLOR_WHITE_IMPL, sizeof(bt_v4_t));
		} break;
		case BT_COLOR_BLACK: {
			bt_memcpy(out->v4, (u8*)&BT_COLOR_BLACK_IMPL, sizeof(bt_v4_t));
		} break;
		case BT_COLOR_SKY_BLUE: {
			bt_memcpy(out->v4, (u8*)&BT_COLOR_SKY_BLUE_IMPL, sizeof(bt_v4_t));
		} break;
		case BT_COLOR_EMERALD: {
			bt_memcpy(out->v4, (u8*)&BT_COLOR_EMERALD_IMPL, sizeof(bt_v4_t));
		} break;
	};
}

u32 bt_gfx_abs(r32 a) { return (a) > 0.f ? (a) : -(a); }
s32 bt_gfx_min(s32 a, s32 b) { return (a) < (b) ? (a) : (b); }
s32 bt_gfx_max(s32 a, s32 b) { return (a) > (b) ? (a) : (b); }
s32 bt_gfx_clamp(s32 a, s32 min_a, size_t max_a) { return bt_gfx_min(bt_gfx_max(a, min_a), max_a); }

r32 bt_gfx_minf(r32 a, r32 b) { return (a) < (b) ? (a) : (b); }
r32 bt_gfx_maxf(r32 a, r32 b) { return (b) < (a) ? (a) : (b); }
r32 bt_gfx_clampf(r32 a, r32 min_a, r32 max_a) { return bt_gfx_minf(bt_gfx_maxf(a, min_a), max_a); }

bt_bool bt_nearly_eqf(r32 a, r32 b, r32 variance) {
	if (a == b) {return bt_true;}
	
	const r32 diff = fabsf(a - b);	
	if (a == 0.0f || b == 0.0f || diff < variance) {
		return diff < variance;
	}
	return diff / fmaxf(fabsf(a), fabsf(b)) < variance;
}

void bt_v2_zero(bt_v2_t in) {
	glm_vec2_zero(in.v2);
}

void bt_v3_zero(bt_v3_t in) {
	glm_vec3_zero(in.v3);
}

void bt_v4_zero(bt_v4_t in) {
	glm_vec4_zero(in.v4);
}

void bt_m4_zero(bt_mat4_t in) {
	glm_mat4_zero(in.m);
}

void bt_m4_ident(bt_mat4_t in) {
	glm_mat4_identity(in.m);
}

r32 bt_gfx_m_to_cm(r32 cm) { 
	return cm * BT_GFX_CONVERT_CM_TO_M; 
}

r32 bt_gfx_cm_to_m(r32 m) {
	return m * BT_GFX_CONVERT_M_TO_CM; 
}

const char *bt_get_bool_false_reason(bt_bool_t *b) {
	if(b->reason[0] != '/0') {
		return &b->reason[0];
	} 
	return "unknown reason";
}

bt_v3_t bt_math_quat_to_euler(const bt_quat_t rot) {
	mat4 rot_mat = {0};
	glm_mat4_identity(rot_mat);
	glm_quat_mat4(rot.q, rot_mat);
	bt_v3_t result = {0};
	glm_euler_angles(rot_mat, result.v3);
	return result;
}

u16 bt_min_u16(u16 a, u16 b) { return a < b ? a : b; }
u16 bt_max_u16(u16 a, u16 b) { return b < a ? a : b; }
u16 bt_clamp_u16(u16 a, u16 min_a, u16 max_a) { return bt_min_u16(bt_max_u16(a, min_a), max_a); }

u32 bt_min_u32(u32 a, u32 b) { return a < b ? a : b; }
u32 bt_max_u32(u32 a, u32 b) { return b < a ? a : b; }
u32 bt_clamp_u32(u32 a, u32 min_a, u32 max_a) { return bt_min_u32(bt_max_u32(a, min_a), max_a); }

u64 bt_min_u64(u64 a, u64 b) { return a < b ? a : b; }
u64 bt_max_u64(u64 a, u64 b) { return b < a ? a : b; }
u64 bt_clamp_u64(u64 a, u64 min_a, u64 max_a) { return bt_min_u64(bt_max_u64(a, min_a), max_a); }
