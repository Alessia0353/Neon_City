#version 410 core

in vec3 fPosWorld;
in float fAlpha;
out vec4 fColor;

uniform vec3 cameraPos;
uniform vec3 rainColor;
uniform bool fogOn;
uniform float fogDensity;
uniform vec3 fogColor;

void main()
{
    float d = length(fPosWorld - cameraPos);
    // drops very close to the camera are faded so they do not cover the screen
    float nearFade = smoothstep(0.5, 2.5, d);
    float a = 0.45 * fAlpha * nearFade;
    vec3 c = rainColor;
    if (fogOn) {
        float f = exp(-pow(fogDensity * d, 2.0));
        c = mix(fogColor, c, f);
        a *= mix(0.4, 1.0, f);
    }
    fColor = vec4(c, a);
}
