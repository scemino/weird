#version 450
// Port of the original FoliageVertex Metal shader. in_fx1 is passed in the vertex color slot.
layout(location = 0) in vec2 in_position;
layout(location = 1) in vec2 in_uv;
layout(location = 2) in vec4 in_fx1;
layout(location = 0) out vec2 uv;
layout(location = 1) out vec4 color;

layout(set = 1, binding = 0, std140) uniform params {
    mat4 modelViewProj;
    mat4 textureMatrix;
    vec4 vcolor;
    vec4 time;
    vec4 speed;
    vec4 weight;
    vec4 offset;
    float sway;
    float shear;
};

void main() {
    vec4 phase = offset + speed * time;
    vec4 trig = vec4(sin(phase.x), sin(phase.y), cos(phase.z), time.w);
    float wave = dot(trig, weight);
    float angle = wave * in_fx1.z * sway;
    float shear_dx = wave * in_fx1.w * shear;
    float s = sin(angle);
    float c = cos(angle);
    vec2 rel = in_position - in_fx1.xy;
    vec2 rotated = vec2(c * rel.x - s * rel.y, s * rel.x + c * rel.y);
    vec2 animated = vec2(shear_dx, 0.0) + in_fx1.xy + rotated;
    gl_Position = modelViewProj[0] * animated.x + modelViewProj[1] * animated.y + modelViewProj[3];
    uv = (textureMatrix[0] * in_uv.x + textureMatrix[1] * in_uv.y + textureMatrix[3]).xy;
    color = vcolor;
}
