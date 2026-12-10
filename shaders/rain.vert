#version 410 core

layout(location=0) in vec3 vPosition;
layout(location=1) in float vAlpha;   // 1 for drop head, 0 for tail (streak gradient)

out vec3 fPosWorld;
out float fAlpha;

uniform mat4 view;
uniform mat4 projection;

void main()
{
    fPosWorld = vPosition;
    fAlpha = vAlpha;
    gl_Position = projection * view * vec4(vPosition, 1.0);
}
