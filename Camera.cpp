#include "Camera.hpp"
#include <cmath>

namespace gps {

    //Camera constructor
    Camera::Camera(glm::vec3 cameraPosition, glm::vec3 cameraTarget, glm::vec3 cameraUp) {
        this->worldUp = glm::normalize(cameraUp);
        lookAt(cameraPosition, cameraTarget);
    }

    void Camera::lookAt(glm::vec3 position, glm::vec3 target) {
        this->cameraPosition = position;
        glm::vec3 dir = glm::normalize(target - position);
        // recover yaw/pitch from the direction so that mouse look continues smoothly
        pitch = glm::degrees(asinf(glm::clamp(dir.y, -1.0f, 1.0f)));
        yaw = glm::degrees(atan2f(dir.z, dir.x));
        updateVectors();
    }

    void Camera::setPosition(glm::vec3 p) {
        cameraPosition = p;
        cameraTarget = cameraPosition + cameraFrontDirection;
    }

    void Camera::updateVectors() {
        glm::vec3 front;
        front.x = cosf(glm::radians(yaw)) * cosf(glm::radians(pitch));
        front.y = sinf(glm::radians(pitch));
        front.z = sinf(glm::radians(yaw)) * cosf(glm::radians(pitch));
        cameraFrontDirection = glm::normalize(front);
        cameraRightDirection = glm::normalize(glm::cross(cameraFrontDirection, worldUp));
        cameraUpDirection = glm::normalize(glm::cross(cameraRightDirection, cameraFrontDirection));
        cameraTarget = cameraPosition + cameraFrontDirection;
    }

    //return the view matrix, using the glm::lookAt() function
    glm::mat4 Camera::getViewMatrix() {
        return glm::lookAt(cameraPosition, cameraTarget, cameraUpDirection);
    }

    //update the camera internal parameters following a camera move event
    void Camera::move(MOVE_DIRECTION direction, float speed, bool horizontalOnly) {
        glm::vec3 front = cameraFrontDirection;
        if (horizontalOnly) {
            front.y = 0.0f;
            if (glm::length(front) > 1e-4f) front = glm::normalize(front);
        }
        switch (direction) {
            case MOVE_FORWARD:  cameraPosition += front * speed; break;
            case MOVE_BACKWARD: cameraPosition -= front * speed; break;
            case MOVE_RIGHT:    cameraPosition += cameraRightDirection * speed; break;
            case MOVE_LEFT:     cameraPosition -= cameraRightDirection * speed; break;
            case MOVE_UP:       cameraPosition += worldUp * speed; break;
            case MOVE_DOWN:     cameraPosition -= worldUp * speed; break;
        }
        cameraTarget = cameraPosition + cameraFrontDirection;
    }

    //update the camera internal parameters following a camera rotate event
    //yaw - camera rotation around the y axis
    //pitch - camera rotation around the x axis
    void Camera::rotate(float pitchDelta, float yawDelta) {
        yaw += yawDelta;
        pitch = glm::clamp(pitch + pitchDelta, -89.0f, 89.0f);
        updateVectors();
    }
}
