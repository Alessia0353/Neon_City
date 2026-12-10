#include "Rain.hpp"
#include <cstdlib>
#include <cstddef>

namespace gps {

    static const float AREA = 28.0f;     // half size of the rain box around the camera
    static const float TOP = 26.0f;      // height of the rain box above the camera

    static float frand() { return (float)rand() / (float)RAND_MAX; }

    void Rain::init(int maxDrops) {
        drops.resize(maxDrops);
        vertices.resize(maxDrops * 2);
        for (auto& d : drops) respawn(d, glm::vec3(0.0f, 2.0f, 0.0f), true);

        glGenVertexArrays(1, &vao);
        glGenBuffers(1, &vbo);
        glBindVertexArray(vao);
        glBindBuffer(GL_ARRAY_BUFFER, vbo);
        glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(LineVertex), nullptr, GL_DYNAMIC_DRAW);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(LineVertex), (void*)0);
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(1, 1, GL_FLOAT, GL_FALSE, sizeof(LineVertex), (void*)offsetof(LineVertex, alpha));
        glBindVertexArray(0);
    }

    void Rain::respawn(Drop& d, const glm::vec3& cam, bool anyHeight) {
        d.pos.x = cam.x + (frand() * 2.0f - 1.0f) * AREA;
        d.pos.z = cam.z + (frand() * 2.0f - 1.0f) * AREA;
        d.pos.y = anyHeight ? frand() * (cam.y + TOP) : cam.y + TOP * (0.7f + 0.3f * frand());
        d.speed = 14.0f + frand() * 6.0f;
    }

    void Rain::update(float dt, const glm::vec3& cam, const glm::vec3& wind, float intensity) {
        activeDrops = (int)(drops.size() * glm::clamp(intensity, 0.0f, 1.0f));
        for (int i = 0; i < activeDrops; i++) {
            Drop& d = drops[i];
            glm::vec3 vel(wind.x, -d.speed, wind.z);
            d.pos += vel * dt;
            // wrap drops horizontally so the box follows the camera
            if (d.pos.x < cam.x - AREA) d.pos.x += 2 * AREA;
            if (d.pos.x > cam.x + AREA) d.pos.x -= 2 * AREA;
            if (d.pos.z < cam.z - AREA) d.pos.z += 2 * AREA;
            if (d.pos.z > cam.z + AREA) d.pos.z -= 2 * AREA;
            if (d.pos.y < 0.0f) respawn(d, cam, false);

            // streak: head at the drop, tail along the opposite of the velocity
            glm::vec3 tail = d.pos - vel * 0.035f;
            vertices[2 * i]     = {d.pos, 1.0f};
            vertices[2 * i + 1] = {tail, 0.0f};
        }
        if (activeDrops > 0) {
            glBindBuffer(GL_ARRAY_BUFFER, vbo);
            glBufferSubData(GL_ARRAY_BUFFER, 0, activeDrops * 2 * sizeof(LineVertex), vertices.data());
            glBindBuffer(GL_ARRAY_BUFFER, 0);
        }
    }

    void Rain::draw() {
        if (activeDrops <= 0) return;
        glBindVertexArray(vao);
        glDrawArrays(GL_LINES, 0, activeDrops * 2);
        glBindVertexArray(0);
    }

    void Rain::cleanup() {
        if (vbo) glDeleteBuffers(1, &vbo);
        if (vao) glDeleteVertexArrays(1, &vao);
    }
}
