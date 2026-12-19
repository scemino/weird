// Port of the original StanVertex / StanFragment Metal shaders.
// Generate backend_sokol_stan.glsl.h with:
//   sokol-shdc -i backend_sokol_stan.glsl -o backend_sokol_stan.glsl.h -l hlsl5:metal_macos:glsl410 -f sokol
@vs stan_vs
layout(binding = 0) uniform stan_params {
    mat4 modelViewProj;
    mat4 textureMatrix;
    mat4 overlayMatrix;
    vec4 color;
    vec2 screenPitch;
};

in vec2 position;
in vec2 texcoord;
out vec2 uv;
out vec2 overlay;
out vec4 vcolor;

void main() {
    vec4 clip = modelViewProj * vec4(position, 0.0, 1.0);
    gl_Position = clip;
    uv = (textureMatrix * vec4(texcoord, 0.0, 1.0)).xy;
    overlay = (overlayMatrix * vec4(screenPitch * clip.xy, 0.0, 1.0)).xy;
    vcolor = color;
}
@end

@fs stan_fs
layout(binding = 0) uniform texture2D colorMap;
layout(binding = 0) uniform sampler smp;
layout(binding = 1) uniform texture2D overlayMap;
layout(binding = 1) uniform sampler overlaySmp;

in vec2 uv;
in vec2 overlay;
in vec4 vcolor;
out vec4 frag_color;

void main() {
    vec4 base = texture(sampler2D(colorMap, smp), uv);
    vec4 over = texture(sampler2D(overlayMap, overlaySmp), overlay);
    vec3 rgb = mix(base.rgb, over.rgb, vec3(over.a));
    frag_color = vec4(rgb, base.a) * vcolor;
}
@end

@program stan stan_vs stan_fs
