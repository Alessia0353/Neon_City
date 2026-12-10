//
//  NEON RAIN - a small cyberpunk mini game built on the "OpenGL Project Core" starter.
//
//  Walk or fly through a rainy neon city at night. A car drives down the main
//  boulevard under neon arches. Every visual effect can be switched on/off with one key
//  (see printHelp() or the documentation for the full list of controls).
//

#if defined (__APPLE__)
    #define GLFW_INCLUDE_GLCOREARB
    #define GL_SILENCE_DEPRECATION
#else
    #define GLEW_STATIC
    #include <GL/glew.h>
#endif

#include <GLFW/glfw3.h>

#include <glm/glm.hpp> //core glm functionality
#include <glm/gtc/matrix_transform.hpp> //glm extension for generating common transformation matrices
#include <glm/gtc/matrix_inverse.hpp> //glm extension for computing inverse matrices
#include <glm/gtc/type_ptr.hpp> //glm extension for accessing the internal data structure of glm types

#include "Window.h"
#include "Shader.hpp"
#include "Camera.hpp"
#include "Model3D.hpp"
#include "Geometry.hpp"
#include "Rain.hpp"

#include <iostream>
#include <fstream>
#include <sstream>
#include <vector>
#include <string>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

// =====================================================================================
//  constants
// =====================================================================================
static const float PI = 3.14159265358979f;
static const float BLOCK_PITCH = 30.0f;    // distance between city block centres
static const float BLOCK_SIZE = 20.0f;     // sidewalk slab size -> streets are 10 m wide
static const float WORLD_LIMIT = 78.0f;    // player can not leave this square
static const float EYE_HEIGHT = 1.7f;
static const float PLAYER_RADIUS = 0.3f;
static const float PLAYER_HEIGHT = 1.85f;
static const float STEP_HEIGHT = 0.45f;    // the player automatically climbs small steps (sidewalk)
static const int   SHADOW_SIZE = 2048;
static const int   RAIN_DROPS = 3500;

// =====================================================================================
//  window, matrices, camera
// =====================================================================================
gps::Window myWindow;

glm::mat4 view;
glm::mat4 projection;
glm::mat4 lightSpaceMatrix;
float fov = 55.0f;

gps::Camera myCamera(
    glm::vec3(0.0f, EYE_HEIGHT + 0.2f, 14.0f),
    glm::vec3(0.0f, 3.0f, 0.0f),
    glm::vec3(0.0f, 1.0f, 0.0f));

GLboolean pressedKeys[1024];

// shaders
gps::Shader sceneShader;
gps::Shader depthShader;
gps::Shader skyShader;
gps::Shader rainShader;
gps::Shader bloomDownShader;   // post processing: bloom downsample
gps::Shader bloomUpShader;     // post processing: bloom upsample
gps::Shader compositeShader;   // post processing: tone mapping, vignette ...

// =====================================================================================
//  global state - everything that can be toggled from the keyboard
// =====================================================================================
enum ViewMode { VIEW_SOLID = 0, VIEW_WIREFRAME = 1, VIEW_POINTS = 2 };
ViewMode viewMode = VIEW_SOLID;
bool flatShading = false;

bool rainOn = true;
bool fogOn = true;
bool windOn = true;
bool shadowsOn = true;
bool moonOn = true;       // global directional light
bool neonOn = true;       // neon signs + their point lights
bool lampsOn = true;      // street lamps (spot lights)
bool flashlightOn = false;
bool hologramMode = true; // the koi sculpture shown as a hologram or as a solid chrome/textured statue
bool flyMode = false;     // free flying camera (no gravity)
bool tourOn = false;      // cinematic camera animation
bool cursorCaptured = true;
bool paused = false;
bool bloomOn = true;      // B - neon glow (bloom)
bool filmOn = true;       // Y - cinematic filter (vignette, chromatic aberration, grain, colour grading)
bool handsOn = true;      // U - first person hands
bool wristScanOn = false; // G - raise the left arm and look at the wrist computer

float fogDensity = 0.018f;
float rainIntensity = 1.0f; // smoothed 0..1
float wetness = 1.0f;       // smoothed 0..1 (surfaces dry slowly)
float windStrength = 0.0f;  // smoothed m/s
glm::vec3 windVec(0.0f);

float simTime = 0.0f;
float holoGlitch = 0.0f;    // 0..1, short glitch bursts of the hologram

// first person hands animation state
float playerSpeed = 0.0f;   // measured horizontal speed (m/s)
float stepPhase = 0.0f;     // walking cycle angle
float moveBlend = 0.0f;     // 0 = standing .. 1 = walking
float runBlend = 0.0f;      // 0 = walking .. 1 = running
float wristRaise = 0.0f;    // 0 = arm down .. 1 = looking at the wrist computer
float landKick = 0.0f;      // hands dip when landing after a jump
float airVY = 0.0f;         // vertical speed while in the air
glm::vec2 handSway(0.0f);   // hands lag behind the mouse movement
float forcedHandSpeed = -1.0f; // screenshot mode: fake walking speed

// player physics
glm::vec3 playerFeet(0.0f, 0.2f, 14.0f);
float playerVY = 0.0f;
bool onGround = true;

// cinematic tour
float tourTime = 0.0f;
glm::vec3 savedCamPos;

// hologram (user transformable object)
glm::vec3 holoPos(0.0f, 3.4f, 0.0f);
float holoAngle = 0.0f;      // manual rotation (Q/E)
float holoScale = 1.6f;      // manual scale (Z/X)

// main boulevard (street along X at z = 15) with a car driving on it
static const float MAIN_STREET_Z = 15.0f;
glm::vec3 carGroundPos(0.0f);
float carWheelAngle = 0.0f;
float carGroundSpeed = 11.0f;

// mouse
double lastX = 0.0, lastY = 0.0;
bool firstMouse = true;

// command line screenshot mode (used to make the screenshots in the documentation)
std::string shotFile;
int shotFrames = 0;


//  error checking (from the starter project)
GLenum glCheckError_(const char *file, int line)
{
    GLenum errorCode;
    while ((errorCode = glGetError()) != GL_NO_ERROR) {
        std::string error;
        switch (errorCode) {
            case GL_INVALID_ENUM: error = "INVALID_ENUM"; break;
            case GL_INVALID_VALUE: error = "INVALID_VALUE"; break;
            case GL_INVALID_OPERATION: error = "INVALID_OPERATION"; break;
            case GL_OUT_OF_MEMORY: error = "OUT_OF_MEMORY"; break;
            case GL_INVALID_FRAMEBUFFER_OPERATION: error = "INVALID_FRAMEBUFFER_OPERATION"; break;
        }
        std::cout << error << " | " << file << " (" << line << ")" << std::endl;
    }
    return errorCode;
}
#define glCheckError() glCheckError_(__FILE__, __LINE__)


//  materials, meshes, scene entities
struct Material {
    GLuint diffuse = 0, specular = 0, emission = 0;
    glm::vec3 color = glm::vec3(1.0f);
    glm::vec3 emissive = glm::vec3(0.0f);
    float specStrength = 0.4f;
    float shininess = 32.0f;
    float alpha = 1.0f;
    float wet = 0.0f;
    glm::vec2 uvScale = glm::vec2(1.0f);
    int mode = 0;            // 0 lit, 1 hologram, 2 neon (unlit emissive)
    bool alphaTest = false;
};

struct AABB { glm::vec3 min, max; };

struct Entity {
    int mesh;
    glm::mat4 model;
    Material mat;
    bool castShadow;
};

struct Sign {
    glm::vec3 pos;      // centre (flat) or pivot (hanging)
    glm::vec3 normal;   // facade normal
    float yaw;
    bool hanging;
    int tex;
    glm::vec3 color;
    float phase;
    bool broken;        // flickering neon
};

struct Car {
    int path;           // 0 = lane along X, 1 = lane along Z, 2 = circle
    float lane, height, speed, phase;
    glm::vec3 paint, thruster;
    bool carriesLight;
    glm::vec3 pos, dir;
    float bank;
};

struct Lamp { 
    glm::vec3 base; 
    glm::vec3 head; 
    glm::vec3 dir; 
};
struct Fan {
    glm::vec3 pos; 
    float size; 
    float angle; 
};
struct Antenna { 
    glm::vec3 top; 
    float phase; 
};
struct Debris { 
    glm::vec3 pos; 
    glm::vec3 rot; 
    float speed; };
struct Arch { 
    float x; 
    glm::vec3 color; };

std::vector<gps::Mesh> meshes;
std::vector<Entity> entities;
std::vector<AABB> colliders;
std::vector<Sign> signs;
std::vector<Car> cars;
std::vector<Lamp> lamps;
std::vector<Fan> fans;
std::vector<Antenna> antennas;
std::vector<Debris> debris;
std::vector<Arch> arches;
static const size_t MAX_POINT_LIGHTS = 16;

gps::Model3D koi;           // loaded from models/koi/koi.obj (generated by tools/gen_koi.py)
gps::Rain rain;

// mesh ids
int M_BOX, M_GROUND, M_QUAD, M_CYL, M_OCTA, M_SPHERE, M_SIDEWALK, M_TORUS, M_CONE, M_SPHERE_HI;

// textures
GLuint texWhite, texBlack, texAsphalt, texAsphaltSpec, texSidewalk, texSidewalkSpec;
GLuint texFacade[3], texFacadeEmit[3], texFacadeSpec[3];
GLuint texMetal, texMetalSpec, texCrate, texRoadLine;
GLuint texSign[6];
GLuint texCarbon, texCarbonSpec, texWristUI;


// shadow map
GLuint shadowFBO = 0, shadowTex = 0;
GLuint skyVAO = 0;

// post processing render targets
//  msFBO   : multisampled (4x MSAA) HDR colour + depth, the whole scene is drawn here
//  hdrFBO  : the resolved HDR image (RGBA16F texture)
//  bloomTex: bloom mip chain, each level half the size of the previous one
static const int BLOOM_MIPS = 6;
GLuint msFBO = 0, msColorRB = 0, msDepthRB = 0;
GLuint hdrFBO = 0, hdrTex = 0;
GLuint bloomFBO = 0, bloomTex[BLOOM_MIPS] = {0};
int bloomW[BLOOM_MIPS], bloomH[BLOOM_MIPS];
int postW = 0, postH = 0, msaaSamples = 4;

// cached uniform locations of the scene shader for per object data
struct {
    GLint model, normalMatrix, uvScale, uvOffset, matColor, specStrength, shininess,
          emissiveColor, alpha, alphaTest, wetFactor, objectMode, bendAmp, bendFreq, bendPhase, glitch;
} U;
GLint depthModelLoc, depthLightLoc, depthBendAmp, depthBendFreq, depthBendPhase;

enum Pass { PASS_DEPTH, PASS_COLOR };
Pass currentPass = PASS_COLOR;

// light lists rebuilt every frame
std::vector<glm::vec3> pointPos, pointCol;
std::vector<float> pointRad;
struct SpotLight { glm::vec3 pos, dir, color; float inner, outer, range; };
std::vector<SpotLight> spots;

static float frand() {
    return (float)rand() / (float)RAND_MAX; 
}
static float frand(float a, float b) { 
    return a + (b - a) * frand(); 
}

static GLint loc(gps::Shader& s, const char* name) { 
    return glGetUniformLocation(s.shaderProgram, name); 
}

Material makeMat(GLuint diff, GLuint spec, GLuint emit) {
    Material m;
    m.diffuse = diff ? diff : texWhite;
    m.specular = spec ? spec : texWhite;
    m.emission = emit ? emit : texWhite;
    return m;
}

Material emissiveMat(glm::vec3 color) {
    Material m = makeMat(texBlack, texBlack, texWhite);
    m.color = glm::vec3(0.0f);
    m.emissive = color;
    m.specStrength = 0.0f;
    return m;
}

int addMesh(const gps::Mesh& m) {
    meshes.push_back(m);
    return (int)meshes.size() - 1;
}

void addEntity(int mesh, const glm::mat4& model, const Material& mat, bool castShadow = true) {
    entities.push_back({mesh, model, mat, castShadow});
}

void addCollider(glm::vec3 center, glm::vec3 size) {
    colliders.push_back({center - size * 0.5f, center + size * 0.5f});
}

// sends the transform and the material of one object to the shader of the current pass
void setObjectUniforms(const glm::mat4& model, const Material& mat) {
    if (currentPass == PASS_DEPTH) {
        glUniformMatrix4fv(depthModelLoc, 1, GL_FALSE, glm::value_ptr(model));
    } else {
        glm::mat3 normalMatrix = glm::mat3(glm::inverseTranspose(model));
        glUniformMatrix4fv(U.model, 1, GL_FALSE, glm::value_ptr(model));
        glUniformMatrix3fv(U.normalMatrix, 1, GL_FALSE, glm::value_ptr(normalMatrix));
        glUniform2fv(U.uvScale, 1, glm::value_ptr(mat.uvScale));
        glUniform2f(U.uvOffset, 0.0f, 0.0f);
        glUniform3fv(U.matColor, 1, glm::value_ptr(mat.color));
        glUniform1f(U.specStrength, mat.specStrength);
        glUniform1f(U.shininess, mat.shininess);
        glUniform3fv(U.emissiveColor, 1, glm::value_ptr(mat.emissive));
        glUniform1f(U.alpha, mat.alpha);
        glUniform1i(U.alphaTest, mat.alphaTest);
        glUniform1f(U.wetFactor, mat.wet);
        glUniform1i(U.objectMode, mat.mode);
        glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, mat.diffuse);
        glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D, mat.specular);
        glActiveTexture(GL_TEXTURE2); glBindTexture(GL_TEXTURE_2D, mat.emission);
    }
}

// draws one mesh with the given transform and material in the current pass
void drawMesh(gps::Mesh& mesh, const glm::mat4& model, const Material& mat) {
    setObjectUniforms(model, mat);
    glBindVertexArray(mesh.getBuffers().VAO);
    glDrawElements(GL_TRIANGLES, (GLsizei)mesh.indices.size(), GL_UNSIGNED_INT, 0);
    glBindVertexArray(0);
}

void drawMesh(int id, const glm::mat4& model, const Material& mat) { drawMesh(meshes[id], model, mat); }

glm::mat4 TRS(glm::vec3 t, float yawRad, glm::vec3 s) {
    glm::mat4 m = glm::translate(glm::mat4(1.0f), t);
    m = glm::rotate(m, yawRad, glm::vec3(0, 1, 0));
    return glm::scale(m, s);
}

//  scene generation
void loadTextures() {
    texWhite = gps::loadTexture("textures/white.png", false);
    texBlack = gps::loadTexture("textures/black.png", false);
    texAsphalt = gps::loadTexture("textures/asphalt_diff.png", true);
    texAsphaltSpec = gps::loadTexture("textures/asphalt_spec.png", false);
    texSidewalk = gps::loadTexture("textures/sidewalk_diff.png", true);
    texSidewalkSpec = gps::loadTexture("textures/sidewalk_spec.png", false);
    for (int i = 0; i < 3; i++) {
        std::string b = "textures/facade" + std::to_string(i);
        texFacade[i] = gps::loadTexture(b + "_diff.png", true);
        texFacadeEmit[i] = gps::loadTexture(b + "_emit.png", true);
        texFacadeSpec[i] = gps::loadTexture(b + "_spec.png", false);
    }
    texMetal = gps::loadTexture("textures/metal_diff.png", true);
    texMetalSpec = gps::loadTexture("textures/metal_spec.png", false);
    texCrate = gps::loadTexture("textures/crate_diff.png", true);
    texRoadLine = gps::loadTexture("textures/roadline_diff.png", true);
    for (int i = 0; i < 6; i++)
        texSign[i] = gps::loadTexture("textures/sign" + std::to_string(i) + "_emit.png", true, true);
    texCarbon = gps::loadTexture("textures/carbon_diff.png", true);
    texCarbonSpec = gps::loadTexture("textures/carbon_spec.png", false);
    texWristUI = gps::loadTexture("textures/wristui_emit.png", true, true);
}

const glm::vec3 SIGN_COLORS[6] = {
    {1.0f, 0.16f, 0.63f}, {0.0f, 0.94f, 1.0f}, {1.0f, 0.78f, 0.16f},
    {0.67f, 0.24f, 1.0f}, {0.24f, 1.0f, 0.47f}, {1.0f, 0.27f, 0.24f}};

void buildCity() {
    srand(1337); // deterministic city

    M_BOX = addMesh(gps::geo::box(glm::vec3(1.0f)));
    M_GROUND = addMesh(gps::geo::plane(260.0f, 260.0f, 6.0f));
    M_QUAD = addMesh(gps::geo::quad(1.0f, 1.0f));
    M_CYL = addMesh(gps::geo::cylinder(1.0f, 1.0f, 16));
    M_OCTA = addMesh(gps::geo::octahedron(0.35f));
    M_SPHERE = addMesh(gps::geo::sphere(1.0f, 8, 12));
    M_TORUS = addMesh(gps::geo::torus(1.0f, 0.025f, 64, 8));
    M_CONE = addMesh(gps::geo::cone(0.25f, 1.0f, 1.0f, 32));
    M_SPHERE_HI = addMesh(gps::geo::sphere(1.0f, 20, 28));
    M_SIDEWALK = addMesh(gps::geo::box(glm::vec3(BLOCK_SIZE, 0.2f, BLOCK_SIZE), true, 4.0f));

    //  ground (asphalt)
    Material asphalt = makeMat(texAsphalt, texAsphaltSpec, texBlack);
    asphalt.specStrength = 0.5f; asphalt.shininess = 24.0f; asphalt.wet = 1.0f;
    addEntity(M_GROUND, glm::mat4(1.0f), asphalt, false);

    // road markings
    Material line = makeMat(texRoadLine, texWhite, texBlack);
    line.alphaTest = true; line.wet = 1.0f; line.specStrength = 0.3f;
    for (int k = -3; k <= 2; k++) {
        float c = (k + 0.5f) * BLOCK_PITCH;
        line.uvScale = glm::vec2(1.0f, 220.0f / 4.0f);
        // along X
        glm::mat4 m = glm::translate(glm::mat4(1.0f), glm::vec3(0, 0.01f, c));
        m = glm::rotate(m, PI / 2, glm::vec3(0, 1, 0));
        m = glm::rotate(m, -PI / 2, glm::vec3(1, 0, 0));
        addEntity(M_QUAD, glm::scale(m, glm::vec3(0.25f, 220.0f, 1.0f)), line, false);
        // along Z
        m = glm::translate(glm::mat4(1.0f), glm::vec3(c, 0.012f, 0));
        m = glm::rotate(m, -PI / 2, glm::vec3(1, 0, 0));
        addEntity(M_QUAD, glm::scale(m, glm::vec3(0.25f, 220.0f, 1.0f)), line, false);
    }

    Material sidewalk = makeMat(texSidewalk, texSidewalkSpec, texBlack);
    sidewalk.wet = 0.8f; sidewalk.specStrength = 0.35f;

    for (int bx = -3; bx <= 3; bx++) {
        for (int bz = -3; bz <= 3; bz++) {
            glm::vec3 c(bx * BLOCK_PITCH, 0.0f, bz * BLOCK_PITCH);
            bool outer = (abs(bx) == 3 || abs(bz) == 3);

            // sidewalk slab - walkable, collides (the player steps on it)
            addEntity(M_SIDEWALK, glm::translate(glm::mat4(1.0f), c + glm::vec3(0, 0.1f, 0)), sidewalk, false);
            addCollider(c + glm::vec3(0, 0.1f, 0), glm::vec3(BLOCK_SIZE, 0.2f, BLOCK_SIZE));

            if (bx == 0 && bz == 0) continue; // the central plaza is built separately

            // building lots: one tower, two slabs or four small buildings
            std::vector<std::pair<glm::vec3, glm::vec2>> lots; // centre, footprint
            float r = frand();
            if (r < 0.3f) {
                lots.push_back({c, glm::vec2(16.0f, 16.0f)});
            } else if (r < 0.65f) {
                bool alongX = frand() < 0.5f;
                for (int s = -1; s <= 1; s += 2) {
                    glm::vec3 o = alongX ? glm::vec3(s * 4.75f, 0, 0) : glm::vec3(0, 0, s * 4.75f);
                    lots.push_back({c + o, alongX ? glm::vec2(7.5f, 17.0f) : glm::vec2(17.0f, 7.5f)});
                }
            } else {
                for (int sx = -1; sx <= 1; sx += 2)
                    for (int sz = -1; sz <= 1; sz += 2)
                        lots.push_back({c + glm::vec3(sx * 4.6f, 0, sz * 4.6f), glm::vec2(7.2f, 7.2f)});
            }

            std::vector<float> lotHeights;
            for (auto& lot : lots) {
                float h = outer ? frand(35.0f, 75.0f) : frand(12.0f, 42.0f);
                glm::vec3 size(lot.second.x, h, lot.second.y);
                glm::vec3 center = lot.first + glm::vec3(0, 0.2f + h / 2, 0);
                int f = rand() % 3;
                int mesh = addMesh(gps::geo::box(size, true, 10.0f, true));
                Material m = makeMat(texFacade[f], texFacadeSpec[f], texFacadeEmit[f]);
                m.emissive = glm::vec3(0.6f);
                m.specStrength = 0.9f; m.shininess = 96.0f; m.wet = 0.25f;
                addEntity(mesh, glm::translate(glm::mat4(1.0f), center), m, !outer);
                addCollider(center, size);
                lotHeights.push_back(h);

                if (!outer) {
                    float top = 0.2f + h;
                    if (frand() < 0.5f)
                        fans.push_back({lot.first + glm::vec3(frand(-2, 2), top, frand(-2, 2)), frand(1.0f, 1.6f), frand(0, 6)});
                    if (frand() < 0.45f)
                        antennas.push_back({lot.first + glm::vec3(frand(-2.5f, 2.5f), top + 5.0f, frand(-2.5f, 2.5f)), frand(0, 6)});
                    // roof edge (parapet) for detail
                    Material parapet = makeMat(texMetal, texMetalSpec, texBlack);
                    parapet.color = glm::vec3(0.35f);
                    addEntity(M_BOX, TRS(glm::vec3(center.x, top + 0.3f, center.z), 0.0f,
                                         glm::vec3(size.x + 0.3f, 0.6f, size.z + 0.3f)), parapet, false);
                    // neon decoration: vertical tube on a corner and/or a band under the roof
                    glm::vec3 neon = SIGN_COLORS[rand() % 6] * 3.2f;
                    if (frand() < 0.65f) {
                        float cx = (frand() < 0.5f ? -1.0f : 1.0f) * (size.x / 2 + 0.08f);
                        float cz = (frand() < 0.5f ? -1.0f : 1.0f) * (size.z / 2 + 0.08f);
                        addEntity(M_BOX, TRS(glm::vec3(lot.first.x + cx, 0.2f + h * 0.55f, lot.first.z + cz), 0.0f,
                                             glm::vec3(0.16f, h * 0.8f, 0.16f)), emissiveMat(neon), false);
                    }
                    if (frand() < 0.5f) {
                        addEntity(M_BOX, TRS(glm::vec3(center.x, top - 0.5f, center.z), 0.0f,
                                             glm::vec3(size.x + 0.12f, 0.15f, size.z + 0.12f)), emissiveMat(neon * 0.8f), false);
                    }
                }
            }

            // main boulevard (z = 15): big neon billboards on the facades facing the street
            if ((bz == 0 || bz == 1) && abs(bx) <= 2 && !(bx == 0 && bz == 0)) {
                float faceZ = (bz == 0) ? -1e9f : 1e9f;
                size_t best = 0;
                for (size_t i = 0; i < lots.size(); i++) {
                    float fz = lots[i].first.z + (bz == 0 ? lots[i].second.y / 2 : -lots[i].second.y / 2);
                    if ((bz == 0 && fz > faceZ) || (bz == 1 && fz < faceZ)) { faceZ = fz; best = i; }
                }
                glm::vec3 n(0, 0, bz == 0 ? 1.0f : -1.0f);
                float yaw = atan2f(n.x, n.z);
                float h = lotHeights[best];
                float w = glm::min(lots[best].second.x - 1.0f, 9.0f);
                int tex = (bx + 3 + bz * 2) % 6;
                Material ad = makeMat(texBlack, texBlack, texSign[tex]);
                ad.mode = 2; ad.emissive = glm::vec3(3.0f);
                glm::vec3 c(lots[best].first.x, glm::min(h - 2.0f, 9.0f + abs(bx) * 2.0f), faceZ + n.z * 0.08f);
                addEntity(M_QUAD, TRS(c, yaw, glm::vec3(w, w / 4.0f, 1.0f)), ad, false);
                Material plate = makeMat(texMetal, texMetalSpec, texBlack); plate.color = glm::vec3(0.1f);
                addEntity(M_BOX, TRS(c - n * 0.06f, yaw, glm::vec3(w + 0.3f, w / 4.0f + 0.3f, 0.08f)), plate, false);
                // vertical banner (sideways text) at street level
                Material ad2 = ad;
                glm::vec3 c2(lots[best].first.x + (lots[best].second.x / 2 - 0.8f) * (bx % 2 ? 1.0f : -1.0f), 4.5f, faceZ + n.z * 0.75f);
                glm::mat4 m = glm::translate(glm::mat4(1.0f), c2);
                m = glm::rotate(m, yaw + PI / 2, glm::vec3(0, 1, 0));   // perpendicular to the facade
                m = glm::rotate(m, PI / 2, glm::vec3(0, 0, 1));          // text runs vertically
                ad2.emission = texSign[(tex + 3) % 6];
                addEntity(M_QUAD, glm::scale(m, glm::vec3(5.0f, 1.25f, 1.0f)), ad2, false);
                glm::mat4 back = glm::rotate(m, PI, glm::vec3(0, 1, 0));
                addEntity(M_QUAD, glm::scale(back, glm::vec3(5.0f, 1.25f, 1.0f)), ad2, false);
            }

            // neon sign on the building closest to the plaza for the blocks around it
            bool nearPlaza = abs(bx) <= 1 && abs(bz) <= 1 && signs.size() < 6 && !(bx == 1 && bz == -1) && !(bx == -1 && bz == 1);
            if (nearPlaza) {
                // closest lot to the plaza
                size_t best = 0; float bestD = 1e9f;
                for (size_t i = 0; i < lots.size(); i++) {
                    float d = glm::length(lots[i].first);
                    if (d < bestD) { bestD = d; best = i; }
                }
                glm::vec3 lc = lots[best].first;
                glm::vec2 fp = lots[best].second;
                glm::vec3 n = (fabsf(lc.x) > fabsf(lc.z)) ? glm::vec3(lc.x > 0 ? -1.0f : 1.0f, 0, 0)
                                                         : glm::vec3(0, 0, lc.z > 0 ? -1.0f : 1.0f);
                float half = (n.x != 0.0f) ? fp.x / 2 : fp.y / 2;
                glm::vec3 face = lc + n * half;
                Sign s;
                s.normal = n;
                s.yaw = atan2f(n.x, n.z);
                s.hanging = (signs.size() % 2 == 1);
                s.tex = (int)signs.size();
                s.color = SIGN_COLORS[s.tex];
                s.phase = frand(0, 10);
                s.broken = (s.tex == 3);
                s.pos = s.hanging ? face + n * 1.9f + glm::vec3(0, 7.2f, 0)
                                  : face + n * 0.07f + glm::vec3(0, 7.0f, 0);
                signs.push_back(s);
            }
        }
    }

    // main boulevard: neon arches + glowing curbs
    {
        Material steel = makeMat(texMetal, texMetalSpec, texBlack);
        steel.color = glm::vec3(0.15f); steel.specStrength = 1.0f; steel.shininess = 96.0f; steel.wet = 0.6f;
        for (int i = -2; i <= 2; i++) {
            float x = i * BLOCK_PITCH;
            glm::vec3 col = SIGN_COLORS[(i + 2) % 2 == 0 ? 0 : 1];
            arches.push_back({x, col});
            for (int s2 = -1; s2 <= 1; s2 += 2) {
                glm::vec3 post(x, 0.2f + 3.75f, MAIN_STREET_Z + s2 * 5.6f);
                addEntity(M_BOX, TRS(post, 0, glm::vec3(0.35f, 7.5f, 0.35f)), steel);
                addCollider(post, glm::vec3(0.35f, 7.5f, 0.35f));
                addEntity(M_BOX, TRS(post - glm::vec3(0, 0, s2 * 0.2f), 0, glm::vec3(0.08f, 7.0f, 0.08f)), emissiveMat(col * 3.0f), false);
            }
            addEntity(M_BOX, TRS(glm::vec3(x, 7.95f, MAIN_STREET_Z), 0, glm::vec3(0.45f, 0.45f, 11.6f)), steel);
            addEntity(M_BOX, TRS(glm::vec3(x, 7.66f, MAIN_STREET_Z), 0, glm::vec3(0.1f, 0.1f, 11.2f)), emissiveMat(col * 3.5f), false);
            // hanging holographic panel in the middle of the arch
            Material holo = makeMat(texBlack, texBlack, texSign[(i + 2 + 1) % 6]);
            holo.mode = 2; holo.emissive = glm::vec3(2.2f);
            for (int side = 0; side < 2; side++)
                addEntity(M_QUAD, TRS(glm::vec3(x + (side ? -0.03f : 0.03f), 6.7f, MAIN_STREET_Z), side ? -PI / 2 : PI / 2, glm::vec3(4.0f, 1.0f, 1.0f)), holo, false);
        }
        // glowing curb strips along both sidewalks of the boulevard
        for (int bx = -3; bx <= 3; bx++) {
            addEntity(M_BOX, TRS(glm::vec3(bx * BLOCK_PITCH, 0.21f, 10.03f), 0, glm::vec3(BLOCK_SIZE, 0.04f, 0.08f)), emissiveMat(glm::vec3(0.0f, 2.2f, 2.8f)), false);
            addEntity(M_BOX, TRS(glm::vec3(bx * BLOCK_PITCH, 0.21f, 19.97f), 0, glm::vec3(BLOCK_SIZE, 0.04f, 0.08f)), emissiveMat(glm::vec3(2.8f, 0.2f, 1.6f)), false);
        }
    }

    //  central plaza
    Material metal = makeMat(texMetal, texMetalSpec, texBlack);
    metal.specStrength = 0.8f; metal.shininess = 64.0f; metal.wet = 0.5f;

    // pedestal of the hologram + glowing ring
    addEntity(M_CYL, TRS(glm::vec3(0, 0.2f, 0), 0, glm::vec3(1.6f, 1.0f, 1.6f)), metal);
    addEntity(M_CYL, TRS(glm::vec3(0, 1.2f, 0), 0, glm::vec3(1.65f, 0.08f, 1.65f)), emissiveMat(glm::vec3(0.0f, 0.6f, 0.8f)), false);
    addCollider(glm::vec3(0, 0.7f, 0), glm::vec3(2.6f, 1.0f, 2.6f));

    // crates (with collision, the player can jump on them)
    Material crate = makeMat(texCrate, texWhite, texBlack);
    crate.specStrength = 0.15f; crate.wet = 0.4f;
    glm::vec3 cratePos[] = {{5.0f, 0, -3.0f}, {5.0f, 1.2f, -3.0f}, {6.3f, 0, -3.2f}, {-6.0f, 0, 4.0f},
                            {-5.5f, 0, -6.0f}, {-6.8f, 0, -5.8f}, {-6.1f, 1.2f, -5.9f}};
    for (auto& p : cratePos) {
        glm::vec3 c = p + glm::vec3(0, 0.2f + 0.6f, 0);
        addEntity(M_BOX, TRS(c, 0, glm::vec3(1.2f)), crate);
        addCollider(c, glm::vec3(1.2f));
    }

    // benches
    for (int i = 0; i < 4; i++) {
        float a = i * PI / 2 + PI / 4;
        glm::vec3 p(cosf(a) * 4.5f, 0.2f, sinf(a) * 4.5f);
        addEntity(M_BOX, TRS(p + glm::vec3(0, 0.45f, 0), -a, glm::vec3(0.6f, 0.1f, 2.0f)), metal);
        addEntity(M_BOX, TRS(p + glm::vec3(0, 0.22f, 0), -a, glm::vec3(0.4f, 0.45f, 0.2f)), metal);
        addCollider(p + glm::vec3(0, 0.25f, 0), glm::vec3(1.2f, 0.5f, 1.2f));
    }

    // street lamps at the corners of the plaza
    Material pole = metal; pole.color = glm::vec3(0.25f);
    for (int sx = -1; sx <= 1; sx += 2) {
        for (int sz = -1; sz <= 1; sz += 2) {
            glm::vec3 base(sx * 8.0f, 0.2f, sz * 8.0f);
            glm::vec3 toCenter = glm::normalize(-glm::vec3(base.x, 0, base.z));
            glm::vec3 head = base + glm::vec3(0, 6.0f, 0) + toCenter * 1.3f;
            lamps.push_back({base, head, glm::normalize(toCenter * 0.35f + glm::vec3(0, -1, 0))});
            addEntity(M_CYL, TRS(base, 0, glm::vec3(0.12f, 6.1f, 0.12f)), pole);
            float yaw = atan2f(toCenter.x, toCenter.z);
            addEntity(M_BOX, TRS(base + glm::vec3(0, 6.05f, 0) + toCenter * 0.7f, yaw, glm::vec3(0.1f, 0.1f, 1.5f)), pole);
            addEntity(M_BOX, TRS(head + glm::vec3(0, 0.05f, 0), yaw, glm::vec3(0.5f, 0.15f, 0.7f)), pole);
            addCollider(base + glm::vec3(0, 3, 0), glm::vec3(0.3f, 6.0f, 0.3f));
        }
    }

    //  flying cars
    struct CarDef { int path; float lane, h, speed; glm::vec3 paint, thr; bool light; };
    CarDef defs[] = {
        {0, 15.0f, 9.0f, 14.0f, {0.6f, 0.05f, 0.1f}, {1.0f, 0.3f, 0.1f}, true},
        {0, -15.0f, 12.0f, -11.0f, {0.1f, 0.12f, 0.15f}, {0.1f, 0.8f, 1.0f}, false},
        {1, 15.0f, 10.5f, -13.0f, {0.8f, 0.7f, 0.1f}, {1.0f, 0.5f, 0.0f}, false},
        {1, -15.0f, 8.5f, 12.0f, {0.05f, 0.25f, 0.6f}, {0.2f, 0.6f, 1.0f}, true},
        {2, 38.0f, 22.0f, 0.22f, {0.4f, 0.4f, 0.45f}, {1.0f, 0.2f, 0.8f}, false},
        {2, 55.0f, 30.0f, -0.16f, {0.9f, 0.9f, 0.9f}, {0.3f, 1.0f, 0.6f}, false},
        {0, 45.0f, 16.0f, 16.0f, {0.3f, 0.0f, 0.4f}, {1.0f, 0.1f, 0.5f}, false},
        {1, -45.0f, 18.0f, -15.0f, {0.1f, 0.4f, 0.3f}, {0.2f, 1.0f, 0.8f}, false},
    };
    for (auto& d : defs) {
        Car c;
        c.path = d.path; c.lane = d.lane; c.height = d.h; c.speed = d.speed; c.phase = frand(0, 200);
        c.paint = d.paint; c.thruster = d.thr; c.carriesLight = d.light;
        c.pos = glm::vec3(0); c.dir = glm::vec3(0, 0, 1); c.bank = 0.0f;
        cars.push_back(c);
    }

    // debris blown by the wind
    for (int i = 0; i < 45; i++)
        debris.push_back({
        glm::vec3(frand(-25, 25), 
            0.25f, frand(-25, 25)), 
            glm::vec3(frand(0, 6), 
                frand(0, 6), 
                frand(0, 6)), 
                frand(0.6f, 1.3f)
         });
}

void resetPlayer() {
    // start on the sidewalk of the main boulevard, looking down the street
    playerFeet = glm::vec3(-44.0f, 0.0f, 12.5f);
    playerVY = 0.0f;
    flyMode = false;
    myCamera.lookAt(playerFeet + glm::vec3(0, EYE_HEIGHT, 0), glm::vec3(10.0f, 3.5f, 15.5f));
}


//  shadow map
void initShadowMap() {
    glGenFramebuffers(1, &shadowFBO);
    glGenTextures(1, &shadowTex);
    glBindTexture(GL_TEXTURE_2D, shadowTex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24, SHADOW_SIZE, SHADOW_SIZE, 0, GL_DEPTH_COMPONENT, GL_FLOAT, NULL);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_BORDER);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_BORDER);
    float border[] = {1.0f, 1.0f, 1.0f, 1.0f};
    glTexParameterfv(GL_TEXTURE_2D, GL_TEXTURE_BORDER_COLOR, border);

    glBindFramebuffer(GL_FRAMEBUFFER, shadowFBO);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, shadowTex, 0);
    glDrawBuffer(GL_NONE);
    glReadBuffer(GL_NONE);
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
        std::cerr << "Shadow framebuffer is not complete!" << std::endl;
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

glm::vec3 moonDir() { return glm::normalize(glm::vec3(-0.45f, 0.75f, -0.5f)); }

glm::mat4 computeLightSpaceMatrix() {
    glm::vec3 dir = moonDir();
    glm::mat4 lightView = glm::lookAt(dir * 120.0f, glm::vec3(0.0f), glm::vec3(0, 1, 0));
    glm::mat4 lightProj = glm::ortho(-95.0f, 95.0f, -95.0f, 95.0f, 1.0f, 260.0f);
    return lightProj * lightView;
}

// =====================================================================================
//  input
// =====================================================================================
void printHelp() {
    std::cout <<
        "\nControls\n"
        " W A S D        move            Mouse      look around\n"
        " SHIFT          run             SPACE      jump / fly up\n"
        " CTRL           fly down        TAB        walk <-> fly mode\n"
        " P              cinematic camera tour (animation)\n"
        " R rain   F fog   V wind   O shadows\n"
        " M moon (directional light)   N neon (point lights)\n"
        " J street lamps (spot lights) L flashlight (spot light)\n"
        " 1 solid  2 wireframe  3 points   4 flat / smooth shading\n"
        " Arrows / PgUp / PgDn  move the hologram   Q/E rotate   Z/X scale\n"
        " H hologram <-> solid statue (koi sculpture)\n"
        " B bloom (neon glow)   Y cinematic filter   U hands   G wrist computer\n"
        " Mouse wheel  zoom (FOV)\n"
        " ENTER reset position C  free / capture mouse   F12 screenshot\n"
        " BACKSPACE pause animations   ESC quit\n"
        "======================================================\n" << std::endl;
}

void saveScreenshot(const std::string& file);

void toggleCursor() {
    cursorCaptured = !cursorCaptured;
    glfwSetInputMode(myWindow.getWindow(), GLFW_CURSOR, cursorCaptured ? GLFW_CURSOR_DISABLED : GLFW_CURSOR_NORMAL);
    firstMouse = true;
}

void handleToggleKey(int key) {
    switch (key) {
        case GLFW_KEY_R: rainOn = !rainOn; break;
        case GLFW_KEY_F: fogOn = !fogOn; break;
        case GLFW_KEY_V: windOn = !windOn; break;
        case GLFW_KEY_O: shadowsOn = !shadowsOn; break;
        case GLFW_KEY_M: moonOn = !moonOn; break;
        case GLFW_KEY_N: neonOn = !neonOn; break;
        case GLFW_KEY_J: lampsOn = !lampsOn; break;
        case GLFW_KEY_L: flashlightOn = !flashlightOn; break;
        case GLFW_KEY_H: hologramMode = !hologramMode; break;
        case GLFW_KEY_B: bloomOn = !bloomOn; break;
        case GLFW_KEY_Y: filmOn = !filmOn; break;
        case GLFW_KEY_U: handsOn = !handsOn; break;
        case GLFW_KEY_G: wristScanOn = !wristScanOn; break;
        case GLFW_KEY_1: viewMode = VIEW_SOLID; break;
        case GLFW_KEY_2: viewMode = VIEW_WIREFRAME; break;
        case GLFW_KEY_3: viewMode = VIEW_POINTS; break;
        case GLFW_KEY_4: flatShading = !flatShading; break;
        case GLFW_KEY_TAB:
            flyMode = !flyMode;
            playerVY = 0.0f;
            break;
        case GLFW_KEY_P:
            tourOn = !tourOn;
            if (tourOn) { tourTime = 0.0f; savedCamPos = myCamera.getPosition(); }
            else myCamera.lookAt(savedCamPos, savedCamPos + myCamera.getFront());
            break;
        case GLFW_KEY_C: toggleCursor(); break;
        case GLFW_KEY_BACKSPACE: paused = !paused; break;
        case GLFW_KEY_ENTER: resetPlayer(); break;
        case GLFW_KEY_LEFT_BRACKET: fogDensity = glm::max(0.004f, fogDensity - 0.003f); break;
        case GLFW_KEY_RIGHT_BRACKET: fogDensity = glm::min(0.08f, fogDensity + 0.003f); break;
        case GLFW_KEY_F1: printHelp(); break;
        case GLFW_KEY_F12: {
            static int n = 0;
            saveScreenshot("screenshot_" + std::to_string(n++) + ".bmp");
            break;
        }
        default: break;
    }
}

void framebufferResizeCallback(GLFWwindow* window, int width, int height) {
    if (width <= 0 || height <= 0) return; // minimized
    WindowDimensions d = {width, height};
    myWindow.setWindowDimensions(d);
    glViewport(0, 0, width, height);
}

void keyboardCallback(GLFWwindow* window, int key, int scancode, int action, int mode) {
    if (key == GLFW_KEY_ESCAPE && action == GLFW_PRESS) {
        glfwSetWindowShouldClose(window, GL_TRUE);
    }
    if (action == GLFW_PRESS) handleToggleKey(key);

    if (key >= 0 && key < 1024) {
        if (action == GLFW_PRESS) {
            pressedKeys[key] = true;
        } else if (action == GLFW_RELEASE) {
            pressedKeys[key] = false;
        }
    }
}

void mouseCallback(GLFWwindow* window, double xpos, double ypos) {
    if (firstMouse) { lastX = xpos; lastY = ypos; firstMouse = false; return; }
    float dx = (float)(xpos - lastX);
    float dy = (float)(lastY - ypos);
    lastX = xpos; lastY = ypos;
    if (!cursorCaptured || tourOn) return;
    const float sensitivity = 0.1f;
    myCamera.rotate(dy * sensitivity, dx * sensitivity);
    // the hands lag a little behind fast mouse movements (weapon sway in games)
    handSway = glm::clamp(handSway + glm::vec2(dx, dy) * 0.00035f, glm::vec2(-0.04f), glm::vec2(0.04f));
}

void scrollCallback(GLFWwindow* window, double xoffset, double yoffset) {
    fov = glm::clamp(fov - (float)yoffset * 2.0f, 25.0f, 80.0f);
}

//  collision detection (axis separated AABB vs AABB with automatic step-up)

static bool overlaps(const glm::vec3& feet, const AABB& b) {
    const float e = 0.001f;
    return feet.x + PLAYER_RADIUS > b.min.x + e && feet.x - PLAYER_RADIUS < b.max.x - e &&
           feet.z + PLAYER_RADIUS > b.min.z + e && feet.z - PLAYER_RADIUS < b.max.z - e &&
           feet.y + PLAYER_HEIGHT > b.min.y + e && feet.y < b.max.y - e;
}

void moveHorizontal(int axis, float delta) {
    if (delta == 0.0f) return;
    playerFeet[axis] += delta;
    for (const AABB& b : colliders) {
        if (!overlaps(playerFeet, b)) continue;
        // small obstacle -> climb on it (sidewalk, low steps)
        if (!flyMode && onGround && b.max.y - playerFeet.y <= STEP_HEIGHT) {
            playerFeet.y = b.max.y;
            continue;
        }
        // otherwise push the player back to the face of the box
        if (delta > 0) playerFeet[axis] = b.min[axis] - PLAYER_RADIUS;
        else           playerFeet[axis] = b.max[axis] + PLAYER_RADIUS;
    }
    playerFeet.x = glm::clamp(playerFeet.x, -WORLD_LIMIT, WORLD_LIMIT);
    playerFeet.z = glm::clamp(playerFeet.z, -WORLD_LIMIT, WORLD_LIMIT);
}

void moveVertical(float delta) {
    playerFeet.y += delta;
    onGround = false;
    if (playerFeet.y <= 0.0f) { playerFeet.y = 0.0f; playerVY = 0.0f; onGround = true; }
    for (const AABB& b : colliders) {
        if (!overlaps(playerFeet, b)) continue;
        if (delta <= 0.0f) { playerFeet.y = b.max.y; onGround = true; }
        else               { playerFeet.y = b.min.y - PLAYER_HEIGHT; }
        playerVY = 0.0f;
    }
    if (flyMode) playerFeet.y = glm::min(playerFeet.y, 120.0f);
}

// a support check so that walking off a crate makes the player fall
bool hasSupport() {
    if (playerFeet.y <= 0.001f) return true;
    glm::vec3 probe = playerFeet - glm::vec3(0, 0.05f, 0);
    for (const AABB& b : colliders) if (overlaps(probe, b)) return true;
    return false;
}

//  per frame updates

glm::vec3 catmullRom(const glm::vec3& p0, const glm::vec3& p1, const glm::vec3& p2, const glm::vec3& p3, float t) {
    float t2 = t * t, t3 = t2 * t;
    return 0.5f * ((2.0f * p1) + (-p0 + p2) * t + (2.0f * p0 - 5.0f * p1 + 4.0f * p2 - p3) * t2 +
                   (-p0 + 3.0f * p1 - 3.0f * p2 + p3) * t3);
}

// control points of the cinematic tour: camera position + look-at target
const glm::vec3 TOUR_POS[] = {
    {-65, 3, 13}, {-35, 2.5f, 12.5f}, {-5, 4, 12}, {10, 9, 15}, {14, 4, 6},
    {6, 3, -8}, {-8, 6, -6}, {-45, 30, -45}, {-45, 12, 5}, {-70, 5, 13}};
const glm::vec3 TOUR_TARGET[] = {
    {0, 3, 15}, {0, 3, 16}, {20, 4, 17}, {0, 4, 0}, {0, 3, 0},
    {0, 3, 0}, {10, 3, 10}, {0, 0, 10}, {-20, 3, 15}, {-30, 3, 15}};
const int TOUR_N = 10;
const float TOUR_SEGMENT_TIME = 4.5f;

void updateTour(float dt) {
    tourTime += dt;
    float u = tourTime / TOUR_SEGMENT_TIME;
    int i = (int)floorf(u);
    float t = u - i;
    auto P = [&](const glm::vec3* a, int k) { return a[((k % TOUR_N) + TOUR_N) % TOUR_N]; };
    // Catmull-Rom spline through the control points (the tour loops)
    glm::vec3 pos = catmullRom(P(TOUR_POS, i - 1), P(TOUR_POS, i), P(TOUR_POS, i + 1), P(TOUR_POS, i + 2), t);
    glm::vec3 tgt = catmullRom(P(TOUR_TARGET, i - 1), P(TOUR_TARGET, i), P(TOUR_TARGET, i + 1), P(TOUR_TARGET, i + 2), t);
    myCamera.lookAt(pos, tgt);
}

void processMovement(float dt) {
    if (tourOn) { updateTour(dt); return; }
    //hologrm
    float ts = 3.0f * dt;
    if (pressedKeys[GLFW_KEY_UP])        holoPos.z -= ts;
    if (pressedKeys[GLFW_KEY_DOWN])      holoPos.z += ts;
    if (pressedKeys[GLFW_KEY_LEFT])      holoPos.x -= ts;
    if (pressedKeys[GLFW_KEY_RIGHT])     holoPos.x += ts;
    if (pressedKeys[GLFW_KEY_PAGE_UP])   holoPos.y += ts;
    if (pressedKeys[GLFW_KEY_PAGE_DOWN]) holoPos.y = glm::max(1.6f, holoPos.y - ts);
    if (pressedKeys[GLFW_KEY_Q])         holoAngle -= 90.0f * dt;
    if (pressedKeys[GLFW_KEY_E])         holoAngle += 90.0f * dt;
    if (pressedKeys[GLFW_KEY_Z])         holoScale = glm::max(0.3f, holoScale - 1.0f * dt);
    if (pressedKeys[GLFW_KEY_X])         holoScale = glm::min(5.0f, holoScale + 1.0f * dt);

    //  player movement
    float speed = (pressedKeys[GLFW_KEY_LEFT_SHIFT] ? 9.0f : 4.5f) * (flyMode ? 2.0f : 1.0f);
    glm::vec3 front = myCamera.getFront();
    glm::vec3 right = myCamera.getRight();
    if (!flyMode) {
        front.y = 0; front = glm::length(front) > 0.001f ? glm::normalize(front) : glm::vec3(0, 0, -1);
        right.y = 0; right = glm::length(right) > 0.001f ? glm::normalize(right) : glm::vec3(1, 0, 0);
    }
    glm::vec3 move(0.0f);
    if (pressedKeys[GLFW_KEY_W]) move += front;
    if (pressedKeys[GLFW_KEY_S]) move -= front;
    if (pressedKeys[GLFW_KEY_D]) move += right;
    if (pressedKeys[GLFW_KEY_A]) move -= right;
    if (glm::length(move) > 0.001f) move = glm::normalize(move) * speed * dt;

    if (flyMode) {
        if (pressedKeys[GLFW_KEY_SPACE]) move.y += speed * dt;
        if (pressedKeys[GLFW_KEY_LEFT_CONTROL]) move.y -= speed * dt;
        moveHorizontal(0, move.x);
        moveHorizontal(2, move.z);
        moveVertical(move.y);
    } else {
        glm::vec3 before = playerFeet;
        bool wasOnGround = onGround;
        moveHorizontal(0, move.x);
        moveHorizontal(2, move.z);
        if (onGround && !hasSupport()) onGround = false;
        if (onGround && pressedKeys[GLFW_KEY_SPACE]) { playerVY = 7.5f; onGround = false; }
        if (!onGround) {
            playerVY -= 18.0f * dt;
            airVY = playerVY;
            moveVertical(playerVY * dt);
        }
        if (!wasOnGround && onGround) landKick = glm::clamp(-airVY / 12.0f, 0.0f, 1.0f); // just landed
        glm::vec2 d(playerFeet.x - before.x, playerFeet.z - before.z);
        playerSpeed = dt > 0.0f ? glm::length(d) / dt : 0.0f;
    }
    myCamera.setPosition(playerFeet + glm::vec3(0, EYE_HEIGHT, 0));
}

glm::vec3 carPosition(const Car& c, float t) {
    float wrap = 230.0f;
    if (c.path == 0) {
        float x = fmodf(c.phase + c.speed * t, wrap); if (x < 0) x += wrap;
        return glm::vec3(x - wrap / 2, c.height, c.lane + (c.speed > 0 ? 2.0f : -2.0f));
    }
    if (c.path == 1) {
        float z = fmodf(c.phase + c.speed * t, wrap); if (z < 0) z += wrap;
        return glm::vec3(c.lane + (c.speed > 0 ? 2.0f : -2.0f), c.height, z - wrap / 2);
    }
    float a = c.phase + c.speed * t;
    return glm::vec3(cosf(a) * c.lane, c.height + 3.0f * sinf(a * 2.0f), sinf(a) * c.lane);
}

//  first person hands - animation state (the drawing is in drawHands())

void updateHands(float dt) {
    float speed = forcedHandSpeed >= 0.0f ? forcedHandSpeed
                : ((flyMode || tourOn || !onGround) ? 0.0f : playerSpeed);
    float walkT = glm::clamp(speed / 4.0f, 0.0f, 1.0f);           // 4.5 m/s = walking
    float runT = glm::clamp((speed - 5.0f) / 3.5f, 0.0f, 1.0f);   // 9 m/s = running (SHIFT)
    // exponential smoothing so the animation never jumps
    moveBlend += (walkT - moveBlend) * glm::min(1.0f, dt * 6.0f);
    runBlend += (runT - runBlend) * glm::min(1.0f, dt * 4.0f);
    // the walking cycle advances faster when running (one cycle = two steps)
    stepPhase += dt * (6.3f + 3.2f * runBlend) * glm::step(0.05f, moveBlend);
    wristRaise += ((wristScanOn ? 1.0f : 0.0f) - wristRaise) * glm::min(1.0f, dt * 5.0f);
    handSway -= handSway * glm::min(1.0f, dt * 7.0f);             // sway returns to the centre
    landKick = glm::max(0.0f, landKick - dt * 2.5f);
}

void updateWorld(float dt) {
    // weather (smooth transitions)
    rainIntensity += ((rainOn ? 1.0f : 0.0f) - rainIntensity) * glm::min(1.0f, dt * 1.2f);
    float wetTarget = rainOn ? 1.0f : 0.0f;
    wetness += (wetTarget - wetness) * glm::min(1.0f, dt * (rainOn ? 0.4f : 0.08f));

    float gust = 5.0f + 3.0f * sinf(simTime * 0.7f) + 1.5f * sinf(simTime * 2.3f + 1.0f);
    windStrength += ((windOn ? gust : 0.0f) - windStrength) * glm::min(1.0f, dt * 1.5f);
    float windAngle = 0.6f + 0.5f * sinf(simTime * 0.05f);
    windVec = glm::vec3(cosf(windAngle), 0.0f, sinf(windAngle)) * windStrength;

    rain.update(dt, myCamera.getPosition(), windVec * 0.8f, rainIntensity);
    updateHands(dt);

    if (paused) return;

    // hologram glitch: a short burst every few seconds
    float g = fmodf(simTime, 4.3f);
    holoGlitch = (g < 0.18f || (g > 2.1f && g < 2.16f)) ? 1.0f : 0.0f;

    // flying cars
    for (auto& c : cars) {
        glm::vec3 p0 = carPosition(c, simTime);
        glm::vec3 p1 = carPosition(c, simTime + 0.05f);
        glm::vec3 d = p1 - p0;
        if (glm::length(d) > 0.0001f && glm::length(d) < 5.0f) c.dir = glm::normalize(d);
        c.pos = p0 + glm::vec3(0, 0.25f * sinf(simTime * 1.7f + c.phase), 0);
        float targetBank = (c.path == 2) ? (c.speed > 0 ? -0.35f : 0.35f) : 0.05f * sinf(simTime + c.phase);
        targetBank += 0.02f * windStrength * sinf(simTime * 3.0f + c.phase); // wind buffeting
        c.bank += (targetBank - c.bank) * glm::min(1.0f, dt * 2.0f);
    }

    //  car driving on the main boulevard
    {
        float wrap = 200.0f;
        float x = fmodf(simTime * carGroundSpeed + 40.0f, wrap);
        if (x < 0) x += wrap;
        float bump = 0.02f * sinf(simTime * 9.0f);                  // small suspension movement
        carGroundPos = glm::vec3(x - wrap / 2, 0.0f + bump, MAIN_STREET_Z + 2.5f);
        carWheelAngle += carGroundSpeed * dt / 0.38f;               // wheel radius 0.38 m
        // the car pushes the player out of its way (dynamic collision)
        glm::vec3 half(2.3f, 0.0f, 1.1f);
        if (fabsf(playerFeet.x - carGroundPos.x) < half.x + PLAYER_RADIUS &&
            fabsf(playerFeet.z - carGroundPos.z) < half.z + PLAYER_RADIUS && playerFeet.y < 1.5f) {
            playerFeet.z = carGroundPos.z + (playerFeet.z < carGroundPos.z ? -1.0f : 1.0f) * (half.z + PLAYER_RADIUS + 0.01f);
            if (!tourOn) myCamera.setPosition(playerFeet + glm::vec3(0, EYE_HEIGHT, 0));
        }
    }

    // rooftop fans spin with the wind
    for (auto& f : fans) f.angle += dt * (0.4f + windStrength * 0.9f);

    //  debris blown by the wind
    glm::vec3 cam = myCamera.getPosition();
    for (auto& d : debris) {
        if (windStrength > 1.0f) {
            d.pos += windVec * d.speed * dt;
            float lift = 0.6f + 0.5f * sinf(simTime * 2.0f * d.speed + d.rot.x * 3.0f);
            d.pos.y += (lift * windStrength * 0.12f - 0.4f) * dt;
            d.pos.y = glm::clamp(d.pos.y, 0.25f, 4.0f);
            d.rot += glm::vec3(2.1f, 3.3f, 1.7f) * dt * d.speed * windStrength * 0.3f;
        } else {
            d.pos.y = glm::max(0.25f, d.pos.y - dt * 1.5f); // papers fall to the ground
        }
        // keep the papers around the player
        if (d.pos.x > cam.x + 25) d.pos.x -= 50;
        if (d.pos.x < cam.x - 25) d.pos.x += 50;
        if (d.pos.z > cam.z + 25) d.pos.z -= 50;
        if (d.pos.z < cam.z - 25) d.pos.z += 50;
    }

}

float signFlicker(const Sign& s) {
    if (!s.broken) return 1.0f;
    return (sinf(simTime * 23.0f + s.phase) > 0.6f || fmodf(simTime, 3.7f) < 0.25f) ? 0.15f : 1.0f;
}

void buildLightLists() {
    pointPos.clear(); pointCol.clear(); pointRad.clear();
    spots.clear();

    // neon signs -> coloured point lights
    if (neonOn) {
        for (auto& s : signs) {
            glm::vec3 p = s.hanging ? s.pos - glm::vec3(0, 0.7f, 0) : s.pos + s.normal * 1.5f;
            pointPos.push_back(p); pointCol.push_back(s.color * 2.2f * signFlicker(s)); pointRad.push_back(18.0f);
        }
    }
    // hologram light
    if (neonOn && hologramMode) {
        pointPos.push_back(holoPos); pointCol.push_back(glm::vec3(0.9f, 0.7f, 1.6f) * (1.0f - 0.5f * holoGlitch)); pointRad.push_back(12.0f);
    } else if (!hologramMode) {   // solid statue: a white display light above it
        pointPos.push_back(holoPos + glm::vec3(1.5f, 2.5f, 1.5f)); pointCol.push_back(glm::vec3(2.2f, 2.0f, 1.8f)); pointRad.push_back(10.0f);
    }
    // two cars carry a light that moves with them
    for (auto& c : cars) {
        if (!c.carriesLight || pointPos.size() >= MAX_POINT_LIGHTS) continue;
        pointPos.push_back(c.pos - glm::vec3(0, 0.6f, 0)); pointCol.push_back(c.thruster * 3.0f); pointRad.push_back(16.0f);
    }

    // street lamps
    if (lampsOn) {
        for (auto& l : lamps)
            spots.push_back({l.head, l.dir, glm::vec3(1.0f, 0.95f, 0.85f) * 4.5f,
                             cosf(glm::radians(28.0f)), cosf(glm::radians(42.0f)), 16.0f});
    }
    // neon arches over the main boulevard
    if (neonOn) {
        for (auto& a : arches) {
            if (pointPos.size() >= MAX_POINT_LIGHTS) break;
            float pulse = 0.85f + 0.15f * sinf(simTime * 2.0f + a.x * 0.1f);
            pointPos.push_back(glm::vec3(a.x, 6.6f, MAIN_STREET_Z)); pointCol.push_back(a.color * 2.0f * pulse); pointRad.push_back(15.0f);
        }
    }
    // the car on the boulevard: red tail light (point) + head lights (spot)
    if (pointPos.size() < MAX_POINT_LIGHTS) {
        pointPos.push_back(carGroundPos + glm::vec3(-2.8f, 0.7f, 0.0f)); pointCol.push_back(glm::vec3(2.5f, 0.08f, 0.12f)); pointRad.push_back(8.0f);
    }
    spots.push_back({carGroundPos + glm::vec3(2.4f, 0.8f, 0.0f), glm::normalize(glm::vec3(1.0f, -0.13f, 0.0f)),
                     glm::vec3(6.0f, 6.6f, 7.5f), cosf(glm::radians(16.0f)), cosf(glm::radians(28.0f)), 38.0f});
    // player flashlight
    if (flashlightOn) {
        glm::vec3 p = myCamera.getPosition() - glm::vec3(0, 0.25f, 0) + myCamera.getRight() * 0.2f;
        spots.push_back({p, myCamera.getFront(), glm::vec3(1.0f, 0.92f, 0.75f) * 7.0f,
                         cosf(glm::radians(13.0f)), cosf(glm::radians(22.0f)), 30.0f});
    }
}

//  rendering
glm::vec3 currentFogColor() {
    return glm::mix(glm::vec3(0.008f, 0.005f, 0.016f), glm::vec3(0.014f, 0.011f, 0.022f), rainIntensity);
}

void setFrameUniforms() {
    sceneShader.useShaderProgram();
    GLuint p = sceneShader.shaderProgram;
    glm::vec3 camPos = myCamera.getPosition();
    glUniformMatrix4fv(glGetUniformLocation(p, "view"), 1, GL_FALSE, glm::value_ptr(view));
    glUniformMatrix4fv(glGetUniformLocation(p, "projection"), 1, GL_FALSE, glm::value_ptr(projection));
    glUniformMatrix4fv(glGetUniformLocation(p, "lightSpaceMatrix"), 1, GL_FALSE, glm::value_ptr(lightSpaceMatrix));
    glUniform3fv(glGetUniformLocation(p, "cameraPos"), 1, glm::value_ptr(camPos));
    glUniform1f(glGetUniformLocation(p, "time"), simTime);
    glUniform1f(glGetUniformLocation(p, "wetness"), wetness);
    glUniform1i(glGetUniformLocation(p, "flatShading"), flatShading);

    // global light (moon) - dimmed by rain clouds
    glm::vec3 moonColor = glm::vec3(0.12f, 0.15f, 0.26f) * (1.0f - 0.4f * rainIntensity);
    glUniform1i(glGetUniformLocation(p, "dirLightOn"), moonOn);
    glUniform3fv(glGetUniformLocation(p, "dirLightDir"), 1, glm::value_ptr(moonDir()));
    glUniform3fv(glGetUniformLocation(p, "dirLightColor"), 1, glm::value_ptr(moonColor));
    glm::vec3 ambSky = glm::vec3(0.012f, 0.011f, 0.028f) * (moonOn ? 1.0f : 0.5f);
    glm::vec3 ambGround = glm::vec3(0.008f, 0.005f, 0.010f);
    glUniform3fv(glGetUniformLocation(p, "ambientSky"), 1, glm::value_ptr(ambSky));
    glUniform3fv(glGetUniformLocation(p, "ambientGround"), 1, glm::value_ptr(ambGround));
    glUniform1i(glGetUniformLocation(p, "shadowsOn"), shadowsOn && moonOn);

    int np = (int)pointPos.size();
    glUniform1i(glGetUniformLocation(p, "numPointLights"), np);
    if (np) {
        glUniform3fv(glGetUniformLocation(p, "pointPos"), np, glm::value_ptr(pointPos[0]));
        glUniform3fv(glGetUniformLocation(p, "pointColor"), np, glm::value_ptr(pointCol[0]));
        glUniform1fv(glGetUniformLocation(p, "pointRadius"), np, pointRad.data());
    }
    int ns = (int)spots.size();
    glUniform1i(glGetUniformLocation(p, "numSpotLights"), ns);
    for (int i = 0; i < ns; i++) {
        std::string idx = "[" + std::to_string(i) + "]";
        glUniform3fv(glGetUniformLocation(p, ("spotPos" + idx).c_str()), 1, glm::value_ptr(spots[i].pos));
        glUniform3fv(glGetUniformLocation(p, ("spotDir" + idx).c_str()), 1, glm::value_ptr(spots[i].dir));
        glUniform3fv(glGetUniformLocation(p, ("spotColor" + idx).c_str()), 1, glm::value_ptr(spots[i].color));
        glUniform1f(glGetUniformLocation(p, ("spotCosInner" + idx).c_str()), spots[i].inner);
        glUniform1f(glGetUniformLocation(p, ("spotCosOuter" + idx).c_str()), spots[i].outer);
        glUniform1f(glGetUniformLocation(p, ("spotRange" + idx).c_str()), spots[i].range);
    }

    glm::vec3 fogColor = currentFogColor();
    glUniform1i(glGetUniformLocation(p, "fogOn"), fogOn);
    glUniform1f(glGetUniformLocation(p, "fogDensity"), fogDensity);
    glUniform3fv(glGetUniformLocation(p, "fogColor"), 1, glm::value_ptr(fogColor));

    glActiveTexture(GL_TEXTURE3);
    glBindTexture(GL_TEXTURE_2D, shadowTex);
}

// draws the koi model (.obj loaded with Model3D). The swimming movement is done in the vertex
// shader: the body is bent with a travelling sine wave (bendAmp / bendFreq / bendPhase).
void drawKoi(const glm::mat4& m, const Material& mat, float phase) {
    setObjectUniforms(m, mat);
    if (currentPass == PASS_DEPTH) {
        glUniform1f(depthBendAmp, 0.07f); glUniform1f(depthBendFreq, 7.0f); glUniform1f(depthBendPhase, phase);
        koi.Draw(depthShader);
        glUniform1f(depthBendAmp, 0.0f);
    } else {
        glUniform1f(U.bendAmp, 0.07f); glUniform1f(U.bendFreq, 7.0f); glUniform1f(U.bendPhase, phase);
        koi.Draw(sceneShader);   // binds the koi textures from koi.mtl on units 0 and 1
        glUniform1f(U.bendAmp, 0.0f);
    }
}

// The central sculpture: a pulsing "data core" inside three gyroscope rings, with two koi fish
// swimming around it. Every ring rotates inside the previous one (hierarchical transformations).
// The whole group is moved / rotated / scaled by the user (arrows, Q/E, Z/X).
// holo = true  -> drawn as a hologram (additive, fresnel, scan lines, glitch)
// holo = false -> drawn as a solid statue (chrome + textured koi) that casts shadows
void drawKoiSculpture(bool holo) {
    float t = simTime;
    glm::mat4 base = glm::translate(glm::mat4(1.0f), holoPos + glm::vec3(0, 0.1f * sinf(t * 1.5f), 0));
    base = glm::rotate(base, glm::radians(holoAngle), glm::vec3(0, 1, 0));
    base = glm::scale(base, glm::vec3(holoScale));

    Material core, ring, fish[2];
    if (holo) {
        Material h = makeMat(texWhite, texWhite, texWhite);
        h.mode = 1; h.alpha = 0.85f;
        core = h; core.emissive = glm::vec3(2.4f, 0.35f, 1.8f);
        ring = h; ring.emissive = glm::vec3(0.25f, 1.6f, 2.6f);
        fish[0] = h; fish[0].emissive = glm::vec3(4.5f, 1.3f, 0.35f); fish[0].alpha = 1.0f;
        fish[1] = h; fish[1].emissive = glm::vec3(0.6f, 3.3f, 4.2f); fish[1].alpha = 1.0f;
    } else {
        Material chrome = makeMat(texMetal, texMetalSpec, texBlack);
        chrome.color = glm::vec3(0.8f, 0.82f, 0.9f); chrome.specStrength = 1.2f; chrome.shininess = 120.0f; chrome.wet = 0.3f;
        core = chrome;
        ring = chrome; ring.color = glm::vec3(0.4f, 0.35f, 0.45f);
        fish[0] = makeMat(texWhite, texWhite, texBlack);   // diffuse + specular come from koi.mtl
        fish[0].specStrength = 1.0f; fish[0].shininess = 64.0f; fish[0].wet = 0.3f;
        fish[1] = fish[0];
    }

    // data core (pulsing sphere)
    float pulse = 1.0f + 0.06f * sinf(t * 3.0f);
    drawMesh(M_SPHERE_HI, glm::scale(base, glm::vec3(0.26f * pulse)), core);

    // gyroscope: ring 2 rotates inside ring 1, ring 3 inside ring 2
    glm::mat4 r1 = glm::rotate(base, t * 0.8f, glm::vec3(0, 1, 0));
    r1 = glm::rotate(r1, 1.1f, glm::vec3(1, 0, 0));
    glm::mat4 r2 = glm::rotate(r1, t * 1.3f, glm::vec3(0, 0, 1));
    glm::mat4 r3 = glm::rotate(r2, t * 1.9f, glm::vec3(1, 0, 0));
    drawMesh(M_TORUS, glm::scale(r1, glm::vec3(0.62f)), ring);
    drawMesh(M_TORUS, glm::scale(r2, glm::vec3(0.52f)), ring);
    drawMesh(M_TORUS, glm::scale(r3, glm::vec3(0.42f)), ring);

    // two koi swimming on circles in opposite directions
    for (int k = 0; k < 2; k++) {
        float dir = k == 0 ? 1.0f : -1.0f;
        float a = t * 0.65f * dir + k * PI;
        float R = k == 0 ? 1.0f : 0.85f;
        glm::vec3 p(cosf(a) * R, 0.15f * sinf(2.0f * a + k) + (k == 0 ? 0.2f : -0.2f), sinf(a) * R);
        float heading = dir > 0 ? -a : PI - a;            // the fish looks along its direction of movement
        glm::mat4 m = glm::translate(base, p);
        m = glm::rotate(m, heading, glm::vec3(0, 1, 0));
        m = glm::rotate(m, dir * 0.25f, glm::vec3(0, 0, 1)); // leans into the turn
        m = glm::scale(m, glm::vec3(0.8f));
        drawKoi(m, fish[k], t * 7.0f + k * 2.0f);
    }
}

// all objects of the scene. Called for both the shadow pass and the colour pass.
void drawWorld() {
    // static entities
    for (auto& e : entities) {
        if (currentPass == PASS_DEPTH && !e.castShadow) continue;
        drawMesh(e.mesh, e.model, e.mat);
    }

    Material metal = makeMat(texMetal, texMetalSpec, texBlack);
    metal.specStrength = 0.9f; metal.shininess = 80.0f;

    // neon signs (flat and hanging + swinging)
    glDisable(GL_CULL_FACE);
    for (auto& s : signs) {
        Material m = makeMat(texBlack, texBlack, texSign[s.tex]);
        m.mode = 2;
        m.emissive = glm::vec3(neonOn ? 1.7f * signFlicker(s) : 0.06f);
        if (!s.hanging) {
            glm::mat4 model = TRS(s.pos, s.yaw, glm::vec3(7.0f, 1.75f, 1.0f));
            drawMesh(M_QUAD, model, m);
            // backing plate
            drawMesh(M_BOX, TRS(s.pos - s.normal * 0.06f, s.yaw, glm::vec3(7.3f, 2.0f, 0.08f)), metal);
        } else {
            // the hanging sign swings around its bracket because of the wind (component animation)
            float swing = glm::radians(3.0f + windStrength * 2.2f) * sinf(simTime * 2.2f + s.phase) +
                          glm::radians(windStrength * 1.5f);
            glm::mat4 base = glm::translate(glm::mat4(1.0f), s.pos);
            base = glm::rotate(base, s.yaw + PI / 2, glm::vec3(0, 1, 0));
            glm::mat4 sw = glm::rotate(base, swing, glm::vec3(1, 0, 0));
            drawMesh(M_QUAD, glm::scale(glm::translate(sw, glm::vec3(0, -0.85f, 0.03f)), glm::vec3(3.4f, 0.85f, 1.0f)), m);
            drawMesh(M_BOX, glm::scale(glm::translate(sw, glm::vec3(0, -0.85f, 0.0f)), glm::vec3(3.5f, 0.95f, 0.04f)), metal);
            // bracket fixed to the wall + two chains
            drawMesh(M_BOX, glm::scale(base, glm::vec3(3.9f, 0.08f, 0.08f)), metal);
            for (int k = -1; k <= 1; k += 2)
                drawMesh(M_BOX, glm::scale(glm::translate(sw, glm::vec3(k * 1.4f, -0.2f, 0)), glm::vec3(0.03f, 0.4f, 0.03f)), metal);
        }
    }
    glEnable(GL_CULL_FACE);

    // ------------------------------------------------ street lamp heads
    for (auto& l : lamps) {
        drawMesh(M_BOX, TRS(l.head - glm::vec3(0, 0.05f, 0), atan2f(l.dir.x, l.dir.z), glm::vec3(0.4f, 0.05f, 0.55f)),
                 emissiveMat(lampsOn ? glm::vec3(4.0f, 3.8f, 3.4f) : glm::vec3(0.05f)));
    }

    // ------------------------------------------------ rooftop fans (rotate with the wind)
    Material fanMat = metal; fanMat.color = glm::vec3(0.45f);
    for (auto& f : fans) {
        drawMesh(M_CYL, TRS(f.pos, 0, glm::vec3(0.15f * f.size, 1.2f * f.size, 0.15f * f.size)), fanMat);
        for (int b = 0; b < 3; b++) {
            float a = f.angle + b * 2.0f * PI / 3.0f;
            glm::mat4 m = glm::translate(glm::mat4(1.0f), f.pos + glm::vec3(0, 1.1f * f.size, 0));
            m = glm::rotate(m, a, glm::vec3(0, 1, 0));
            m = glm::translate(m, glm::vec3(0.55f * f.size, 0, 0));
            m = glm::rotate(m, 0.4f, glm::vec3(1, 0, 0));
            drawMesh(M_BOX, glm::scale(m, glm::vec3(1.0f * f.size, 0.04f, 0.25f * f.size)), fanMat);
        }
    }

    // ------------------------------------------------ antennas with blinking red lights
    for (auto& a : antennas) {
        drawMesh(M_CYL, TRS(a.top - glm::vec3(0, 5.0f, 0), 0, glm::vec3(0.06f, 5.0f, 0.06f)), metal);
        if (currentPass == PASS_COLOR) {
            bool on = fmodf(simTime + a.phase, 1.6f) < 0.5f;
            drawMesh(M_SPHERE, TRS(a.top, 0, glm::vec3(0.18f)), emissiveMat(on ? glm::vec3(6.0f, 0.2f, 0.1f) : glm::vec3(0.2f, 0.0f, 0.0f)));
        }
    }

    // ------------------------------------------------ flying cars (hierarchical model)
    for (auto& c : cars) {
        float yaw = atan2f(c.dir.x, c.dir.z);
        glm::mat4 base = glm::translate(glm::mat4(1.0f), c.pos);
        base = glm::rotate(base, yaw, glm::vec3(0, 1, 0));
        base = glm::rotate(base, c.bank, glm::vec3(0, 0, 1));
        Material body = metal; body.color = c.paint; body.specStrength = 1.2f; body.shininess = 128.0f;
        Material glass = makeMat(texBlack, texWhite, texBlack); glass.specStrength = 1.5f; glass.shininess = 200.0f;
        drawMesh(M_BOX, glm::scale(base, glm::vec3(1.9f, 0.5f, 4.2f)), body);
        drawMesh(M_BOX, glm::scale(glm::translate(base, glm::vec3(0, 0.42f, -0.2f)), glm::vec3(1.5f, 0.42f, 2.0f)), glass);
        drawMesh(M_BOX, glm::scale(glm::translate(base, glm::vec3(0, 0.1f, -2.0f)), glm::vec3(2.1f, 0.12f, 0.5f)), body); // spoiler
        if (currentPass == PASS_COLOR) {
            float pulse = 0.75f + 0.25f * sinf(simTime * 12.0f + c.phase);
            for (int k = -1; k <= 1; k += 2) {
                // rear thrusters (pulsing) and head lights
                glm::mat4 t = glm::translate(base, glm::vec3(k * 0.65f, 0.0f, -2.15f));
                t = glm::rotate(t, PI / 2, glm::vec3(1, 0, 0));
                drawMesh(M_CYL, glm::scale(t, glm::vec3(0.22f, 0.1f, 0.22f)), emissiveMat(c.thruster * 5.0f * pulse));
                drawMesh(M_BOX, glm::scale(glm::translate(base, glm::vec3(k * 0.6f, 0.05f, 2.11f)), glm::vec3(0.45f, 0.1f, 0.03f)),
                         emissiveMat(glm::vec3(5.0f, 5.0f, 4.5f)));
            }
            // under glow strip
            drawMesh(M_BOX, glm::scale(glm::translate(base, glm::vec3(0, -0.27f, 0)), glm::vec3(1.6f, 0.03f, 3.6f)),
                     emissiveMat(c.thruster * 2.0f));
        }
    }

    // ------------------------------------------------ car on the main boulevard (hierarchical model, spinning wheels)
    {
        glm::mat4 base = glm::translate(glm::mat4(1.0f), carGroundPos + glm::vec3(0, 0.72f, 0));
        base = glm::rotate(base, PI / 2, glm::vec3(0, 1, 0));            // model front (+Z) -> +X
        Material paint = metal; paint.color = glm::vec3(0.06f, 0.06f, 0.08f); paint.specStrength = 1.6f; paint.shininess = 160.0f; paint.wet = 1.0f;
        Material glass = makeMat(texBlack, texWhite, texBlack); glass.specStrength = 2.0f; glass.shininess = 220.0f;
        Material tyre = makeMat(texBlack, texWhite, texBlack); tyre.color = glm::vec3(0.02f); tyre.specStrength = 0.1f;
        drawMesh(M_BOX, glm::scale(base, glm::vec3(2.0f, 0.5f, 4.6f)), paint);                                          // body
        drawMesh(M_BOX, glm::scale(glm::translate(base, glm::vec3(0, 0.45f, -0.3f)), glm::vec3(1.7f, 0.45f, 2.3f)), glass); // cabin
        drawMesh(M_BOX, glm::scale(glm::translate(base, glm::vec3(0, 0.7f, -0.45f)), glm::vec3(1.6f, 0.06f, 1.8f)), paint); // roof
        drawMesh(M_BOX, glm::scale(glm::translate(base, glm::vec3(0, 0.18f, 2.0f)), glm::vec3(1.9f, 0.2f, 0.7f)), paint);  // front wedge
        for (int sx = -1; sx <= 1; sx += 2) {
            for (int sz = -1; sz <= 1; sz += 2) {
                // wheel: rotates around its axle (local X) - animated component
                glm::mat4 w = glm::translate(base, glm::vec3(sx * 1.0f, -0.34f, sz * 1.5f));
                w = glm::rotate(w, carWheelAngle, glm::vec3(1, 0, 0));
                glm::mat4 tyreM = glm::rotate(w, PI / 2, glm::vec3(0, 0, 1));
                drawMesh(M_CYL, glm::scale(glm::translate(tyreM, glm::vec3(0, -0.15f, 0)), glm::vec3(0.38f, 0.3f, 0.38f)), tyre);
                if (currentPass == PASS_COLOR) // neon rim spoke shows the rotation
                    drawMesh(M_BOX, glm::scale(glm::translate(w, glm::vec3(sx * 0.16f, 0, 0)), glm::vec3(0.03f, 0.6f, 0.07f)),
                             emissiveMat(glm::vec3(0.2f, 2.5f, 3.0f)));
            }
        }
        if (currentPass == PASS_COLOR) {
            for (int k = -1; k <= 1; k += 2)
                drawMesh(M_BOX, glm::scale(glm::translate(base, glm::vec3(k * 0.65f, 0.05f, 2.31f)), glm::vec3(0.5f, 0.1f, 0.03f)),
                         emissiveMat(glm::vec3(6.0f, 6.5f, 7.0f)));                                                   // head lights
            drawMesh(M_BOX, glm::scale(glm::translate(base, glm::vec3(0, 0.2f, 2.31f)), glm::vec3(1.8f, 0.03f, 0.03f)),
                     emissiveMat(glm::vec3(0.2f, 2.5f, 3.5f)));                                                       // front light bar
            drawMesh(M_BOX, glm::scale(glm::translate(base, glm::vec3(0, 0.1f, -2.31f)), glm::vec3(1.9f, 0.09f, 0.03f)),
                     emissiveMat(glm::vec3(5.0f, 0.15f, 0.25f)));                                                     // tail lights
            drawMesh(M_BOX, glm::scale(glm::translate(base, glm::vec3(0, -0.27f, 0)), glm::vec3(1.7f, 0.03f, 4.0f)),
                     emissiveMat(glm::vec3(2.5f, 0.2f, 2.0f)));                                                       // under glow
        }
    }

    // ------------------------------------------------ koi sculpture as a solid statue (H key)
    if (!hologramMode) drawKoiSculpture(false);

    // ------------------------------------------------ paper debris
    if (currentPass == PASS_COLOR) {
        Material paper = makeMat(texWhite, texWhite, texBlack);
        paper.color = glm::vec3(0.55f, 0.55f, 0.5f); paper.specStrength = 0.05f;
        glDisable(GL_CULL_FACE);
        for (auto& d : debris) {
            float k = glm::clamp((d.pos.y - 0.25f) * 2.0f, 0.0f, 1.0f); // 0 = lying flat on the ground
            glm::mat4 m = glm::translate(glm::mat4(1.0f), d.pos - glm::vec3(0, 0.23f * (1.0f - k), 0));
            m = glm::rotate(m, d.rot.y, glm::vec3(0, 1, 0));
            m = glm::rotate(m, -PI / 2 + k * d.rot.x, glm::vec3(1, 0, 0));
            m = glm::rotate(m, k * d.rot.z, glm::vec3(0, 0, 1));
            drawMesh(M_QUAD, glm::scale(m, glm::vec3(0.3f, 0.4f, 1.0f)), paper);
        }
        glEnable(GL_CULL_FACE);
    }
}

void drawHologram() {
    if (!hologramMode) return;
    sceneShader.useShaderProgram();
    glUniform1f(U.glitch, holoGlitch);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE); // additive: light is added, nothing is hidden behind it
    glDepthMask(GL_FALSE);             // transparent -> does not write depth
    glDisable(GL_CULL_FACE);

    // light beam from the projector (pedestal ring) to the hologram. The matrix is built by hand:
    // its Y column is the vector pedestal -> hologram, so the cone follows the hologram when it is moved.
    glm::vec3 origin(0.0f, 1.25f, 0.0f);
    glm::mat4 beam(1.0f);
    beam[0] = glm::vec4(0.9f * holoScale, 0, 0, 0);
    beam[1] = glm::vec4(holoPos - origin, 0);
    beam[2] = glm::vec4(0, 0, 0.9f * holoScale, 0);
    beam[3] = glm::vec4(origin, 1);
    Material beamMat = makeMat(texWhite, texWhite, texWhite);
    beamMat.mode = 1; beamMat.emissive = glm::vec3(0.12f, 0.55f, 0.9f); beamMat.alpha = 0.18f;
    drawMesh(M_CONE, beam, beamMat);

    drawKoiSculpture(true);

    glEnable(GL_CULL_FACE);
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
    glUniform1f(U.glitch, 0.0f);
}

void drawSky() {
    skyShader.useShaderProgram();
    GLuint p = skyShader.shaderProgram;
    glm::mat4 invVP = glm::inverse(projection * view);
    glUniformMatrix4fv(glGetUniformLocation(p, "invViewProj"), 1, GL_FALSE, glm::value_ptr(invVP));
    glUniform3fv(glGetUniformLocation(p, "cameraPos"), 1, glm::value_ptr(myCamera.getPosition()));
    glUniform3fv(glGetUniformLocation(p, "dirLightDir"), 1, glm::value_ptr(moonDir()));
    glUniform1i(glGetUniformLocation(p, "dirLightOn"), moonOn);
    glUniform1f(glGetUniformLocation(p, "time"), simTime);
    glUniform1i(glGetUniformLocation(p, "fogOn"), fogOn);
    glUniform1f(glGetUniformLocation(p, "fogDensity"), fogDensity);
    glUniform3fv(glGetUniformLocation(p, "fogColor"), 1, glm::value_ptr(currentFogColor()));
    glUniform1f(glGetUniformLocation(p, "cloudiness"), rainIntensity);
    int np = (int)pointPos.size();
    glUniform1i(glGetUniformLocation(p, "numPointLights"), np);
    if (np) {
        glUniform3fv(glGetUniformLocation(p, "pointPos"), np, glm::value_ptr(pointPos[0]));
        glUniform3fv(glGetUniformLocation(p, "pointColor"), np, glm::value_ptr(pointCol[0]));
    }
    glDepthMask(GL_FALSE);
    glDepthFunc(GL_LEQUAL);
    glBindVertexArray(skyVAO);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glBindVertexArray(0);
    glDepthFunc(GL_LESS);
    glDepthMask(GL_TRUE);
}

void drawRain() {
    if (rainIntensity < 0.01f) return;
    rainShader.useShaderProgram();
    GLuint p = rainShader.shaderProgram;
    glUniformMatrix4fv(glGetUniformLocation(p, "view"), 1, GL_FALSE, glm::value_ptr(view));
    glUniformMatrix4fv(glGetUniformLocation(p, "projection"), 1, GL_FALSE, glm::value_ptr(projection));
    glUniform3fv(glGetUniformLocation(p, "cameraPos"), 1, glm::value_ptr(myCamera.getPosition()));
    glUniform3f(glGetUniformLocation(p, "rainColor"), 0.55f, 0.6f, 0.75f);
    glUniform1i(glGetUniformLocation(p, "fogOn"), fogOn);
    glUniform1f(glGetUniformLocation(p, "fogDensity"), fogDensity);
    glUniform3fv(glGetUniformLocation(p, "fogColor"), 1, glm::value_ptr(currentFogColor()));
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDepthMask(GL_FALSE);
    rain.draw();
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
}

// =====================================================================================
//  first person hands - hierarchical model attached to the camera
//  arm -> palm -> finger segment 1 -> segment 2 -> segment 3 (every part is placed relative
//  to its parent, like the wheels of the car or the rings of the hologram)
// =====================================================================================
struct HandPose { glm::vec3 pos; float yaw, pitch, roll; float curl[4]; float thumbCurl; };

// s = +1 right hand, -1 left hand (the left hand is the mirror image: x offsets and angles * s)
HandPose handPose(float s) {
    HandPose h;
    float t = simTime;
    // relaxed pose: lower corner of the screen, back of the hand turned outwards
    h.pos = glm::vec3(s * 0.19f, -0.155f, -0.36f);
    h.yaw = s * 0.22f; h.pitch = 0.18f; h.roll = -s * 0.4f;
    const float relax[4] = {0.12f, 0.17f, 0.22f, 0.3f};
    for (int f = 0; f < 4; f++) h.curl[f] = relax[f] + 0.05f * sinf(t * 1.3f + f + s);
    h.thumbCurl = 0.25f;

    h.pos.y += 0.004f * sinf(t * 1.7f);                                 // breathing

    // walking bob: down twice per cycle (every step), sideways once per cycle
    float amp = moveBlend * (1.0f + 1.6f * runBlend);
    h.pos.y -= 0.008f * amp * (1.0f - cosf(2.0f * stepPhase));
    h.pos.x += 0.009f * amp * sinf(stepPhase);
    // the arms swing forward / backward in opposite phase, much more when running
    float swing = s * sinf(stepPhase);
    h.pos.z += swing * (0.012f * moveBlend + 0.07f * runBlend);
    h.pos.y += swing * 0.025f * runBlend;
    h.pitch += swing * 0.35f * runBlend;
    // running: hands lower and closer to the body, fingers closed into fists
    h.pos += glm::vec3(-s * 0.015f, 0.0f, 0.01f) * runBlend;
    for (int f = 0; f < 4; f++) h.curl[f] = glm::mix(h.curl[f], 1.45f, runBlend);
    h.thumbCurl = glm::mix(h.thumbCurl, 0.9f, runBlend);

    // jump: the hands rise while falling and dip when landing
    if (!onGround && !flyMode) h.pos.y += glm::clamp(-playerVY * 0.006f, -0.04f, 0.05f);
    h.pos.y -= 0.045f * landKick;
    // sway: the hands lag behind the mouse
    h.pos.x -= handSway.x;
    h.pos.y -= handSway.y;

    // G: the left arm comes up in front of the camera to read the wrist computer
    if (s < 0.0f && wristRaise > 0.001f) {
        float k = wristRaise * wristRaise * (3.0f - 2.0f * wristRaise);  // smoothstep
        h.pos = glm::mix(h.pos, glm::vec3(-0.03f, -0.085f, -0.3f), k);
        h.yaw = glm::mix(h.yaw, -1.45f, k);
        h.pitch = glm::mix(h.pitch, 0.1f, k);
        h.roll = glm::mix(h.roll, -1.15f, k);
        for (int f = 0; f < 4; f++) h.curl[f] = glm::mix(h.curl[f], 0.35f, k);
    }
    return h;
}

glm::mat4 leftArmMatrix(1.0f);   // remembered for the holographic wrist screen

void drawHand(const glm::mat4& camMat, float s) {
    HandPose h = handPose(s);
    glm::mat4 arm = glm::translate(camMat, h.pos);   // camMat = camera -> world
    arm = glm::rotate(arm, h.yaw, glm::vec3(0, 1, 0));
    arm = glm::rotate(arm, h.pitch, glm::vec3(1, 0, 0));
    arm = glm::rotate(arm, h.roll, glm::vec3(0, 0, 1));
    if (s < 0.0f) leftArmMatrix = arm;

    // materials: carbon fibre glove, metal armour plates, chrome finger tips, neon lines
    Material glove = makeMat(texCarbon, texCarbonSpec, texBlack);
    glove.color = glm::vec3(4.0f); glove.specStrength = 0.9f; glove.shininess = 48.0f; glove.uvScale = glm::vec2(2.0f);
    Material sleeve = glove; sleeve.color = glm::vec3(2.2f, 1.9f, 2.9f);
    Material plate = makeMat(texMetal, texMetalSpec, texBlack);
    plate.color = glm::vec3(0.6f, 0.62f, 0.7f); plate.specStrength = 1.2f; plate.shininess = 96.0f;
    Material chrome = plate; chrome.color = glm::vec3(0.9f, 0.92f, 1.0f); chrome.shininess = 160.0f;
    Material neon = emissiveMat(s > 0.0f ? glm::vec3(0.2f, 2.4f, 3.2f) : glm::vec3(3.2f, 0.35f, 2.2f));

    auto box = [&](const glm::mat4& m, glm::vec3 c, glm::vec3 size, const Material& mt) {
        drawMesh(M_BOX, glm::scale(glm::translate(m, c), size), mt);
    };
    // finger segment: a cylinder (made along +Y) turned to point along -Z, from the joint to the next joint
    auto capsule = [&](const glm::mat4& m, float length, float radius, const Material& mt) {
        glm::mat4 c = glm::rotate(m, -PI / 2, glm::vec3(1, 0, 0));
        drawMesh(M_CYL, glm::scale(c, glm::vec3(radius, length, radius)), mt);
    };

    // forearm: sleeve, armour plates, neon strip on the outer side
    box(arm, {0, 0, 0.20f}, {0.078f, 0.068f, 0.36f}, sleeve);
    if (s > 0.0f) box(arm, {0, 0.037f, 0.10f}, {0.062f, 0.01f, 0.11f}, plate);
    box(arm, {0, 0.037f, 0.23f}, {0.062f, 0.01f, 0.11f}, plate);
    box(arm, {s * 0.0405f, 0.012f, 0.18f}, {0.004f, 0.007f, 0.30f}, neon);
    // wrist cuff with a neon ring
    box(arm, {0, 0, 0.012f}, {0.086f, 0.074f, 0.026f}, plate);
    box(arm, {0, 0.0375f, 0.012f}, {0.07f, 0.003f, 0.006f}, neon);
    // wrist computer on the left arm (screen = emission texture wristui_emit.png)
    if (s < 0.0f) {
        box(arm, {0, 0.041f, 0.085f}, {0.058f, 0.012f, 0.07f}, plate);
        Material screen = makeMat(texBlack, texBlack, texWristUI);
        screen.mode = 2; screen.emissive = glm::vec3(1.4f);
        glm::mat4 m = glm::translate(arm, glm::vec3(0, 0.0475f, 0.085f));
        m = glm::rotate(m, -PI / 2, glm::vec3(1, 0, 0));          // quad faces +Z -> turn it to face up
        m = glm::rotate(m, PI / 2, glm::vec3(0, 0, 1));           // text readable from the elbow side
        drawMesh(M_QUAD, glm::scale(m, glm::vec3(0.06f, 0.05f, 1.0f)), screen);
    }

    // wrist joint: the hand is bent a little upwards relative to the forearm
    glm::mat4 hand = glm::rotate(arm, 0.3f + 0.2f * runBlend, glm::vec3(1, 0, 0));
    // palm + knuckle guard + neon line on the back of the hand
    box(hand, {0, 0, -0.05f}, {0.086f, 0.03f, 0.1f}, glove);
    box(hand, {0, 0.016f, -0.088f}, {0.082f, 0.008f, 0.024f}, plate);
    box(hand, {0, 0.0158f, -0.045f}, {0.004f, 0.003f, 0.065f}, neon);

    // four fingers, three segments each. Every segment is rotated (curl) relative to the previous one.
    const float fx[4] = {-0.031f, -0.010f, 0.011f, 0.031f};             // index .. little finger
    const float len[4][3] = {{0.045f, 0.027f, 0.022f}, {0.05f, 0.03f, 0.023f},
                             {0.047f, 0.028f, 0.022f}, {0.037f, 0.022f, 0.019f}};
    const float wid[4] = {0.019f, 0.019f, 0.018f, 0.016f};
    const float spread[4] = {0.07f, 0.02f, -0.03f, -0.08f};
    const float jointK[3] = {0.9f, 1.1f, 0.8f};                          // how much every joint bends
    for (int f = 0; f < 4; f++) {
        glm::mat4 m = glm::translate(hand, glm::vec3(s * fx[f], 0.0f, -0.1f));
        m = glm::rotate(m, s * spread[f], glm::vec3(0, 1, 0));
        for (int seg = 0; seg < 3; seg++) {
            m = glm::rotate(m, -h.curl[f] * jointK[seg], glm::vec3(1, 0, 0));
            float L = len[f][seg], th = 0.018f - seg * 0.002f, w = wid[f] - seg * 0.0015f;
            drawMesh(M_SPHERE, glm::scale(m, glm::vec3(w * 0.52f)), seg == 0 ? plate : glove);   // joint
            capsule(m, L, w * 0.5f, seg == 2 ? chrome : glove);
            if (seg == 0) box(m, {0, w * 0.5f, -L * 0.5f}, {0.003f, 0.002f, L * 0.7f}, neon);
            m = glm::translate(m, glm::vec3(0, 0, -L));                        // child starts at the tip
        }
        drawMesh(M_SPHERE, glm::scale(m, glm::vec3(wid[f] * 0.4f)), chrome);  // rounded finger tip
    }
    // thumb: two segments, starts on the inner side of the palm
    glm::mat4 tm = glm::translate(hand, glm::vec3(-s * 0.043f, -0.006f, -0.025f));
    tm = glm::rotate(tm, s * 0.75f, glm::vec3(0, 1, 0));
    tm = glm::rotate(tm, -s * 0.5f, glm::vec3(0, 0, 1));
    const float tlen[2] = {0.042f, 0.032f};
    for (int seg = 0; seg < 2; seg++) {
        tm = glm::rotate(tm, -h.thumbCurl * (seg ? 1.0f : 0.6f), glm::vec3(1, 0, 0));
        tm = glm::rotate(tm, s * h.thumbCurl * 0.4f, glm::vec3(0, 1, 0));
        drawMesh(M_SPHERE, glm::scale(tm, glm::vec3(0.0115f)), seg == 0 ? plate : glove);
        capsule(tm, tlen[seg], 0.0105f, seg == 1 ? chrome : glove);
        tm = glm::translate(tm, glm::vec3(0, 0, -tlen[seg]));
    }
    drawMesh(M_SPHERE, glm::scale(tm, glm::vec3(0.009f)), chrome);
}

void drawHands() {
    if (!handsOn || tourOn) return;
    WindowDimensions dim = myWindow.getWindowDimensions();
    float aspect = (float)dim.width / (float)glm::max(1, dim.height);
    // the hands use their own projection, so zooming (mouse wheel) does not change their size
    glm::mat4 handProj = glm::perspective(glm::radians(55.0f), aspect, 0.01f, 10.0f);
    glm::mat4 camMat = glm::inverse(view);    // camera space -> world space

    sceneShader.useShaderProgram();
    GLint projLoc = glGetUniformLocation(sceneShader.shaderProgram, "projection");
    glUniformMatrix4fv(projLoc, 1, GL_FALSE, glm::value_ptr(handProj));
    glClear(GL_DEPTH_BUFFER_BIT);              // hands are always drawn in front of the world
    // "view model" lighting (used by most first person games): a stronger ambient light coloured
    // like the neon city, so the hands stay readable even in the dark parts of the map
    GLint ambS = glGetUniformLocation(sceneShader.shaderProgram, "ambientSky");
    GLint ambG = glGetUniformLocation(sceneShader.shaderProgram, "ambientGround");
    glUniform3f(ambS, 0.16f, 0.11f, 0.24f);
    glUniform3f(ambG, 0.05f, 0.09f, 0.12f);
    drawHand(camMat, 1.0f);
    drawHand(camMat, -1.0f);

    // holographic screen projected above the wrist computer while the arm is raised
    if (wristRaise > 0.02f) {
        Material holoUI = makeMat(texBlack, texBlack, texWristUI);
        holoUI.mode = 2; holoUI.emissive = glm::vec3(0.9f, 1.2f, 1.6f) * wristRaise * (1.0f - 0.6f * holoGlitch);
        glm::mat4 m = glm::translate(leftArmMatrix, glm::vec3(0, 0.07f + 0.05f * wristRaise, 0.05f));
        m = glm::rotate(m, -PI / 2, glm::vec3(1, 0, 0));
        m = glm::rotate(m, PI / 2, glm::vec3(0, 0, 1));
        m = glm::rotate(m, -0.4f, glm::vec3(1, 0, 0));         // tilted towards the eye
        glEnable(GL_BLEND);
        glBlendFunc(GL_ONE, GL_ONE);
        glDepthMask(GL_FALSE);
        glDisable(GL_CULL_FACE);
        drawMesh(M_QUAD, glm::scale(m, glm::vec3(0.1f, 0.083f, 1.0f)), holoUI);
        glEnable(GL_CULL_FACE);
        glDepthMask(GL_TRUE);
        glDisable(GL_BLEND);
    }
    glUniformMatrix4fv(projLoc, 1, GL_FALSE, glm::value_ptr(projection));
    setFrameUniforms();                        // restores the normal ambient light
}

// =====================================================================================
//  post processing: HDR render targets, bloom, tone mapping
// =====================================================================================
void destroyPostTargets() {
    if (msFBO) { glDeleteFramebuffers(1, &msFBO); glDeleteRenderbuffers(1, &msColorRB); glDeleteRenderbuffers(1, &msDepthRB); }
    if (hdrFBO) { glDeleteFramebuffers(1, &hdrFBO); glDeleteTextures(1, &hdrTex); }
    if (bloomFBO) { glDeleteFramebuffers(1, &bloomFBO); glDeleteTextures(BLOOM_MIPS, bloomTex); }
    msFBO = hdrFBO = bloomFBO = 0;
}

GLuint makeColorTexture(GLenum fmt, int w, int h) {
    GLuint t;
    glGenTextures(1, &t);
    glBindTexture(GL_TEXTURE_2D, t);
    glTexImage2D(GL_TEXTURE_2D, 0, fmt, w, h, 0, GL_RGBA, GL_FLOAT, NULL);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    return t;
}

void createPostTargets(int w, int h) {
    destroyPostTargets();
    postW = w; postH = h;
    // 1. multisampled HDR framebuffer (anti-aliasing). If the GPU refuses 4x MSAA we use 1 sample.
    for (int attempt = 0; attempt < 2; attempt++) {
        glGenFramebuffers(1, &msFBO);
        glBindFramebuffer(GL_FRAMEBUFFER, msFBO);
        glGenRenderbuffers(1, &msColorRB);
        glBindRenderbuffer(GL_RENDERBUFFER, msColorRB);
        glRenderbufferStorageMultisample(GL_RENDERBUFFER, msaaSamples, GL_RGBA16F, w, h);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, msColorRB);
        glGenRenderbuffers(1, &msDepthRB);
        glBindRenderbuffer(GL_RENDERBUFFER, msDepthRB);
        glRenderbufferStorageMultisample(GL_RENDERBUFFER, msaaSamples, GL_DEPTH_COMPONENT24, w, h);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, msDepthRB);
        if (glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE) break;
        std::cerr << "MSAA framebuffer not supported, using 1 sample" << std::endl;
        glDeleteFramebuffers(1, &msFBO); glDeleteRenderbuffers(1, &msColorRB); glDeleteRenderbuffers(1, &msDepthRB);
        msaaSamples = 0;
    }
    // 2. resolved HDR image
    glGenFramebuffers(1, &hdrFBO);
    glBindFramebuffer(GL_FRAMEBUFFER, hdrFBO);
    hdrTex = makeColorTexture(GL_RGBA16F, w, h);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, hdrTex, 0);
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
        std::cerr << "HDR framebuffer is not complete!" << std::endl;
    // 3. bloom mip chain: 1/2, 1/4, 1/8 ... of the screen
    glGenFramebuffers(1, &bloomFBO);
    for (int i = 0; i < BLOOM_MIPS; i++) {
        bloomW[i] = glm::max(1, w >> (i + 1));
        bloomH[i] = glm::max(1, h >> (i + 1));
        bloomTex[i] = makeColorTexture(GL_RGBA16F, bloomW[i], bloomH[i]);
    }
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

// draws a full screen triangle (the vertex shader makes the corners from gl_VertexID)
void drawFullscreen() {
    glBindVertexArray(skyVAO);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glBindVertexArray(0);
}

void postProcess() {
    WindowDimensions dim = myWindow.getWindowDimensions();
    // 1. resolve the multisampled image into the HDR texture
    glBindFramebuffer(GL_READ_FRAMEBUFFER, msFBO);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, hdrFBO);
    glBlitFramebuffer(0, 0, postW, postH, 0, 0, postW, postH, GL_COLOR_BUFFER_BIT, GL_NEAREST);

    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glDisable(GL_FRAMEBUFFER_SRGB);   // intermediate float buffers: no gamma conversion
    if (bloomOn) {
        // 2. bloom: downsample the bright parts into smaller and smaller textures ...
        glBindFramebuffer(GL_FRAMEBUFFER, bloomFBO);
        bloomDownShader.useShaderProgram();
        GLuint p = bloomDownShader.shaderProgram;
        glUniform1i(glGetUniformLocation(p, "srcTexture"), 0);
        glUniform1f(glGetUniformLocation(p, "threshold"), 0.9f);
        glActiveTexture(GL_TEXTURE0);
        for (int i = 0; i < BLOOM_MIPS; i++) {
            GLuint src = i == 0 ? hdrTex : bloomTex[i - 1];
            int sw = i == 0 ? postW : bloomW[i - 1], sh = i == 0 ? postH : bloomH[i - 1];
            glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, bloomTex[i], 0);
            glViewport(0, 0, bloomW[i], bloomH[i]);
            glUniform2f(glGetUniformLocation(p, "srcTexel"), 1.0f / sw, 1.0f / sh);
            glUniform1i(glGetUniformLocation(p, "firstPass"), i == 0);
            glBindTexture(GL_TEXTURE_2D, src);
            drawFullscreen();
        }
        // ... then upsample back and add every level to the bigger one (wide + soft glow)
        bloomUpShader.useShaderProgram();
        p = bloomUpShader.shaderProgram;
        glUniform1i(glGetUniformLocation(p, "srcTexture"), 0);
        glUniform1f(glGetUniformLocation(p, "radius"), 1.0f);
        glEnable(GL_BLEND);
        glBlendFunc(GL_ONE, GL_ONE);
        for (int i = BLOOM_MIPS - 1; i > 0; i--) {
            glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, bloomTex[i - 1], 0);
            glViewport(0, 0, bloomW[i - 1], bloomH[i - 1]);
            glUniform2f(glGetUniformLocation(p, "srcTexel"), 1.0f / bloomW[i], 1.0f / bloomH[i]);
            glBindTexture(GL_TEXTURE_2D, bloomTex[i]);
            drawFullscreen();
        }
        glDisable(GL_BLEND);
    }

    // 3. composite to the window: HDR + bloom, tone mapping, vignette, aberration, grain
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glEnable(GL_FRAMEBUFFER_SRGB);    // the window framebuffer does the gamma correction
    glViewport(0, 0, dim.width, dim.height);
    compositeShader.useShaderProgram();
    GLuint p = compositeShader.shaderProgram;
    glUniform1i(glGetUniformLocation(p, "hdrTexture"), 0);
    glUniform1i(glGetUniformLocation(p, "bloomTexture"), 1);
    glUniform1i(glGetUniformLocation(p, "bloomOn"), bloomOn);
    glUniform1f(glGetUniformLocation(p, "bloomStrength"), 0.55f);
    glUniform1i(glGetUniformLocation(p, "filmOn"), filmOn);
    glUniform1f(glGetUniformLocation(p, "exposure"), 2.2f);
    glUniform1f(glGetUniformLocation(p, "time"), simTime);
    glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, hdrTex);
    glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D, bloomTex[0]);
    drawFullscreen();
    glActiveTexture(GL_TEXTURE0);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_CULL_FACE);
}

void renderScene() {
    WindowDimensions dim = myWindow.getWindowDimensions();
    float aspect = (float)dim.width / (float)glm::max(1, dim.height);
    projection = glm::perspective(glm::radians(fov), aspect, 0.1f, 320.0f);
    view = myCamera.getViewMatrix();
    lightSpaceMatrix = computeLightSpaceMatrix();
    buildLightLists();

    // ------------------------------------------------ 1. shadow map pass (from the moon)
    if (shadowsOn && moonOn) {
        currentPass = PASS_DEPTH;
        depthShader.useShaderProgram();
        glUniformMatrix4fv(depthLightLoc, 1, GL_FALSE, glm::value_ptr(lightSpaceMatrix));
        glViewport(0, 0, SHADOW_SIZE, SHADOW_SIZE);
        glBindFramebuffer(GL_FRAMEBUFFER, shadowFBO);
        glClear(GL_DEPTH_BUFFER_BIT);
        glDisable(GL_CULL_FACE); // thin objects (signs, papers) need both faces
        drawWorld();
        glEnable(GL_CULL_FACE);
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
    }

    // ------------------------------------------------ 2. colour pass (into the HDR multisampled framebuffer)
    if (postW != dim.width || postH != dim.height) createPostTargets(dim.width, dim.height);
    glBindFramebuffer(GL_FRAMEBUFFER, msFBO);
    glViewport(0, 0, dim.width, dim.height);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    drawSky();

    currentPass = PASS_COLOR;
    setFrameUniforms();
    if (viewMode == VIEW_WIREFRAME) glPolygonMode(GL_FRONT_AND_BACK, GL_LINE);
    if (viewMode == VIEW_POINTS) glPolygonMode(GL_FRONT_AND_BACK, GL_POINT);
    drawWorld();
    drawHologram();
    glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
    drawRain();
    // ------------------------------------------------ 3. first person hands (on top of everything)
    if (viewMode == VIEW_WIREFRAME) glPolygonMode(GL_FRONT_AND_BACK, GL_LINE);
    if (viewMode == VIEW_POINTS) glPolygonMode(GL_FRONT_AND_BACK, GL_POINT);
    drawHands();
    glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
    // ------------------------------------------------ 4. post processing -> window
    postProcess();
}

void updateTitle(float fps) {
    std::ostringstream ss;
    ss << "NEON RAIN | " << (flyMode ? "FLY" : "WALK") << (tourOn ? " | TOUR" : "")
       << " | rain " << (rainOn ? "on" : "off") << " fog " << (fogOn ? "on" : "off")
       << " wind " << (windOn ? "on" : "off") << " | " << (int)fps << " fps | F1 help";
    glfwSetWindowTitle(myWindow.getWindow(), ss.str().c_str());
}

void saveScreenshot(const std::string& file) {
    WindowDimensions d = myWindow.getWindowDimensions();
    std::vector<unsigned char> px(d.width * d.height * 3);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadBuffer(GL_BACK);
    glReadPixels(0, 0, d.width, d.height, GL_BGR, GL_UNSIGNED_BYTE, px.data());
    int rowSize = (d.width * 3 + 3) & ~3;
    int dataSize = rowSize * d.height;
    unsigned char header[54] = {'B', 'M'};
    auto put32 = [&](int off, int v) { for (int i = 0; i < 4; i++) header[off + i] = (unsigned char)((v >> (8 * i)) & 255); };
    put32(2, 54 + dataSize); put32(10, 54); put32(14, 40); put32(18, d.width); put32(22, d.height);
    header[26] = 1; header[28] = 24; put32(34, dataSize);
    std::ofstream out(file, std::ios::binary);
    out.write((char*)header, 54);
    std::vector<unsigned char> pad(rowSize - d.width * 3, 0);
    for (int y = 0; y < d.height; y++) {
        out.write((char*)&px[y * d.width * 3], d.width * 3);
        if (!pad.empty()) out.write((char*)pad.data(), pad.size());
    }
    std::cout << "Saved " << file << std::endl;
}

// =====================================================================================
//  initialisation (structure of the starter project kept)
// =====================================================================================
void initOpenGLWindow() {
    myWindow.Create(1280, 720, "NEON RAIN - OpenGL cyberpunk mini game");
}

void setWindowCallbacks() {
    glfwSetFramebufferSizeCallback(myWindow.getWindow(), framebufferResizeCallback);
    glfwSetKeyCallback(myWindow.getWindow(), keyboardCallback);
    glfwSetCursorPosCallback(myWindow.getWindow(), mouseCallback);
    glfwSetScrollCallback(myWindow.getWindow(), scrollCallback);
    glfwSetInputMode(myWindow.getWindow(), GLFW_CURSOR, GLFW_CURSOR_DISABLED);
}

void initOpenGLState() {
    glClearColor(0.02f, 0.01f, 0.04f, 1.0f);
    glViewport(0, 0, myWindow.getWindowDimensions().width, myWindow.getWindowDimensions().height);
    glEnable(GL_FRAMEBUFFER_SRGB);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LESS);
    glEnable(GL_CULL_FACE);
    glCullFace(GL_BACK);
    glFrontFace(GL_CCW);
    glPointSize(3.0f);
    glGenVertexArrays(1, &skyVAO);
}

void initModels() {
    koi.LoadModel("models/koi/koi.obj");
    loadTextures();
    buildCity();
    rain.init(RAIN_DROPS);
}

void initShaders() {
    sceneShader.loadShader("shaders/scene.vert", "shaders/scene.frag");
    depthShader.loadShader("shaders/depth.vert", "shaders/depth.frag");
    skyShader.loadShader("shaders/sky.vert", "shaders/sky.frag");
    rainShader.loadShader("shaders/rain.vert", "shaders/rain.frag");
    bloomDownShader.loadShader("shaders/post.vert", "shaders/bloom_down.frag");
    bloomUpShader.loadShader("shaders/post.vert", "shaders/bloom_up.frag");
    compositeShader.loadShader("shaders/post.vert", "shaders/composite.frag");
}

void initUniforms() {
    sceneShader.useShaderProgram();
    GLuint p = sceneShader.shaderProgram;
    U.model = loc(sceneShader, "model");
    U.normalMatrix = loc(sceneShader, "normalMatrix");
    U.uvScale = loc(sceneShader, "uvScale");
    U.uvOffset = loc(sceneShader, "uvOffset");
    U.matColor = loc(sceneShader, "matColor");
    U.specStrength = loc(sceneShader, "specStrength");
    U.shininess = loc(sceneShader, "shininess");
    U.emissiveColor = loc(sceneShader, "emissiveColor");
    U.alpha = loc(sceneShader, "alpha");
    U.alphaTest = loc(sceneShader, "alphaTest");
    U.wetFactor = loc(sceneShader, "wetFactor");
    U.objectMode = loc(sceneShader, "objectMode");
    U.bendAmp = loc(sceneShader, "bendAmp");
    U.bendFreq = loc(sceneShader, "bendFreq");
    U.bendPhase = loc(sceneShader, "bendPhase");
    U.glitch = loc(sceneShader, "glitch");
    // fixed texture units
    glUniform1i(glGetUniformLocation(p, "diffuseTexture"), 0);
    glUniform1i(glGetUniformLocation(p, "specularTexture"), 1);
    glUniform1i(glGetUniformLocation(p, "emissionTexture"), 2);
    glUniform1i(glGetUniformLocation(p, "shadowMap"), 3);

    depthModelLoc = loc(depthShader, "model");
    depthLightLoc = loc(depthShader, "lightSpaceMatrix");
    depthBendAmp = loc(depthShader, "bendAmp");
    depthBendFreq = loc(depthShader, "bendFreq");
    depthBendPhase = loc(depthShader, "bendPhase");
}

void cleanup() {
    rain.cleanup();
    destroyPostTargets();
    glDeleteTextures(1, &shadowTex);
    glDeleteFramebuffers(1, &shadowFBO);
    glDeleteVertexArrays(1, &skyVAO);
    myWindow.Delete();
}

// command line: --shot file.bmp [--frames N] [--keys RFV..] [--cam x y z tx ty tz] [--time T]
void parseArgs(int argc, const char* argv[], std::string& keys, bool& camSet, glm::vec3& camP, glm::vec3& camT, float& startTime) {
    for (int i = 1; i < argc; i++) {
        std::string a = argv[i];
        if (a == "--shot" && i + 1 < argc) { shotFile = argv[++i]; if (!shotFrames) shotFrames = 30; }
        else if (a == "--frames" && i + 1 < argc) shotFrames = atoi(argv[++i]);
        else if (a == "--keys" && i + 1 < argc) keys = argv[++i];
        else if (a == "--time" && i + 1 < argc) startTime = (float)atof(argv[++i]);
        else if (a == "--handspeed" && i + 1 < argc) forcedHandSpeed = (float)atof(argv[++i]);
        else if (a == "--cam" && i + 6 < argc) {
            camSet = true;
            camP = glm::vec3((float)atof(argv[i + 1]), (float)atof(argv[i + 2]), (float)atof(argv[i + 3]));
            camT = glm::vec3((float)atof(argv[i + 4]), (float)atof(argv[i + 5]), (float)atof(argv[i + 6]));
            i += 6;
        }
    }
}

int main(int argc, const char * argv[]) {

    std::string keys; bool camSet = false; glm::vec3 camP(0.0f), camT(0.0f); float startTime = 0.0f;
    parseArgs(argc, argv, keys, camSet, camP, camT, startTime);

    try {
        initOpenGLWindow();
    } catch (const std::exception& e) {
        std::cerr << e.what() << std::endl;
        return EXIT_FAILURE;
    }

    initOpenGLState();
    initModels();
    initShaders();
    initUniforms();
    initShadowMap();
    setWindowCallbacks();
    resetPlayer();
    printHelp();

    // scripted start (screenshots for the documentation)
    for (char k : keys) {
        if (k >= 'a' && k <= 'z') k = (char)(k - 'a' + 'A');
        handleToggleKey((int)k);
    }
    rainIntensity = rainOn ? 1.0f : 0.0f;
    wetness = rainOn ? 1.0f : 0.0f;
    simTime = startTime;
    if (camSet) { flyMode = true; playerFeet = camP - glm::vec3(0, EYE_HEIGHT, 0); myCamera.lookAt(camP, camT); }

    glCheckError();
    double lastTime = glfwGetTime();
    double titleTimer = 0.0;
    int frames = 0, fpsFrames = 0;
    // application loop
    while (!glfwWindowShouldClose(myWindow.getWindow())) {
        double now = glfwGetTime();
        float realDt = (float)(now - lastTime);
        lastTime = now;
        float dt = shotFile.empty() ? glm::min(realDt, 0.05f) : 1.0f / 30.0f; // fixed step in screenshot mode
        if (!paused) simTime += dt;

        if (!(camSet && !shotFile.empty())) processMovement(dt);
        updateWorld(dt);
        renderScene();

        fpsFrames++;
        titleTimer += realDt;
        if (titleTimer > 0.5) { updateTitle(fpsFrames / (float)titleTimer); titleTimer = 0.0; fpsFrames = 0; }

        if (!shotFile.empty() && ++frames >= shotFrames) {
            saveScreenshot(shotFile);
            break;
        }

        glfwPollEvents();
        glfwSwapBuffers(myWindow.getWindow());

        glCheckError();
    }

    cleanup();

    return EXIT_SUCCESS;
}
