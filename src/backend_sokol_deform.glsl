// Ports of the original FoliageVertex and WrithingVertex Metal shaders.
// Generate backend_sokol_deform.glsl.h with:
//   sokol-shdc -i backend_sokol_deform.glsl -o backend_sokol_deform.glsl.h -l hlsl5:metal_macos:glsl410 -f sokol
@vs foliage_vs
layout(binding = 0) uniform foliage_params {
    mat4 modelViewProj;
    mat4 textureMatrix;
    vec4 color;
    vec4 time;
    vec4 speed;
    vec4 weight;
    vec4 offset;
    float sway;
    float shear;
};

in vec2 position;
in vec2 texcoord;
in vec4 fx1;
out vec2 uv;
out vec4 vcolor;

void main() {
    vec4 phase = offset + speed * time;
    vec4 trig = vec4(sin(phase.x), sin(phase.y), cos(phase.z), time.w);
    float wave = dot(trig, weight);
    float angle = wave * fx1.z * sway;
    float shear_dx = wave * fx1.w * shear;
    float s = sin(angle);
    float c = cos(angle);
    vec2 rel = position - fx1.xy;
    vec2 rotated = vec2(c * rel.x - s * rel.y, s * rel.x + c * rel.y);
    vec2 animated = vec2(shear_dx, 0.0) + fx1.xy + rotated;
    gl_Position = modelViewProj[0] * animated.x + modelViewProj[1] * animated.y + modelViewProj[3];
    uv = (textureMatrix[0] * texcoord.x + textureMatrix[1] * texcoord.y + textureMatrix[3]).xy;
    vcolor = color;
}
@end

@vs writhing_vs
layout(binding = 0) uniform writhing_params {
    mat4 modelViewProj;
    mat4 textureMatrix;
    vec4 color;
    vec4 time;
    vec4 timeOffset;
    vec4 warpTransform;
    vec2 frequency;
    vec2 amplitude;
    vec2 speed;
};

in vec2 position;
in vec2 texcoord;
out vec2 uv;
out vec4 vcolor;

void main() {
    vec2 delta = position - warpTransform.xy;
    vec2 phase = timeOffset.xy + time.xy * speed + frequency * warpTransform.zw * delta;
    vec2 wave = sin(phase).yx * amplitude;
    vec2 warped = position + wave;
    gl_Position = modelViewProj[0] * warped.x + modelViewProj[1] * warped.y + modelViewProj[3];
    uv = (textureMatrix[0] * texcoord.x + textureMatrix[1] * texcoord.y + textureMatrix[3]).xy;
    vcolor = color;
}
@end

@fs deform_fs
layout(binding = 0) uniform texture2D tex;
layout(binding = 0) uniform sampler smp;

in vec2 uv;
in vec4 vcolor;
out vec4 frag_color;

void main() {
    frag_color = texture(sampler2D(tex, smp), uv) * vcolor;
}
@end

@program foliage foliage_vs deform_fs
@program writhing writhing_vs deform_fs
