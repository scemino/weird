#version 450
layout(set = 2, binding = 0) uniform sampler2D colorMap;
layout(set = 2, binding = 1) uniform sampler2D lightMap;
layout(set = 3, binding = 0) uniform FragmentConstants {
    vec4 ambientFactor;
    vec4 dynamicFactor;
    vec4 shadowColor;
    vec4 midtoneColor;
    vec4 highlightColor;
    float highlightIntensity;
    float highlightPower;
    vec2 _pad;
} constants;
layout(location = 0) in vec2 in_texcoord;
layout(location = 0) out vec4 out_color;

void main() {
    vec4 color = texture(colorMap, in_texcoord);
    vec4 light = texture(lightMap, in_texcoord);
    vec3 lightFactor = clamp(constants.ambientFactor.rgb + constants.dynamicFactor.rgb * light.rgb, vec3(0.0), vec3(1.0));
    float lightLuma = dot(light.rgb, vec3(0.299, 0.587, 0.114));
    float lightScalar = clamp(constants.ambientFactor.a + constants.dynamicFactor.a * lightLuma, 0.0, 1.0);
    float luma = dot(color.rgb, vec3(0.299, 0.587, 0.114));
    vec3 shadowTerm = mix(vec3(luma), color.rgb, constants.shadowColor.a) * constants.shadowColor.rgb;
    vec3 midtoneTerm = mix(vec3(luma), color.rgb, constants.midtoneColor.a) * constants.midtoneColor.rgb;
    vec3 highlightTerm = mix(vec3(luma), color.rgb, constants.highlightColor.a) * constants.highlightColor.rgb;
    highlightTerm = pow(highlightTerm, vec3(constants.highlightPower)) * constants.highlightIntensity;
    vec3 base = shadowTerm + highlightTerm;
    vec3 lit = midtoneTerm + highlightTerm * lightScalar;
    out_color = vec4(mix(base, lit, lightFactor), 1.0);
}
