#version 410 core

layout(location=0) in vec3 vPosition;

uniform mat4 model;
uniform mat4 lightSpaceMatrix;
uniform float bendAmp;      // same swimming deformation as scene.vert (koi statue shadow)
uniform float bendFreq;
uniform float bendPhase;

void main()
{
    vec3 p = vPosition;
    if (bendAmp != 0.0) {
        float tail = smoothstep(0.35, -0.6, p.z);
        p.x += bendAmp * sin(p.z * bendFreq - bendPhase) * (0.25 + tail);
    }
    gl_Position = lightSpaceMatrix * model * vec4(p, 1.0);
}
