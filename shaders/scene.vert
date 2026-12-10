#version 410 core

layout(location=0) in vec3 vPosition;
layout(location=1) in vec3 vNormal;
layout(location=2) in vec2 vTexCoords;

out vec3 fPosWorld;
out vec3 fNormal;
out vec2 fTexCoords;
out vec4 fPosLightSpace;

uniform mat4 model;
uniform mat4 view;
uniform mat4 projection;
uniform mat3 normalMatrix;      // inverse transpose of the model matrix (world space lighting)
uniform mat4 lightSpaceMatrix;  // light projection * light view (shadow mapping)
uniform vec2 uvScale;
uniform vec2 uvOffset;

// koi fish swimming: the body is bent with a sine wave that travels towards the tail
uniform float bendAmp;          // 0 for every other object
uniform float bendFreq;
uniform float bendPhase;
// hologram glitch: horizontal slices are shifted for a short moment
uniform int   objectMode;
uniform float glitch;
uniform float time;

void main()
{
    vec3 p = vPosition;
    if (bendAmp != 0.0) {
        float tail = smoothstep(0.35, -0.6, p.z);              // the tail moves more than the head
        p.x += bendAmp * sin(p.z * bendFreq - bendPhase) * (0.25 + tail);
    }
    vec4 worldPos = model * vec4(p, 1.0);
    if (objectMode == 1 && glitch > 0.0) {
        float band = floor(worldPos.y * 9.0);
        float r = fract(sin(band * 91.7 + floor(time * 24.0) * 13.1) * 43758.5453);
        worldPos.x += (r - 0.5) * 0.35 * glitch * step(0.55, r);
    }
    fPosWorld = worldPos.xyz;
    fNormal = normalMatrix * vNormal;
    fTexCoords = vTexCoords * uvScale + uvOffset;
    fPosLightSpace = lightSpaceMatrix * worldPos;
    gl_Position = projection * view * worldPos;
}
