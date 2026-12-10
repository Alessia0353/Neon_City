//
//  Rain.hpp
//  Simple CPU particle system for rain drops, rendered as GL_LINES streaks.
//  Drops live in a box that follows the camera so only a few thousand
//  particles are needed (cheap on weak hardware).
//

#ifndef Rain_hpp
#define Rain_hpp

#if defined (__APPLE__)
    #define GL_SILENCE_DEPRECATION
    #include <OpenGL/gl3.h>
#else
    #define GLEW_STATIC
    #include <GL/glew.h>
#endif

#include <glm/glm.hpp>
#include <vector>

namespace gps {

    class Rain {
    public:
        void init(int maxDrops);
        // wind: horizontal wind velocity (m/s), intensity: 0..1 share of active drops
        void update(float dt, const glm::vec3& cameraPos, const glm::vec3& wind, float intensity);
        void draw();
        void cleanup();

    private:
        struct Drop { glm::vec3 pos; float speed; };
        struct LineVertex { glm::vec3 pos; float alpha; };

        std::vector<Drop> drops;
        std::vector<LineVertex> vertices;
        int activeDrops = 0;
        GLuint vao = 0, vbo = 0;

        void respawn(Drop& d, const glm::vec3& cameraPos, bool anyHeight);
    };
}

#endif
