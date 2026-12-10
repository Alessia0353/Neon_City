#version 410 core
// Bloom, step 1: downsample. Every mip level is half the size of the previous one.
// 13 samples (pattern from "Next Generation Post Processing in Call of Duty: Advanced Warfare")
// give a smooth, flicker free average. On the first level only the bright part of the image is kept.
in vec2 fUV;
out vec4 fColor;

uniform sampler2D srcTexture;
uniform vec2 srcTexel;          // 1 / size of the source texture
uniform bool firstPass;
uniform float threshold;        // brightness where bloom starts

vec3 S(vec2 o) { return texture(srcTexture, fUV + o * srcTexel).rgb; }

void main()
{
    vec3 a = S(vec2(-2, 2)), b = S(vec2(0, 2)), c = S(vec2(2, 2));
    vec3 d = S(vec2(-2, 0)), e = S(vec2(0, 0)), f = S(vec2(2, 0));
    vec3 g = S(vec2(-2, -2)), h = S(vec2(0, -2)), i = S(vec2(2, -2));
    vec3 j = S(vec2(-1, 1)), k = S(vec2(1, 1)), l = S(vec2(-1, -1)), m = S(vec2(1, -1));

    vec3 col = e * 0.125;
    col += (a + c + g + i) * 0.03125;
    col += (b + d + f + h) * 0.0625;
    col += (j + k + l + m) * 0.125;

    if (firstPass) {
        // soft threshold: only light brighter than 'threshold' produces bloom
        float br = max(col.r, max(col.g, col.b));
        float soft = clamp(br - threshold * 0.5, 0.0, threshold);
        soft = soft * soft / (4.0 * threshold + 1e-4);
        float contrib = max(soft, br - threshold) / max(br, 1e-4);
        col *= contrib;
    }
    fColor = vec4(max(col, vec3(0.0)), 1.0);
}
