#version 410 core
// Final full screen pass: HDR scene + bloom -> tone mapping (ACES filmic) -> colour grading,
// vignette, chromatic aberration and film grain. Output goes to the sRGB window framebuffer.
in vec2 fUV;
out vec4 fColor;

uniform sampler2D hdrTexture;    // the scene, linear HDR colours (RGBA16F)
uniform sampler2D bloomTexture;  // mip 0 of the bloom chain (half resolution)
uniform bool  bloomOn;
uniform float bloomStrength;
uniform bool  filmOn;            // vignette + chromatic aberration + grain
uniform float exposure;
uniform float time;

// ACES filmic tone mapping curve (Krzysztof Narkowicz fit)
vec3 aces(vec3 x)
{
    const float a = 2.51, b = 0.03, c = 2.43, d = 0.59, e = 0.14;
    return clamp((x * (a * x + b)) / (x * (c * x + d) + e), 0.0, 1.0);
}

float hash(vec2 p) { return fract(sin(dot(p, vec2(12.9898, 78.233))) * 43758.5453); }

void main()
{
    vec2 fromCenter = fUV - 0.5;
    vec3 hdr;
    if (filmOn) {
        // chromatic aberration: red and blue are sampled a bit apart, more towards the edges
        vec2 off = fromCenter * dot(fromCenter, fromCenter) * 0.012;
        hdr.r = texture(hdrTexture, fUV + off).r;
        hdr.g = texture(hdrTexture, fUV).g;
        hdr.b = texture(hdrTexture, fUV - off).b;
    } else {
        hdr = texture(hdrTexture, fUV).rgb;
    }

    if (bloomOn)
        hdr += texture(bloomTexture, fUV).rgb * bloomStrength;

    vec3 col = aces(hdr * exposure);

    if (filmOn) {
        // colour grading: cool (teal) shadows, warm/magenta highlights
        float lum = dot(col, vec3(0.2126, 0.7152, 0.0722));
        col *= mix(vec3(0.92, 1.0, 1.08), vec3(1.05, 0.98, 1.0), smoothstep(0.0, 0.6, lum));
        // vignette
        float v = smoothstep(0.85, 0.25, length(fromCenter * vec2(1.25, 1.0)));
        col *= mix(0.55, 1.0, v);
        // film grain (very light, changes every frame)
        col += (hash(fUV * 1000.0 + fract(time) * 100.0) - 0.5) * 0.012;
    }
    fColor = vec4(max(col, vec3(0.0)), 1.0);
}
