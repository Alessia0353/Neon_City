#version 410 core
// Bloom, step 2: upsample with a 3x3 tent filter. The result is ADDED (blending GL_ONE, GL_ONE)
// to the next bigger mip level, so in the end mip 0 holds the sum of all blur sizes.
in vec2 fUV;
out vec4 fColor;

uniform sampler2D srcTexture;
uniform vec2 srcTexel;
uniform float radius;           // filter radius in texels

vec3 S(vec2 o) { return texture(srcTexture, fUV + o * srcTexel * radius).rgb; }

void main()
{
    vec3 col = S(vec2(0, 0)) * 4.0;
    col += (S(vec2(-1, 0)) + S(vec2(1, 0)) + S(vec2(0, -1)) + S(vec2(0, 1))) * 2.0;
    col += S(vec2(-1, -1)) + S(vec2(1, -1)) + S(vec2(-1, 1)) + S(vec2(1, 1));
    fColor = vec4(col / 16.0, 1.0);
}
