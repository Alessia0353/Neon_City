#include "Geometry.hpp"
#include "stb_image.h"

#include <cmath>
#include <cstring>
#include <iostream>
#include <vector>

#ifndef GL_TEXTURE_MAX_ANISOTROPY_EXT
#define GL_TEXTURE_MAX_ANISOTROPY_EXT 0x84FE
#endif
#ifndef GL_MAX_TEXTURE_MAX_ANISOTROPY_EXT
#define GL_MAX_TEXTURE_MAX_ANISOTROPY_EXT 0x84FF
#endif

namespace gps {
namespace geo {

    static const float PI_F = 3.14159265358979f;

    static void addQuad(std::vector<Vertex>& v, std::vector<GLuint>& idx,
                        glm::vec3 p0, glm::vec3 p1, glm::vec3 p2, glm::vec3 p3,
                        glm::vec3 n, glm::vec2 t0, glm::vec2 t1, glm::vec2 t2, glm::vec2 t3) {
        GLuint base = (GLuint)v.size();
        v.push_back({p0, n, t0});
        v.push_back({p1, n, t1});
        v.push_back({p2, n, t2});
        v.push_back({p3, n, t3});
        // counter clockwise: p0 p1 p2, p0 p2 p3
        idx.push_back(base); idx.push_back(base + 1); idx.push_back(base + 2);
        idx.push_back(base); idx.push_back(base + 2); idx.push_back(base + 3);
    }

    // one rectangular face made of nu x nv quads: corner 'o', edge vectors 'eu' and 'ev'
    static void addFace(std::vector<Vertex>& v, std::vector<GLuint>& idx, glm::vec3 o, glm::vec3 eu, glm::vec3 ev,
                        glm::vec3 n, glm::vec2 uvMax, int nu, int nv, bool constUV) {
        GLuint base = (GLuint)v.size();
        for (int j = 0; j <= nv; j++) {
            for (int i = 0; i <= nu; i++) {
                float fu = (float)i / nu, fv = (float)j / nv;
                glm::vec2 uv = constUV ? glm::vec2(0.005f, 0.005f) : glm::vec2(fu * uvMax.x, fv * uvMax.y);
                v.push_back({o + eu * fu + ev * fv, n, uv});
            }
        }
        for (int j = 0; j < nv; j++) {
            for (int i = 0; i < nu; i++) {
                GLuint a = base + j * (nu + 1) + i, b = a + 1, c = a + (nu + 1), d = c + 1;
                idx.push_back(a); idx.push_back(b); idx.push_back(d);
                idx.push_back(a); idx.push_back(d); idx.push_back(c);
            }
        }
    }

    Mesh box(glm::vec3 size, bool worldUV, float uvTile, bool roofUV) {
        std::vector<Vertex> v;
        std::vector<GLuint> idx;
        glm::vec3 h = size * 0.5f;
        float sx = worldUV ? size.x / uvTile : 1.0f;
        float sy = worldUV ? size.y / uvTile : 1.0f;
        float sz = worldUV ? size.z / uvTile : 1.0f;
        // large (world UV) boxes are subdivided every ~5 m: nicer wireframe / point views
        // and better per-vertex precision, still very cheap
        auto seg = [&](float len) { return worldUV ? glm::max(1, (int)ceilf(len / 5.0f)) : 1; };
        int nx = seg(size.x), ny = seg(size.y), nz = seg(size.z);

        // front (+Z), back (-Z), right (+X), left (-X)  - all counter clockwise seen from outside
        addFace(v, idx, {-h.x, -h.y, h.z}, {size.x, 0, 0}, {0, size.y, 0}, {0, 0, 1}, {sx, sy}, nx, ny, false);
        addFace(v, idx, {h.x, -h.y, -h.z}, {-size.x, 0, 0}, {0, size.y, 0}, {0, 0, -1}, {sx, sy}, nx, ny, false);
        addFace(v, idx, {h.x, -h.y, h.z}, {0, 0, -size.z}, {0, size.y, 0}, {1, 0, 0}, {sz, sy}, nz, ny, false);
        addFace(v, idx, {-h.x, -h.y, -h.z}, {0, 0, size.z}, {0, size.y, 0}, {-1, 0, 0}, {sz, sy}, nz, ny, false);
        // top (+Y) and bottom (-Y)
        addFace(v, idx, {-h.x, h.y, h.z}, {size.x, 0, 0}, {0, 0, -size.z}, {0, 1, 0}, {sx, sz}, nx, nz, roofUV);
        addFace(v, idx, {-h.x, -h.y, -h.z}, {size.x, 0, 0}, {0, 0, size.z}, {0, -1, 0}, {sx, sz}, nx, nz, roofUV);

        return Mesh(v, idx, std::vector<Texture>());
    }

    Mesh plane(float sizeX, float sizeZ, float uvTile) {
        std::vector<Vertex> v;
        std::vector<GLuint> idx;
        // subdivide the plane so per-vertex effects / wireframe look meaningful
        const int N = 32;
        for (int i = 0; i <= N; i++) {
            for (int j = 0; j <= N; j++) {
                float x = -sizeX / 2 + sizeX * j / N;
                float z = -sizeZ / 2 + sizeZ * i / N;
                v.push_back({glm::vec3(x, 0, z), glm::vec3(0, 1, 0), glm::vec2(x / uvTile, -z / uvTile)});
            }
        }
        for (int i = 0; i < N; i++) {
            for (int j = 0; j < N; j++) {
                GLuint a = i * (N + 1) + j, b = a + 1, c = a + (N + 1), d = c + 1;
                // CCW seen from +Y
                idx.push_back(a); idx.push_back(c); idx.push_back(d);
                idx.push_back(a); idx.push_back(d); idx.push_back(b);
            }
        }
        return Mesh(v, idx, std::vector<Texture>());
    }

    Mesh quad(float w, float hgt) {
        std::vector<Vertex> v;
        std::vector<GLuint> idx;
        addQuad(v, idx, {-w / 2, -hgt / 2, 0}, {w / 2, -hgt / 2, 0}, {w / 2, hgt / 2, 0}, {-w / 2, hgt / 2, 0},
                {0, 0, 1}, {0, 0}, {1, 0}, {1, 1}, {0, 1});
        return Mesh(v, idx, std::vector<Texture>());
    }

    Mesh cylinder(float r, float hgt, int seg) {
        std::vector<Vertex> v;
        std::vector<GLuint> idx;
        // side
        for (int i = 0; i <= seg; i++) {
            float a = 2 * PI_F * i / seg;
            glm::vec3 n(cosf(a), 0, -sinf(a));
            float u = (float)i / seg;
            v.push_back({n * r, n, glm::vec2(u, 0)});
            v.push_back({n * r + glm::vec3(0, hgt, 0), n, glm::vec2(u, 1)});
        }
        for (int i = 0; i < seg; i++) {
            GLuint a = i * 2, b = a + 1, c = a + 2, d = a + 3;
            idx.push_back(a); idx.push_back(c); idx.push_back(d);
            idx.push_back(a); idx.push_back(d); idx.push_back(b);
        }
        // caps
        for (int cap = 0; cap < 2; cap++) {
            float y = cap ? hgt : 0.0f;
            glm::vec3 n(0, cap ? 1.0f : -1.0f, 0);
            GLuint center = (GLuint)v.size();
            v.push_back({glm::vec3(0, y, 0), n, glm::vec2(0.5f, 0.5f)});
            for (int i = 0; i <= seg; i++) {
                float a = 2 * PI_F * i / seg;
                v.push_back({glm::vec3(cosf(a) * r, y, -sinf(a) * r), n,
                             glm::vec2(0.5f + 0.5f * cosf(a), 0.5f + 0.5f * sinf(a))});
            }
            for (int i = 0; i < seg; i++) {
                if (cap) { idx.push_back(center); idx.push_back(center + 1 + i); idx.push_back(center + 2 + i); }
                else     { idx.push_back(center); idx.push_back(center + 2 + i); idx.push_back(center + 1 + i); }
            }
        }
        return Mesh(v, idx, std::vector<Texture>());
    }

    Mesh torus(float R, float r, int segR, int segr) {
        std::vector<Vertex> v;
        std::vector<GLuint> idx;
        for (int i = 0; i <= segR; i++) {
            float a = 2 * PI_F * i / segR;
            glm::vec3 c(cosf(a) * R, 0, -sinf(a) * R);          // centre of the tube
            glm::vec3 out(cosf(a), 0, -sinf(a));               // direction away from the axis
            for (int j = 0; j <= segr; j++) {
                float b = 2 * PI_F * j / segr;
                glm::vec3 n = out * cosf(b) + glm::vec3(0, 1, 0) * sinf(b);
                v.push_back({c + n * r, n, glm::vec2((float)i / segR, (float)j / segr)});
            }
        }
        for (int i = 0; i < segR; i++) {
            for (int j = 0; j < segr; j++) {
                GLuint a = i * (segr + 1) + j, b = a + segr + 1;
                idx.push_back(a); idx.push_back(b); idx.push_back(b + 1);
                idx.push_back(a); idx.push_back(b + 1); idx.push_back(a + 1);
            }
        }
        return Mesh(v, idx, std::vector<Texture>());
    }

    Mesh cone(float rb, float rt, float h, int seg) {
        std::vector<Vertex> v;
        std::vector<GLuint> idx;
        float slope = (rb - rt) / h;
        for (int i = 0; i <= seg; i++) {
            float a = 2 * PI_F * i / seg;
            glm::vec3 d(cosf(a), 0, -sinf(a));
            glm::vec3 n = glm::normalize(d + glm::vec3(0, slope, 0));
            v.push_back({d * rb, n, glm::vec2((float)i / seg, 0)});
            v.push_back({d * rt + glm::vec3(0, h, 0), n, glm::vec2((float)i / seg, 1)});
        }
        for (int i = 0; i < seg; i++) {
            GLuint a = i * 2, b = a + 1, c = a + 2, d = a + 3;
            idx.push_back(a); idx.push_back(c); idx.push_back(d);
            idx.push_back(a); idx.push_back(d); idx.push_back(b);
        }
        return Mesh(v, idx, std::vector<Texture>());
    }

    Mesh octahedron(float r) {
        std::vector<Vertex> v;
        std::vector<GLuint> idx;
        glm::vec3 P[6] = {{r, 0, 0}, {-r, 0, 0}, {0, r * 1.4f, 0}, {0, -r * 1.4f, 0}, {0, 0, r}, {0, 0, -r}};
        int F[8][3] = {{4, 0, 2}, {0, 5, 2}, {5, 1, 2}, {1, 4, 2}, {0, 4, 3}, {5, 0, 3}, {1, 5, 3}, {4, 1, 3}};
        for (int f = 0; f < 8; f++) {
            glm::vec3 a = P[F[f][0]], b = P[F[f][1]], c = P[F[f][2]];
            glm::vec3 n = glm::normalize(glm::cross(b - a, c - a));
            GLuint base = (GLuint)v.size();
            v.push_back({a, n, {0, 0}});
            v.push_back({b, n, {1, 0}});
            v.push_back({c, n, {0.5f, 1}});
            idx.push_back(base); idx.push_back(base + 1); idx.push_back(base + 2);
        }
        return Mesh(v, idx, std::vector<Texture>());
    }

    Mesh sphere(float r, int rings, int sectors) {
        std::vector<Vertex> v;
        std::vector<GLuint> idx;
        for (int i = 0; i <= rings; i++) {
            float phi = PI_F * i / rings; // 0..PI from top
            for (int j = 0; j <= sectors; j++) {
                float th = 2 * PI_F * j / sectors;
                glm::vec3 n(sinf(phi) * cosf(th), cosf(phi), -sinf(phi) * sinf(th));
                v.push_back({n * r, n, glm::vec2((float)j / sectors, 1.0f - (float)i / rings)});
            }
        }
        for (int i = 0; i < rings; i++) {
            for (int j = 0; j < sectors; j++) {
                GLuint a = i * (sectors + 1) + j, b = a + 1, c = a + (sectors + 1), d = c + 1;
                idx.push_back(a); idx.push_back(c); idx.push_back(d);
                idx.push_back(a); idx.push_back(d); idx.push_back(b);
            }
        }
        return Mesh(v, idx, std::vector<Texture>());
    }
} // namespace geo

    static float queryMaxAnisotropy() {
        // look for the anisotropic filtering extension (core since OpenGL 4.6)
        GLint n = 0;
        glGetIntegerv(GL_NUM_EXTENSIONS, &n);
        for (GLint i = 0; i < n; i++) {
            const char* ext = (const char*)glGetStringi(GL_EXTENSIONS, i);
            if (ext && (strcmp(ext, "GL_EXT_texture_filter_anisotropic") == 0 ||
                        strcmp(ext, "GL_ARB_texture_filter_anisotropic") == 0)) {
                GLfloat maxAniso = 1.0f;
                glGetFloatv(GL_MAX_TEXTURE_MAX_ANISOTROPY_EXT, &maxAniso);
                return maxAniso;
            }
        }
        return 1.0f;
    }

    GLuint loadTexture(const std::string& path, bool srgb, bool clampToEdge) {
        static float maxAniso = -1.0f;
        if (maxAniso < 0.0f) maxAniso = queryMaxAnisotropy();

        int x, y, n;
        stbi_set_flip_vertically_on_load(true);
        unsigned char* data = stbi_load(path.c_str(), &x, &y, &n, 4);
        stbi_set_flip_vertically_on_load(false); // Model3D flips manually
        if (!data) {
            std::cerr << "ERROR: could not load texture " << path << std::endl;
            // 1x1 magenta fallback so the error is visible
            unsigned char px[4] = {255, 0, 255, 255};
            GLuint id;
            glGenTextures(1, &id);
            glBindTexture(GL_TEXTURE_2D, id);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, px);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
            return id;
        }

        GLuint id;
        glGenTextures(1, &id);
        glBindTexture(GL_TEXTURE_2D, id);
        glTexImage2D(GL_TEXTURE_2D, 0, srgb ? GL_SRGB8_ALPHA8 : GL_RGBA8, x, y, 0, GL_RGBA, GL_UNSIGNED_BYTE, data);
        glGenerateMipmap(GL_TEXTURE_2D);   // level of detail: mip-mapping
        GLint wrap = clampToEdge ? GL_CLAMP_TO_EDGE : GL_REPEAT;
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, wrap);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, wrap);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR); // trilinear
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        if (maxAniso > 1.0f) {
            glTexParameterf(GL_TEXTURE_2D, GL_TEXTURE_MAX_ANISOTROPY_EXT, glm::min(8.0f, maxAniso));
        }
        glBindTexture(GL_TEXTURE_2D, 0);
        stbi_image_free(data);
        return id;
    }
}
