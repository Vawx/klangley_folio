@ctype vec3 vec3
@ctype vec4 vec4
@ctype mat4 mat4

@vs collision_debug_vs

layout(binding=0) uniform collision_debug_vs_params {
    mat4 mvp;
};

in vec3 in_position;
void main() {
    gl_Position = mvp * vec4(in_position, 1.0);
}

@end

@fs collision_debug_fs
layout(binding=1) uniform collision_debug_fs_params {
    vec4 color;
};

out vec4 frag_color;
void main() {
    frag_color = vec4(color.xyz, 0.35);
}

@end
@program collision_debug collision_debug_vs collision_debug_fs

