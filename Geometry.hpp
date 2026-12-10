//
//  Geometry.hpp
//  Procedural mesh generation + texture loading helpers for the Cyberpunk City scene.
//  All generated meshes use the gps::Mesh class from the starter project.
//

#ifndef Geometry_hpp
#define Geometry_hpp

#include "Mesh.hpp"
#include <glm/glm.hpp>
#include <string>

namespace gps {

    namespace geo {

        // Axis aligned box centred in the origin with the given size.
        // If 'worldUV' is true the texture coordinates are expressed in world units
        // divided by 'uvTile' (so textures keep the same physical size on any box).
        // If 'roofUV' is true the top/bottom faces map to the (0.005,0.005) texel
        // (plain wall colour of the facade textures).
        Mesh box(glm::vec3 size, bool worldUV = false, float uvTile = 1.0f, bool roofUV = false);

        // Horizontal plane (XZ), centred in origin, normal +Y, UVs tiled every 'uvTile' units.
        Mesh plane(float sizeX, float sizeZ, float uvTile);

        // Vertical quad in the XY plane facing +Z (used for neon signs), UV 0..1.
        Mesh quad(float width, float height);

        // Cylinder along Y axis, base at y=0, 'segments' subdivisions, with caps.
        Mesh cylinder(float radius, float height, int segments);

        // Torus (ring) in the XZ plane: R = ring radius, r = tube radius. Used for the hologram rings.
        Mesh torus(float R, float r, int segR, int segr);

        // Open cone / truncated cone along Y (base radius rb at y=0, top radius rt at y=h), no caps.
        // Used for the light beam of the hologram projector.
        Mesh cone(float rb, float rt, float h, int seg);

        // Octahedron (diamond).
        Mesh octahedron(float radius);

        // UV sphere (low poly) - used for lamp heads / drone body / moon.
        Mesh sphere(float radius, int rings, int sectors);
    }

    // Loads an image file as a mipmapped, repeated texture (with anisotropic filtering if available).
    // srgb = true for colour textures (diffuse/emission), false for data (specular masks).
    GLuint loadTexture(const std::string& path, bool srgb, bool clampToEdge = false);
}

#endif /* Geometry_hpp */
