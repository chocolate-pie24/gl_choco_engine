#version 330 core

in vec2 tex_coords;

out vec4 color;

uniform sampler2D g_diffuse_map;

void main() {
    color = texture(g_diffuse_map, tex_coords);
}
