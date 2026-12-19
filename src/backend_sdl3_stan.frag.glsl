#version 450
// Port of the original StanFragment Metal shader. The overlay texture is
// sampled in screen space; its alpha blends the stripes over the base sprite.
layout(set = 2, binding = 0) uniform sampler2D colorMap;
layout(set = 2, binding = 1) uniform sampler2D overlayMap;
layout(location = 0) in vec2 uv;
layout(location = 1) in vec2 overlay;
layout(location = 2) in vec4 vcolor;
layout(location = 0) out vec4 out_color;

void main() {
    vec4 base = texture(colorMap, uv);
    vec4 over = texture(overlayMap, overlay);
    vec3 rgb = mix(base.rgb, over.rgb, vec3(over.a));
    out_color = vec4(rgb, base.a) * vcolor;
}
