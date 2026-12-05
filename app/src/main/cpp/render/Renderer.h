#pragma once

#include <GLES3/gl32.h>

#include "game/Game.h"

class Renderer {
public:
    bool init();
    void shutdown();

    void renderEye(GLuint colorTexture, int width, int height,
                   const float* viewProj, const Vec3& cameraPosition, float cameraYaw, const Game& game);

private:
    void drawMesh(GLint first, GLsizei count, const float* model, const Vec3& color);
    void drawCube(const Vec3& center, const Vec3& size, const Vec3& color);
    void drawBlob(const Vec3& center, float radius, const Vec3& color);
    void drawLimb(const Vec3& from, const Vec3& to, float radius, const Vec3& color);
    void drawText(const std::string& text, const Vec3& origin, float pixel, const Vec3& color);
    void drawComputer(const Box& screen, const Game& game);

    GLuint program_ = 0;
    GLuint vao_ = 0;
    GLuint vbo_ = 0;
    GLuint fbo_ = 0;
    GLuint depth_ = 0;
    int depthWidth_ = 0;
    int depthHeight_ = 0;

    GLint uViewProj_ = -1;
    GLint uModel_ = -1;
    GLint uColor_ = -1;
    GLint uCameraPosition_ = -1;
    GLint uFogColor_ = -1;
    GLint uFogDensity_ = -1;
    GLsizei cubeVertexCount_ = 0;
    GLsizei sphereVertexCount_ = 0;
};
