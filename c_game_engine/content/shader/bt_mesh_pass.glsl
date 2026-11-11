@ctype vec3 vec3
@ctype vec4 vec4
@ctype mat4 mat4
@ctype ivec2 bt_v2i_t
@ctype ivec3 bt_v3i_t 
@ctype ivec4 bt_v4i_t 

@block vertex_shared

layout(binding=0) uniform mesh_vertex_ubo {
    mat4 projection;
    mat4 view;
    mat4 model;
	vec3 camera_pos;
    ivec4 blend_weights[16];
    float f_num_blend_shapes;
};

layout(binding=2) uniform vertex_dir_light_bo {
	vec3 light_direction;
	vec3 light_ambient;
	vec3 light_diffuse;
};

layout(binding=0) uniform texture2D blend_shapes_tex;
layout(binding=0) uniform sampler blend_shapes_smp;

vec3 evaluate_blend_shape(int vertex_index)
{
    ivec2 coord = ivec2(vertex_index & (2048 - 1), vertex_index >> 11);
    int num_blend_shapes = int(f_num_blend_shapes);
    vec3 offset = vec3(0.0);
    for (int i = 0; i < num_blend_shapes; i++) {
        vec4 packed = blend_weights[i >> 2];
        float weight = packed[i & 3];
        //offset += weight * texelFetch(sampler2D(blend_shapes_tex,blend_shapes_smp), ivec3(coord, i), 0).xyz;
    }
    return offset;
}

@end

@vs static_vertex

@include_block vertex_shared

layout(location=0) in vec3 a_position;
layout(location=1) in vec3 a_normal;
layout(location=2) in vec2 a_uv;
layout(location=3) in float a_vertex_index;

out vec3 v_normal;
out vec2 v_uv; 
out vec3 v_frag_pos;
out vec3 v_camera_pos;
out vec3 v_light_direction;
out vec3 v_light_ambient;
out vec3 v_light_diffuse;

void main()
{
    vec3 local_pos = a_position;
    //local_pos += evaluate_blend_shape(int(a_vertex_index));

    vec3 world_pos = (model * vec4(local_pos, 1.0)).xyz;
    v_normal = normalize((view * vec4(a_normal, 0.0)).xyz);
    v_uv = a_uv;

	v_light_direction = light_direction;
	v_light_ambient = light_ambient;
	v_light_diffuse = light_diffuse;

	v_camera_pos = camera_pos;

    gl_Position = projection * view * vec4(world_pos, 1.0);
}

@end

@vs skinned_vertex

@include_block vertex_shared

layout(binding=1) uniform skin_vertex_ubo {
    mat4 bones[64];
};

layout(location=0) in vec3 a_position;
layout(location=1) in vec3 a_normal;
layout(location=2) in vec2 a_uv;
layout(location=3) in float a_vertex_index;
#if SOKOL_GLSL
    layout(location=4) in ivec4 a_bone_indices;
#else
    layout(location=4) in ivec4 a_bone_indices;
#endif
layout(location=5) in vec4 a_bone_weights;

out vec3 v_normal;
out vec2 v_uv; 
out vec3 v_frag_pos;
out vec3 v_camera_pos;
out vec3 v_light_direction;
out vec3 v_light_ambient;
out vec3 v_light_diffuse;

void main()
{
    mat4 bind_to_world
        = bones[int(a_bone_indices.x)] * a_bone_weights.x
        + bones[int(a_bone_indices.y)] * a_bone_weights.y
        + bones[int(a_bone_indices.z)] * a_bone_weights.z
        + bones[int(a_bone_indices.w)] * a_bone_weights.w;

    vec3 local_pos = a_position;
    local_pos += evaluate_blend_shape(int(a_vertex_index));
    vec3 world_pos = (bind_to_world * vec4(local_pos, 1.0)).xyz;
    vec3 world_normal = (bind_to_world * vec4(a_normal, 0.0)).xyz;

    v_normal = normalize(world_normal);
	v_uv = a_uv;

	v_light_direction = light_direction;
	v_light_ambient = light_ambient;
	v_light_diffuse = light_diffuse;

	v_camera_pos = camera_pos;

	v_frag_pos = vec3(model * vec4(a_position, 1.0));
    gl_Position = view * projection * model * vec4(a_position, 1.0);
}

@end

@fs lit_pixel

in vec3 v_normal;
in vec2 v_uv; 
in vec3 v_frag_pos;
in vec3 v_camera_pos;
in vec3 v_light_direction;
in vec3 v_light_ambient;
in vec3 v_light_diffuse;
out vec4 o_color;

layout(binding=0) uniform texture2D lit_texture;
layout(binding=0) uniform sampler lit_sampler;

void main()
{
	vec3 color_diff = texture(sampler2D(lit_texture, lit_sampler), v_uv).xyz;
	
// ambient
    vec3 ambient = v_light_ambient * color_diff;
  	
    // diffuse 
    vec3 norm = normalize(v_normal);
    vec3 light_dir = normalize(-v_light_direction);  
    float diff = max(dot(norm, v_light_direction), 0.0);
    vec3 diffuse = v_light_diffuse * diff * color_diff;
    
    // specular
    vec3 view_dir = normalize(v_camera_pos - v_frag_pos);
    vec3 reflectDir = reflect(-v_light_direction, norm);       
    vec3 result = ambient + diffuse;

    o_color = vec4(result, 1.0);
}
@end

@program static_lit static_vertex lit_pixel
@program skinned_lit skinned_vertex lit_pixel
