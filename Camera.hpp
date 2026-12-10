#ifndef Camera_hpp
#define Camera_hpp

#include <glm/glm.hpp>
#include <glm/gtx/transform.hpp>

namespace gps {

    enum MOVE_DIRECTION {MOVE_FORWARD, MOVE_BACKWARD, MOVE_RIGHT, MOVE_LEFT, MOVE_UP, MOVE_DOWN};

    class Camera {

    public:
        //Camera constructor
        Camera(glm::vec3 cameraPosition, glm::vec3 cameraTarget, glm::vec3 cameraUp);
        //return the view matrix, using the glm::lookAt() function
        glm::mat4 getViewMatrix();
        //update the camera internal parameters following a camera move event
        //if 'horizontalOnly' is true the camera moves only in the XZ plane (walking mode)
        void move(MOVE_DIRECTION direction, float speed, bool horizontalOnly = false);
        //update the camera internal parameters following a camera rotate event
        //yaw - camera rotation around the y axis
        //pitch - camera rotation around the x axis
        void rotate(float pitch, float yaw);

        //place the camera at 'position' looking at 'target' (used by the cinematic tour)
        void lookAt(glm::vec3 position, glm::vec3 target);

        glm::vec3 getPosition() const { return cameraPosition; }
        void setPosition(glm::vec3 p);
        glm::vec3 getFront() const { return cameraFrontDirection; }
        glm::vec3 getRight() const { return cameraRightDirection; }

    private:
        glm::vec3 cameraPosition;
        glm::vec3 cameraTarget;
        glm::vec3 cameraFrontDirection;
        glm::vec3 cameraRightDirection;
        glm::vec3 cameraUpDirection;
        glm::vec3 worldUp;
        float yaw;   // degrees
        float pitch; // degrees

        void updateVectors();
    };
}

#endif /* Camera_hpp */
