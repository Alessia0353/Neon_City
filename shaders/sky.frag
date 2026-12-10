#version 410 core

in vec2 fNdc;
out vec4 fColor;

uniform mat4 invViewProj;   // inverse(projection * view) - to get the view ray of each pixel
uniform vec3 cameraPos;
uniform vec3 dirLightDir;   // direction towards the moon
uniform bool dirLightOn;
uniform float time;

uniform bool  fogOn;
uniform float fogDensity;
uniform vec3  fogColor;
uniform float exposure;
uniform float cloudiness;   // 0 = clear night, 1 = rain clouds

#define MAX_POINT 16
uniform int   numPointLights;
uniform vec3  pointPos[MAX_POINT];
uniform vec3  pointColor[MAX_POINT];

float hash(vec3 p)
{
    p = fract(p * 0.3183099 + 0.1);
    p *= 17.0;
    return fract(p.x * p.y * p.z * (p.x + p.y + p.z));
}

vec3 fogInScatter(vec3 ro, vec3 rd, float maxT)
{
    vec3 glow = vec3(0.0);
    for (int i = 0; i < numPointLights; i++) {
        vec3 toL = pointPos[i] - ro;
        float tc = dot(toL, rd);
        float h = max(length(toL - rd * tc), 0.25);
        float a = (atan((maxT - tc) / h) - atan(-tc / h)) / h;
        glow += pointColor[i] * a;
    }
    return glow * 0.035 * fogDensity * 10.0;
}

void main()
{
    vec4 p = invViewProj * vec4(fNdc, 1.0, 1.0);
    vec3 rd = normalize(p.xyz / p.w - cameraPos);

    float h = clamp(rd.y, -1.0, 1.0);
    // night gradient with a magenta light-pollution glow near the horizon
    vec3 zenith  = vec3(0.004, 0.006, 0.020);
    vec3 horizon = vec3(0.090, 0.030, 0.110);
    vec3 col = mix(horizon, zenith, pow(max(h, 0.0), 0.45));
    col = mix(col, horizon * 0.6, step(h, 0.0));

    // stars (hidden by clouds / rain)
    float clearSky = 1.0 - cloudiness;
    vec3 cell = floor(rd * 300.0);
    float s = hash(cell);
    if (s > 0.9975 && h > 0.05) col += vec3(0.8, 0.85, 1.0) * (s - 0.9975) * 400.0 * clearSky * max(h, 0.0);

    // moon disc + halo
    if (dirLightOn) {
        float m = dot(rd, normalize(dirLightDir));
        col += vec3(0.75, 0.8, 1.0) * smoothstep(0.9993, 0.9996, m) * mix(1.5, 0.3, cloudiness);
        col += vec3(0.20, 0.22, 0.35) * pow(max(m, 0.0), 64.0) * 0.6;
    }

    if (fogOn) {
        float f = exp(-pow(fogDensity * 140.0, 2.0));
        float hf = smoothstep(0.0, 0.6, h);       // fog is thicker towards the horizon
        col = mix(fogColor, col, mix(f, 1.0, hf * 0.7));
        col += fogInScatter(cameraPos, rd, 200.0);
    }

    // no tone mapping here: the colour stays in linear HDR, composite.frag tone maps the whole image
    fColor = vec4(col, 1.0);
}
