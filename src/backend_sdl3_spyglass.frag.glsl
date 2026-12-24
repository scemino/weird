#version 450
/* Bindings follow first-use order (normalMap is sampled first below):
 * spirv-cross assigns MSL texture indices by use order, so this keeps the
 * sampler slot order identical for MSL, SPIR-V and DXIL. */
layout(set = 2, binding = 0) uniform sampler2D normalMap;
layout(set = 2, binding = 1) uniform sampler2D colorMap;
layout(set = 2, binding = 2) uniform sampler2D overlayMap;
layout(set = 3, binding = 0) uniform FragmentConstants {
    float distortion;
    vec4 irisColor;
    vec4 overlayColor;
} constants;
layout(location = 0) in vec2 in_texcoord;
layout(location = 1) in vec4 in_iris;
layout(location = 0) out vec4 out_color;

void main() {
    float dist = length(in_iris.xy);
    float mask = clamp((dist - 0.99) * 100.0001, 0.0, 1.0);
    mask = mask * mask * (3.0 - 2.0 * mask);
    vec4 normalSample = texture(normalMap, in_iris.zw);
    vec2 n = (normalSample.xy + vec2(0.0019607844)) * 2.0 - 1.0;
    vec4 color = texture(colorMap, in_texcoord + n * constants.distortion);
    vec4 overlay = texture(overlayMap, in_iris.zw) * constants.overlayColor;
    vec3 rgb = mix(color.rgb, overlay.rgb, overlay.a);
    out_color = mix(vec4(rgb, color.a), vec4(constants.irisColor.rgb, 1.0), mask * constants.irisColor.a);
}
