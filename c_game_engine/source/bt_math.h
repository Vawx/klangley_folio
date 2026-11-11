#if !defined(_BT_MATH_H_)
#define _BT_MATH_H_

#include "bt_int.h"
#include "bt_color_types.h"

#include <math.h>

#include "cglm/cglm.h"
typedef versor quat;

// this will give magnitude of vector in euclidean space
#define glm_vec3_length glm_vec3_norm

// including physics as part of the math types
#include "box3d/box3d.h"
#include "box3d/id.h"
#include "box3d/types.h"

#include "cimgui/cimgui.h"

typedef union bt_v2i_t {
	u32 x, y;
	u32 ptr[2];
} bt_v2i_t;

typedef union bt_v3i_t {
	u32 x, y, z;
	u32 ptr[3];
} bt_v3i_t;

typedef union bt_v4i_t {
	u32 x, y, z, w;
	u32 ptr[4];
} bt_v4i_t;

typedef struct bt_v2_t {
	union {
		union {
			struct {
				r32 x, y;
			};
			r32 ptr[2];
		};
		b3Vec2 b3v2;
		ImVec2 img_v2;

		vec2 v2;
	};
} bt_v2_t;

typedef struct bt_v3_t {
	union {
		struct {
			r32 x, y, z;
		};
		struct {
			r32 pitch, yaw, roll;
		};		
		struct {
			union {
				b3Vec2 b3v2;
				bt_v2_t v2;
			};
			r32 _z;
		};
		b3Vec3 b3v3;
		b3Pos b3pos;
		vec3 v3;
		r32 ptr[3];
	};
} bt_v3_t;

typedef struct bt_v4_t {
	union {
		struct {
			r32 x, y, z, w;
		};
		struct {
			r32 r, g, b, a;
		};
		struct {
			union {
				b3Vec3 b3v3;
				bt_v3_t v3;
			};
			r32 _w;
		};
		b3Quat b3quat;
		quat q;
		r32 ptr[4];
		vec4 v4;
	};
} bt_v4_t;

typedef bt_v4_t bt_quat_t;

typedef struct bt_mat4_t {
	union {
		struct {
			bt_v4_t cx, cy, cz, cw;
		};
		bt_v4_t p[4];
		r32 ptr[16];
		vec4 m[4];
	};
} bt_mat4_t;

typedef enum bt_world_transform_coordinate_space {
	BT_WORLD_TRANSFORM_COORDINATE_SPACE_NOT_SPECIFIED,
	BT_WORLD_TRANSFORM_COORDINATE_SPACE_WORLD,
	BT_WORLD_TRANSFORM_COORDINATE_SPACE_LOCAL,
} bt_world_transform_coordinate_space;

typedef struct bt_world_transform_t {
	bt_v3_t p;
	bt_quat_t r;
	bt_v3_t s;
	bt_world_transform_coordinate_space coord_space;
} bt_world_transform_t;

typedef u32 bt_triangle_t[3];

typedef struct bt_vertex_static_t {
	bt_v3_t pos;
	bt_v3_t norm;
	bt_v2_t uv;
	r32 f_vertex_idx;
} bt_vertex_static_t;

typedef struct bt_vertex_skin_t {
	u8 bone_index[4]; // 0-255 as idx
	u8 bone_weight[4]; // 0-255 as 0.0 -> 1.0
} bt_vertex_skin_t;

extern void bt_v2_zero(bt_v2_t in);
extern void bt_v3_zero(bt_v3_t in);
extern void bt_v4_zero(bt_v4_t in);
extern void bt_m4_zero(bt_mat4_t in);
extern void bt_m4_ident(bt_mat4_t in);

extern void bt_v4_color(u8 color_id, bt_v4_t *out);

u32 bt_gfx_abs(r32 a);
s32 bt_gfx_min(s32 a, s32 b);
s32 bt_gfx_max(s32 a, s32 b);
s32 bt_gfx_clamp(s32 a, s32 min_a, size_t max_a);

r32 bt_gfx_minf(r32 a, r32 b);
r32 bt_gfx_maxf(r32 a, r32 b);
r32 bt_gfx_clampf(r32 a, r32 min_a, r32 max_a);

bt_bool bt_nearly_eqf(r32 a, r32 b, r32 variance);

// world scale is defined in cm
// converting "whole" 1.f down to centimeter
// this means in the "FBX" sense, our "1.0" is 1 meter and our "0.01" is 1 centimeter
// as an example, this means if there is an object in FBX that is scaled to 100,100,100
// it would be represented in our world as 10 meters3 or 100 cm3
#define BT_GFX_CONVERT_M_TO_CM 0.01f   
#define BT_GFX_CONVERT_CM_TO_M 100.0f 

#define BT_GFX_WORLD_FORWARD_X 0.f
#define BT_GFX_WORLD_FORWARD_Y 0.f
#define BT_GFX_WORLD_FORWARD_Z 1.f
#define BT_GFX_WORLD_UP_X 0.f
#define BT_GFX_WORLD_UP_Y 1.f
#define BT_GFX_WORLD_UP_Z 0.f
#define BT_GFX_WORLD_RIGHT_X 1.f
#define BT_GFX_WORLD_RIGHT_Y 0.f
#define BT_GFX_WORLD_RIGHT_Z 0.f
#define BT_GFX_WORLD_LEFT_X -1.f
#define BT_GFX_WORLD_LEFT_Y 0.f
#define BT_GFX_WORLD_LEFT_Z 0.f

#define BT_GFX_WORLD_COORDINATE_CONSTANTS \
bt_v3_t bt_world_up = {BT_GFX_WORLD_UP_X, BT_GFX_WORLD_UP_Y, BT_GFX_WORLD_UP_Z}; \
bt_v3_t bt_world_right = {BT_GFX_WORLD_RIGHT_X, BT_GFX_WORLD_RIGHT_Y, BT_GFX_WORLD_RIGHT_Z}; \
bt_v3_t bt_world_forward = {BT_GFX_WORLD_FORWARD_X, BT_GFX_WORLD_FORWARD_Y, BT_GFX_WORLD_FORWARD_Z}; 

r32 bt_gfx_m_to_cm(r32 cm);
r32 bt_gfx_cm_to_m(r32 m); 

extern bt_v3_t bt_math_quat_to_euler(const bt_quat_t rot);

extern u16 bt_min_u16(u16 a, u16 b);
extern u16 bt_max_u16(u16 a, u16 b);
extern u16 bt_clamp_u16(u16 a, u16 min_a, u16 max_a);

extern u32 bt_min_u32(u32 a, u32 b);
extern u32 bt_max_u32(u32 a, u32 b);
extern u32 bt_clamp_u32(u32 a, u32 min_a, u32 max_a);

extern u64 bt_min_u64(u64 a, u64 b);
extern u64 bt_max_u64(u64 a, u64 b);
extern u64 bt_clamp_u64(u64 a, u64 min_a, u64 max_a);

#endif // _BT_MATH_H_


