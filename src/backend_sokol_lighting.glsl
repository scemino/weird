// Port of PostProcessLightingFragment (see backend_sdl3_lighting.frag.glsl).
// Generate backend_sokol_lighting.glsl.h with:
//   sokol-shdc -i backend_sokol_lighting.glsl -o backend_sokol_lighting.glsl.h -l hlsl5:metal_macos:glsl410 -f sokol
@vs lighting_vs
in vec2 position;
in vec2 texcoord;
out vec2 uv;

void main() {
    gl_Position = vec4(position, 0.0, 1.0);
    uv = texcoord;
}
@end

@fs lighting_fs
layout(binding = 0) uniform texture2D colorMap;
layout(binding = 0) uniform sampler colorSmp;
layout(binding = 1) uniform texture2D lightMap;
layout(binding = 1) uniform sampler lightSmp;
layout(binding = 0) uniform lighting_params {
    vec4 ambientFactor;
    vec4 dynamicFactor;
    vec4 shadowColor;
    vec4 midtoneColor;
    vec4 highlightColor;
    float highlightIntensity;
    float highlightPower;
    vec2 _pad;
};

in vec2 uv;
out vec4 frag_color;

void main() {
    vec4 color = texture(sampler2D(colorMap, colorSmp), uv);
    vec4 light = texture(sampler2D(lightMap, lightSmp), uv);
    vec3 lightFactor = clamp(ambientFactor.rgb + dynamicFactor.rgb * light.rgb, vec3(0.0), vec3(1.0));
    float lightLuma = dot(light.rgb, vec3(0.299, 0.587, 0.114));
    float lightScalar = clamp(ambientFactor.a + dynamicFactor.a * lightLuma, 0.0, 1.0);
    float luma = dot(color.rgb, vec3(0.299, 0.587, 0.114));
    vec3 shadowTerm = mix(vec3(luma), color.rgb, shadowColor.a) * shadowColor.rgb;
    vec3 midtoneTerm = mix(vec3(luma), color.rgb, midtoneColor.a) * midtoneColor.rgb;
    vec3 highlightTerm = mix(vec3(luma), color.rgb, highlightColor.a) * highlightColor.rgb;
    highlightTerm = pow(highlightTerm, vec3(highlightPower)) * highlightIntensity;
    vec3 base = shadowTerm + highlightTerm;
    vec3 lit = midtoneTerm + highlightTerm * lightScalar;
    frag_color = vec4(mix(base, lit, lightFactor), 1.0);
}
@end

@program lighting lighting_vs lighting_fs
