// Port of the original SpyglassVertex / SpyglassFragment Metal shaders.
// Generate backend_sokol_spyglass.glsl.h with:
//   sokol-shdc -i backend_sokol_spyglass.glsl -o backend_sokol_spyglass.glsl.h -l hlsl5:metal_macos:glsl410 -f sokol
@vs spyglass_vs
layout(binding = 0) uniform spyglass_vertex_params {
    mat4 modelViewProj;
    vec2 aspectRatio;
    vec2 irisOrigin;
    vec2 irisRadius;
    vec2 _pad;
};

in vec2 position;
in vec2 texcoord;
out vec2 uv;
out vec4 iris;

void main() {
    vec4 clip = modelViewProj * vec4(position, 0.0, 1.0);
    gl_Position = clip;
    uv = texcoord;
    vec2 k = vec2(aspectRatio.x * irisRadius.y, irisRadius.y);
    vec2 irisXY = k * (clip.xy - irisOrigin);
    vec2 irisZW = k * (0.5 * clip.xy + 0.5 * irisRadius.x * vec2(aspectRatio.y, 1.0));
    iris = vec4(irisXY, irisZW);
}
@end

@fs spyglass_fs
layout(binding = 0) uniform texture2D colorMap;
layout(binding = 0) uniform sampler colorSmp;
layout(binding = 1) uniform texture2D normalMap;
layout(binding = 1) uniform sampler normalSmp;
layout(binding = 2) uniform texture2D glassOverlayMap;
layout(binding = 2) uniform sampler glassOverlaySmp;
layout(binding = 1) uniform spyglass_fragment_params {
    float distortion;
    vec4 irisColor;
    vec4 overlayColor;
};

in vec2 uv;
in vec4 iris;
out vec4 frag_color;

void main() {
    float dist = length(iris.xy);
    float mask = clamp((dist - 0.99) * 100.0001, 0.0, 1.0);
    mask = mask * mask * (3.0 - 2.0 * mask);
    vec4 normalSample = texture(sampler2D(normalMap, normalSmp), iris.zw);
    vec2 n = (normalSample.xy + vec2(0.0019607844)) * 2.0 - 1.0;
    vec4 color = texture(sampler2D(colorMap, colorSmp), uv + n * distortion);
    vec4 overlay = texture(sampler2D(glassOverlayMap, glassOverlaySmp), iris.zw) * overlayColor;
    vec3 rgb = mix(color.rgb, overlay.rgb, overlay.a);
    frag_color = mix(vec4(rgb, color.a), vec4(irisColor.rgb, 1.0), mask * irisColor.a);
}
@end

@program spyglass spyglass_vs spyglass_fs
