#version 410 core
// full screen triangle generated from gl_VertexID (no vertex buffer needed)
out vec2 fUV;
void main()
{
    vec2 p = vec2((gl_VertexID << 1) & 2, gl_VertexID & 2);   // (0,0) (2,0) (0,2)
    fUV = p;
    gl_Position = vec4(p * 2.0 - 1.0, 0.0, 1.0);
}
