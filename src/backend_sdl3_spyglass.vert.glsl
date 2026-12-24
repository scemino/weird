#version 450
layout(set = 1, binding = 0) uniform VertexConstants {
    mat4 modelViewProj;
    vec2 aspectRatio;
    vec2 irisOrigin;
    vec2 irisRadius;
    vec2 _pad;
} constants;
layout(location = 0) in vec2 in_position;
layout(location = 1) in vec2 in_texcoord;
layout(location = 0) out vec2 out_texcoord;
layout(location = 1) out vec4 out_iris;

void main() {
    vec4 clip = constants.modelViewProj * vec4(in_position, 0.0, 1.0);
    gl_Position = clip;
    out_texcoord = in_texcoord;
    vec2 k = vec2(constants.aspectRatio.x * constants.irisRadius.y, constants.irisRadius.y);
    vec2 irisXY = k * (clip.xy - constants.irisOrigin);
    vec2 irisZW = k * (0.5 * clip.xy + 0.5 * constants.irisRadius.x * vec2(constants.aspectRatio.y, 1.0));
    out_iris = vec4(irisXY, irisZW);
}
