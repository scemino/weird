#version 450
// Port of the original StanVertex Metal shader. The 224-byte VertexConstants
// layout matches the original: modelViewProj(64), textureMatrix(64),
// overlayMatrix(64), color(16), screenPitch(8), pad(8).
layout(location = 0) in vec4 in_position;
layout(location = 1) in vec2 in_uv;
layout(location = 0) out vec2 uv;
layout(location = 1) out vec2 overlay;
layout(location = 2) out vec4 vcolor;

layout(set = 1, binding = 0, std140) uniform VertexConstants {
    mat4 modelViewProj;
    mat4 textureMatrix;
    mat4 overlayMatrix;
    vec4 color;
    vec2 screenPitch;
} constants;

void main() {
    vec4 clip = constants.modelViewProj * vec4(in_position.xy, 0.0f, 1.0f);
    gl_Position = clip;
    uv = (constants.textureMatrix * vec4(in_uv, 0.0f, 1.0f)).xy;
    overlay = (constants.overlayMatrix * vec4(constants.screenPitch * clip.xy, 0.0f, 1.0f)).xy;
    vcolor = constants.color;
}
