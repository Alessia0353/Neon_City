#version 410 core

in vec3 fPosWorld;
in vec3 fNormal;
in vec2 fTexCoords;
in vec4 fPosLightSpace;

out vec4 fColor;

// ------------------------------------------------------------------ textures
uniform sampler2D diffuseTexture;   // unit 0
uniform sampler2D specularTexture;  // unit 1
uniform sampler2D emissionTexture;  // unit 2
uniform sampler2D shadowMap;        // unit 3

// ------------------------------------------------------------------ material
uniform vec3  matColor;        // tint multiplied with the diffuse texture
uniform float specStrength;    // multiplied with the specular map
uniform float shininess;
uniform vec3  emissiveColor;   // multiplied with the emission texture
uniform float alpha;
uniform bool  alphaTest;
uniform float wetFactor;       // 0..1 how much this surface reacts to rain
uniform int   objectMode;      // 0 = lit, 1 = hologram, 2 = unlit emissive (neon)

// ------------------------------------------------------------------ global state
uniform vec3  cameraPos;
uniform float time;
uniform float wetness;         // 0..1, ramps up while it rains
uniform bool  flatShading;

// global (directional) light - the moon
uniform bool  dirLightOn;
uniform vec3  dirLightDir;     // direction TOWARDS the light
uniform vec3  dirLightColor;
uniform vec3  ambientSky;
uniform vec3  ambientGround;
uniform bool  shadowsOn;

// local lights - point lights (neon signs, cars, hologram)
#define MAX_POINT 16
uniform int   numPointLights;
uniform vec3  pointPos[MAX_POINT];
uniform vec3  pointColor[MAX_POINT];
uniform float pointRadius[MAX_POINT];

// spot lights (street lamps, drone searchlight, flashlight)
#define MAX_SPOT 6
uniform int   numSpotLights;
uniform vec3  spotPos[MAX_SPOT];
uniform vec3  spotDir[MAX_SPOT];
uniform vec3  spotColor[MAX_SPOT];
uniform float spotCosInner[MAX_SPOT];
uniform float spotCosOuter[MAX_SPOT];
uniform float spotRange[MAX_SPOT];

// fog
uniform bool  fogOn;
uniform float fogDensity;
uniform vec3  fogColor;


// ------------------------------------------------------------------ shadow
float computeShadow(vec3 N, vec3 L)
{
    vec3 p = fPosLightSpace.xyz / fPosLightSpace.w;
    p = p * 0.5 + 0.5;
    if (p.z > 1.0 || p.x < 0.0 || p.x > 1.0 || p.y < 0.0 || p.y > 1.0)
        return 0.0;
    // slope scaled bias against shadow acne
    float bias = max(0.0025 * (1.0 - dot(N, L)), 0.0006);
    float shadow = 0.0;
    vec2 texel = 1.0 / vec2(textureSize(shadowMap, 0));
    // 3x3 PCF - soft shadow edges
    for (int x = -1; x <= 1; x++) {
        for (int y = -1; y <= 1; y++) {
            float d = texture(shadowMap, p.xy + vec2(x, y) * texel).r;
            shadow += (p.z - bias > d) ? 1.0 : 0.0;
        }
    }
    return shadow / 9.0;
}

// ------------------------------------------------------------------ noise helpers
float hash12(vec2 p)
{
    vec3 p3 = fract(vec3(p.xyx) * 0.1031);
    p3 += dot(p3, p3.yzx + 33.33);
    return fract((p3.x + p3.y) * p3.z);
}

float valueNoise(vec2 p)
{
    vec2 i = floor(p), f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    return mix(mix(hash12(i), hash12(i + vec2(1, 0)), f.x),
               mix(hash12(i + vec2(0, 1)), hash12(i + vec2(1, 1)), f.x), f.y);
}

// rain drops hitting a puddle: one expanding ring per 0.5 m cell, every cell with its own timing.
// Returns a horizontal normal offset (the slope of the ring wave).
vec3 rippleNormal(vec2 p)
{
    vec3 n = vec3(0.0);
    for (int layer = 0; layer < 2; layer++) {
        vec2 q = p * 2.0 + vec2(layer * 0.37, layer * 0.71);
        vec2 cell = floor(q);
        vec2 f = fract(q) - 0.5;
        float h = hash12(cell + layer * 17.0);
        vec2 c = (vec2(hash12(cell + 3.1), hash12(cell + 7.7)) - 0.5) * 0.5;
        float t = fract(time * 1.3 + h);
        vec2 d = f - c;
        float dist = length(d);
        float r = t * 0.45;
        float ring = sin((dist - r) * 45.0) * smoothstep(0.07, 0.0, abs(dist - r)) * (1.0 - t);
        n += vec3(d.x, 0.0, d.y) / max(dist, 1e-3) * ring;
    }
    return n;
}

// Reflections of the neon lights in the wet ground. Every point light is mirrored below the
// surface; if the view ray points towards the mirrored light we see its reflection. The
// reflection is stretched vertically (long streaks), like on real wet asphalt.
vec3 wetReflections(vec3 V, vec3 N, float w, float puddle)
{
    vec3 rd = -V;                                            // camera -> fragment
    vec3 right = normalize(cross(rd, vec3(0.0, 1.0, 0.0)));
    float sx = mix(0.030, 0.008, puddle);                    // horizontal width of a streak
    float sv = mix(0.30, 0.10, puddle);                      // vertical length of a streak
    vec3 refl = vec3(0.0);
    for (int i = 0; i < numPointLights; i++) {
        vec3 lp = pointPos[i];
        lp.y = 2.0 * fPosWorld.y - lp.y;                     // mirror image of the light
        vec3 toL = lp - cameraPos;
        float dl = length(toL);
        vec3 diff = toL / dl - rd;
        float dx = dot(diff, right);
        float dv = length(diff - right * dx);
        float g = exp(-(dx * dx) / (sx * sx) - (dv * dv) / (sv * sv));
        refl += pointColor[i] * g / (1.0 + 0.004 * dl * dl);
    }
    float fresnel = 0.04 + 0.96 * pow(1.0 - max(dot(N, V), 0.0), 5.0);
    return refl * w * mix(0.35, 1.0, fresnel) * (0.5 + 1.5 * puddle);
}

// ------------------------------------------------------------------ Blinn-Phong
vec3 blinnPhong(vec3 N, vec3 V, vec3 L, vec3 radiance, vec3 albedo, float specK, float shin)
{
    float diff = max(dot(N, L), 0.0);
    vec3 H = normalize(L + V);
    float spec = (diff > 0.0) ? pow(max(dot(N, H), 0.0), shin) : 0.0;
    return radiance * (albedo * diff + vec3(specK * spec));
}

// light scattered by the fog towards the eye along the view ray (analytic
// integral of 1/(d^2) along the segment camera -> fragment) - gives the neon halo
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
    vec4 texDiffuse = texture(diffuseTexture, fTexCoords);
    if (alphaTest && texDiffuse.a < 0.5)
        discard;

    vec3 V = normalize(cameraPos - fPosWorld);
    float dist = length(cameraPos - fPosWorld);

    // flat shading: one normal per polygon from screen space derivatives
    vec3 N = flatShading ? normalize(cross(dFdx(fPosWorld), dFdy(fPosWorld)))
                         : normalize(fNormal);
    if (!gl_FrontFacing && !flatShading) N = -N;

    vec3 color;
    float outAlpha = alpha;

    if (objectMode == 1) {
        // ---------------------------------------------------- hologram
        float fresnel = pow(1.0 - abs(dot(N, V)), 2.0);
        float scan = 0.55 + 0.45 * sin(fPosWorld.y * 60.0 - time * 8.0);
        float flicker = 0.85 + 0.15 * sin(time * 37.0) * sin(time * 11.0);
        color = emissiveColor * (0.25 + 1.6 * fresnel) * scan * flicker;
        outAlpha = alpha * (0.35 + 0.65 * fresnel);
    }
    else if (objectMode == 2) {
        // ---------------------------------------------------- neon / emissive only
        color = emissiveColor * texture(emissionTexture, fTexCoords).rgb + matColor * texDiffuse.rgb * 0.02;
    }
    else {
        // ---------------------------------------------------- lit surface
        vec3 albedo = texDiffuse.rgb * matColor;
        float specK = specStrength * texture(specularTexture, fTexCoords).r;
        float shin = shininess;

        // wet look: darker albedo, much stronger and sharper highlights
        float w = wetness * wetFactor;
        float puddle = 0.0;
        bool wetGround = w > 0.0 && N.y > 0.9 && fPosWorld.y < 0.3;
        if (wetGround) {
            // puddles: where a low frequency noise is high the ground is covered with water
            float pn = valueNoise(fPosWorld.xz * 0.35) * 0.65 + valueNoise(fPosWorld.xz * 1.3) * 0.35;
            puddle = smoothstep(0.50, 0.58, pn) * w;
            if (puddle > 0.0)
                N = normalize(N + rippleNormal(fPosWorld.xz) * 0.35 * puddle * wetness);
        }
        albedo *= mix(1.0, 0.55, w);
        albedo *= mix(1.0, 0.3, puddle);
        specK = mix(specK, 0.25 + 2.2 * specK, w);
        specK = mix(specK, 3.0, puddle);
        shin = mix(shin, shin * 4.0 + 64.0, w);
        shin = mix(shin, 900.0, puddle);

        // hemispheric ambient (global light)
        float up = N.y * 0.5 + 0.5;
        vec3 lighting = albedo * mix(ambientGround, ambientSky, up);

        // global directional light with shadows
        if (dirLightOn) {
            vec3 L = normalize(dirLightDir);
            float shadow = shadowsOn ? computeShadow(N, L) : 0.0;
            lighting += (1.0 - shadow) * blinnPhong(N, V, L, dirLightColor, albedo, specK, shin);
        }

        // local point lights (quadratic attenuation, smooth radius cut-off)
        for (int i = 0; i < numPointLights; i++) {
            vec3 Lv = pointPos[i] - fPosWorld;
            float d = length(Lv);
            if (d > pointRadius[i]) continue;
            vec3 L = Lv / d;
            float att = 1.0 / (1.0 + 0.35 * d + 0.12 * d * d);
            float win = 1.0 - smoothstep(pointRadius[i] * 0.6, pointRadius[i], d);
            lighting += blinnPhong(N, V, L, pointColor[i] * att * win, albedo, specK, shin);
        }

        // spot lights
        for (int i = 0; i < numSpotLights; i++) {
            vec3 Lv = spotPos[i] - fPosWorld;
            float d = length(Lv);
            if (d > spotRange[i]) continue;
            vec3 L = Lv / d;
            float theta = dot(-L, normalize(spotDir[i]));
            float cone = clamp((theta - spotCosOuter[i]) / (spotCosInner[i] - spotCosOuter[i]), 0.0, 1.0);
            if (cone <= 0.0) continue;
            float att = 1.0 / (1.0 + 0.09 * d + 0.02 * d * d);
            float win = 1.0 - smoothstep(spotRange[i] * 0.7, spotRange[i], d);
            lighting += blinnPhong(N, V, L, spotColor[i] * cone * att * win, albedo, specK, shin);
        }

        // neon reflected by the wet street
        if (wetGround) lighting += wetReflections(V, N, w, puddle);

        // self illumination (lit windows, lamp heads ...)
        lighting += emissiveColor * texture(emissionTexture, fTexCoords).rgb;
        color = lighting;
    }

    // ---------------------------------------------------- fog (exponential squared)
    if (fogOn) {
        float f = exp(-pow(fogDensity * dist, 2.0));
        color = mix(fogColor, color, f);
        color += fogInScatter(cameraPos, -V, dist);
    }

    // the output stays in linear HDR (it can be > 1); composite.frag adds bloom and tone maps
    fColor = vec4(color, outAlpha);
}
