#version 450
// Port of the original WrithingVertex Metal shader.
layout(location = 0) in vec2 in_position;
layout(location = 1) in vec2 in_uv;
layout(location = 2) in vec4 in_unused;
layout(location = 0) out vec2 uv;
layout(location = 1) out vec4 color;

layout(set = 1, binding = 0, std140) uniform params {
    mat4 modelViewProj;
    mat4 textureMatrix;
    vec4 vcolor;
    vec4 time;
    vec4 timeOffset;
    vec4 warpTransform;
    vec2 frequency;
    vec2 amplitude;
    vec2 speed;
};

void main() {
    vec2 delta = in_position - warpTransform.xy;
    vec2 phase = timeOffset.xy + time.xy * speed + frequency * warpTransform.zw * delta;
    vec2 wave = sin(phase).yx * amplitude;
    vec2 warped = in_position + wave;
    gl_Position = modelViewProj[0] * warped.x + modelViewProj[1] * warped.y + modelViewProj[3];
    uv = (textureMatrix[0] * in_uv.x + textureMatrix[1] * in_uv.y + textureMatrix[3]).xy;
    color = vcolor + in_unused * 0.0;
}
