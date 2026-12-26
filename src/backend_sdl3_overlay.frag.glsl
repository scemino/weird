#version 450
layout(set = 2, binding = 0) uniform sampler2D baseLayer;
layout(set = 2, binding = 1) uniform sampler2D overlayLayer;
layout(location = 0) in vec2 in_texcoord;
layout(location = 0) out vec4 out_color;

void main() {
    vec3 base = texture(baseLayer, in_texcoord).rgb;
    vec3 ov = texture(overlayLayer, in_texcoord).rgb;
    vec3 c = mix(2.0 * base * ov, 1.0 - 2.0 * (1.0 - base) * (1.0 - ov), step(vec3(0.5), base));
    out_color = vec4(c, 1.0);
}
