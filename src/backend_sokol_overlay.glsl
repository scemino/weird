// Port of PostProcessOverlayFragment: merges the Overlay-group buffer
// (baseLayer = lit scene, overlayLayer = tint layers over mid-grey) with the
// overlay blend mode. Generate backend_sokol_overlay.glsl.h with:
//   sokol-shdc -i backend_sokol_overlay.glsl -o backend_sokol_overlay.glsl.h -l hlsl5:metal_macos:glsl410 -f sokol
// (Currently hand-embedded in backend_sokol_window.h, reusing lighting_vs.)
@vs overlay_vs
in vec2 position;
in vec2 texcoord;
out vec2 uv;

void main() {
    gl_Position = vec4(position, 0.0, 1.0);
    uv = texcoord;
}
@end

@fs overlay_fs
layout(binding = 0) uniform texture2D baseLayer;
layout(binding = 0) uniform sampler baseSmp;
layout(binding = 1) uniform texture2D overlayLayer;
layout(binding = 1) uniform sampler overlaySmp;

in vec2 uv;
out vec4 frag_color;

void main() {
    vec3 base = texture(sampler2D(baseLayer, baseSmp), uv).xyz;
    vec3 ov = texture(sampler2D(overlayLayer, overlaySmp), uv).xyz;
    vec3 c = mix(2.0 * base * ov, 1.0 - 2.0 * (1.0 - base) * (1.0 - ov), step(vec3(0.5), base));
    frag_color = vec4(c, 1.0);
}
@end

@program overlay overlay_vs overlay_fs
