#include "render/Renderer.h"

#include <android/log.h>

#include <cmath>
#include <string>
#include <vector>

namespace {

constexpr char kVertexShader[] = R"(#version 300 es
layout(location = 0) in vec3 aPosition;
layout(location = 1) in vec3 aNormal;
uniform mat4 uViewProj;
uniform mat4 uModel;
out vec3 vWorld;
out vec3 vNormal;
void main() {
    vec4 world = uModel * vec4(aPosition, 1.0);
    vWorld = world.xyz;
    vNormal = mat3(uModel) * aNormal;
    gl_Position = uViewProj * world;
}
)";

constexpr char kFragmentShader[] = R"(#version 300 es
precision mediump float;
in vec3 vWorld;
in vec3 vNormal;
uniform vec3 uColor;
uniform vec3 uCameraPosition;
uniform vec3 uFogColor;
uniform float uFogDensity;
out vec4 fragColor;
void main() {
    vec3 n = normalize(vNormal);
    float light = 0.35 + 0.65 * max(dot(n, normalize(vec3(0.4, 1.0, 0.3))), 0.0);
    float distance = length(vWorld - uCameraPosition);
    float fog = clamp(1.0 - exp(-pow(distance * uFogDensity, 2.0)), 0.0, 1.0);
    fragColor = vec4(mix(uColor * light, uFogColor, fog), 1.0);
}
)";

GLuint compileShader(GLenum type, const char* source) {
    GLuint shader = glCreateShader(type);
    glShaderSource(shader, 1, &source, nullptr);
    glCompileShader(shader);
    GLint ok = GL_FALSE;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
    if (ok != GL_TRUE) {
        char log[512];
        glGetShaderInfoLog(shader, sizeof(log), nullptr, log);
        __android_log_print(ANDROID_LOG_ERROR, "OculusGame", "Shader error: %s", log);
        glDeleteShader(shader);
        return 0;
    }
    return shader;
}

// Единичный куб с нормалями: центр в начале координат, ребро 1. Размер задаётся матрицей модели.
std::vector<float> makeUnitCube() {
    struct Face { Vec3 normal, u, v; };
    const Face faces[] = {
        {{1, 0, 0}, {0, 0, 1}, {0, 1, 0}},
        {{-1, 0, 0}, {0, 0, 1}, {0, 1, 0}},
        {{0, 1, 0}, {1, 0, 0}, {0, 0, 1}},
        {{0, -1, 0}, {1, 0, 0}, {0, 0, 1}},
        {{0, 0, 1}, {1, 0, 0}, {0, 1, 0}},
        {{0, 0, -1}, {1, 0, 0}, {0, 1, 0}},
    };
    const float corners[6][2] = {{-1, -1}, {1, -1}, {1, 1}, {-1, -1}, {1, 1}, {-1, 1}};

    std::vector<float> data;
    for (const Face& f : faces) {
        for (const auto& c : corners) {
            const Vec3 p = f.normal * 0.5f + f.u * (c[0] * 0.5f) + f.v * (c[1] * 0.5f);
            data.insert(data.end(), {p.x, p.y, p.z, f.normal.x, f.normal.y, f.normal.z});
        }
    }
    return data;
}

// Плечо привязано к повороту головы (yaw), иначе руки едут за головой при повороте.
Vec3 shoulderPosition(const Vec3& head, float yaw, float side) {
    const float offsetX = 0.2f * side;
    const float c = std::cos(yaw);
    const float s = std::sin(yaw);
    return {head.x + offsetX * c, head.y - 0.35f, head.z - offsetX * s};
}

Vec3 itemColor(const std::string& id) {
    if (id == "scary_mask") return {0.6f, 0.05f, 0.05f};
    if (id == "golden_hands") return {1.0f, 0.8f, 0.2f};
    if (id == "lava_aura") return {1.0f, 0.35f, 0.05f};
    if (id == "top_hat") return {0.05f, 0.05f, 0.05f};
    if (id == "skeleton_skin") return {0.9f, 0.9f, 0.8f};
    return {1.0f, 1.0f, 1.0f};
}

// Растровый шрифт 5x7: '#' — пиксель, строки сверху вниз.
struct Glyph {
    char c;
    const char* rows[7];
};

constexpr Glyph kGlyphs[] = {
    {'A', {".###.", "#...#", "#...#", "#####", "#...#", "#...#", "#...#"}},
    {'B', {"####.", "#...#", "#...#", "####.", "#...#", "#...#", "####."}},
    {'C', {".####", "#....", "#....", "#....", "#....", "#....", ".####"}},
    {'D', {"####.", "#...#", "#...#", "#...#", "#...#", "#...#", "####."}},
    {'E', {"#####", "#....", "#....", "####.", "#....", "#....", "#####"}},
    {'F', {"#####", "#....", "#....", "####.", "#....", "#....", "#...."}},
    {'G', {".####", "#....", "#....", "#.###", "#...#", "#...#", ".####"}},
    {'H', {"#...#", "#...#", "#...#", "#####", "#...#", "#...#", "#...#"}},
    {'I', {"#####", "..#..", "..#..", "..#..", "..#..", "..#..", "#####"}},
    {'J', {"..###", "...#.", "...#.", "...#.", "...#.", "#..#.", ".##.."}},
    {'K', {"#...#", "#..#.", "#.#..", "##...", "#.#..", "#..#.", "#...#"}},
    {'L', {"#....", "#....", "#....", "#....", "#....", "#....", "#####"}},
    {'M', {"#...#", "##.##", "#.#.#", "#.#.#", "#...#", "#...#", "#...#"}},
    {'N', {"#...#", "##..#", "#.#.#", "#..##", "#...#", "#...#", "#...#"}},
    {'O', {".###.", "#...#", "#...#", "#...#", "#...#", "#...#", ".###."}},
    {'P', {"####.", "#...#", "#...#", "####.", "#....", "#....", "#...."}},
    {'Q', {".###.", "#...#", "#...#", "#...#", "#.#.#", "#..#.", ".##.#"}},
    {'R', {"####.", "#...#", "#...#", "####.", "#.#..", "#..#.", "#...#"}},
    {'S', {".####", "#....", "#....", ".###.", "....#", "....#", "####."}},
    {'T', {"#####", "..#..", "..#..", "..#..", "..#..", "..#..", "..#.."}},
    {'U', {"#...#", "#...#", "#...#", "#...#", "#...#", "#...#", ".###."}},
    {'V', {"#...#", "#...#", "#...#", "#...#", "#...#", ".#.#.", "..#.."}},
    {'W', {"#...#", "#...#", "#...#", "#.#.#", "#.#.#", "#.#.#", ".#.#."}},
    {'X', {"#...#", "#...#", ".#.#.", "..#..", ".#.#.", "#...#", "#...#"}},
    {'Y', {"#...#", "#...#", ".#.#.", "..#..", "..#..", "..#..", "..#.."}},
    {'Z', {"#####", "....#", "...#.", "..#..", ".#...", "#....", "#####"}},
    {'0', {".###.", "#...#", "#..##", "#.#.#", "##..#", "#...#", ".###."}},
    {'1', {"..#..", ".##..", "..#..", "..#..", "..#..", "..#..", ".###."}},
    {'2', {".###.", "#...#", "....#", "...#.", "..#..", ".#...", "#####"}},
    {'3', {"####.", "....#", "....#", ".###.", "....#", "....#", "####."}},
    {'4', {"...#.", "..##.", ".#.#.", "#..#.", "#####", "...#.", "...#."}},
    {'5', {"#####", "#....", "####.", "....#", "....#", "#...#", ".###."}},
    {'6', {"..##.", ".#...", "#....", "####.", "#...#", "#...#", ".###."}},
    {'7', {"#####", "....#", "...#.", "..#..", ".#...", ".#...", ".#..."}},
    {'8', {".###.", "#...#", "#...#", ".###.", "#...#", "#...#", ".###."}},
    {'9', {".###.", "#...#", "#...#", ".####", "....#", "...#.", ".##.."}},
    {'-', {".....", ".....", ".....", "#####", ".....", ".....", "....."}},
    {':', {".....", "..#..", "..#..", ".....", "..#..", "..#..", "....."}},
    {'.', {".....", ".....", ".....", ".....", ".....", ".##..", ".##.."}},
};

constexpr float kButtonPixel = 0.004f;
constexpr float kTitlePixel = 0.006f;

const Glyph* findGlyph(char c) {
    for (const Glyph& glyph : kGlyphs) {
        if (glyph.c == c) return &glyph;
    }
    return nullptr;
}

// Сфера радиуса 1; руки и предплечья получаются растягиванием этой сферы.
std::vector<float> makeUnitSphere() {
    constexpr int stacks = 8;
    constexpr int slices = 12;
    constexpr float kPi = 3.14159265f;

    auto point = [](int stack, int slice) {
        const float phi = kPi * stack / stacks;
        const float theta = 2.0f * kPi * slice / slices;
        return Vec3{std::sin(phi) * std::cos(theta), std::cos(phi), std::sin(phi) * std::sin(theta)};
    };
    auto push = [](std::vector<float>& data, const Vec3& p) {
        data.insert(data.end(), {p.x, p.y, p.z, p.x, p.y, p.z});
    };

    std::vector<float> data;
    for (int s = 0; s < stacks; ++s) {
        for (int l = 0; l < slices; ++l) {
            const Vec3 a = point(s, l), b = point(s + 1, l), c = point(s + 1, l + 1), d = point(s, l + 1);
            push(data, a); push(data, b); push(data, c);
            push(data, a); push(data, c); push(data, d);
        }
    }
    return data;
}

}  // namespace

bool Renderer::init() {
    const GLuint vs = compileShader(GL_VERTEX_SHADER, kVertexShader);
    const GLuint fs = compileShader(GL_FRAGMENT_SHADER, kFragmentShader);
    if (vs == 0 || fs == 0) return false;

    program_ = glCreateProgram();
    glAttachShader(program_, vs);
    glAttachShader(program_, fs);
    glLinkProgram(program_);
    glDeleteShader(vs);
    glDeleteShader(fs);

    GLint linked = GL_FALSE;
    glGetProgramiv(program_, GL_LINK_STATUS, &linked);
    if (linked != GL_TRUE) return false;

    uViewProj_ = glGetUniformLocation(program_, "uViewProj");
    uModel_ = glGetUniformLocation(program_, "uModel");
    uColor_ = glGetUniformLocation(program_, "uColor");
    uCameraPosition_ = glGetUniformLocation(program_, "uCameraPosition");
    uFogColor_ = glGetUniformLocation(program_, "uFogColor");
    uFogDensity_ = glGetUniformLocation(program_, "uFogDensity");

    std::vector<float> mesh = makeUnitCube();
    cubeVertexCount_ = static_cast<GLsizei>(mesh.size() / 6);
    const std::vector<float> sphere = makeUnitSphere();
    sphereVertexCount_ = static_cast<GLsizei>(sphere.size() / 6);
    mesh.insert(mesh.end(), sphere.begin(), sphere.end());

    glGenVertexArrays(1, &vao_);
    glGenBuffers(1, &vbo_);
    glBindVertexArray(vao_);
    glBindBuffer(GL_ARRAY_BUFFER, vbo_);
    glBufferData(GL_ARRAY_BUFFER, mesh.size() * sizeof(float), mesh.data(), GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), nullptr);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float),
                          reinterpret_cast<const void*>(3 * sizeof(float)));

    glGenFramebuffers(1, &fbo_);
    glGenRenderbuffers(1, &depth_);
    glEnable(GL_DEPTH_TEST);
    return true;
}

void Renderer::shutdown() {
    glDeleteRenderbuffers(1, &depth_);
    glDeleteFramebuffers(1, &fbo_);
    glDeleteBuffers(1, &vbo_);
    glDeleteVertexArrays(1, &vao_);
    glDeleteProgram(program_);
}

void Renderer::renderEye(GLuint colorTexture, int width, int height,
                         const float* viewProj, const Vec3& cameraPosition, float cameraYaw, const Game& game) {
    if (width != depthWidth_ || height != depthHeight_) {
        glBindRenderbuffer(GL_RENDERBUFFER, depth_);
        glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, width, height);
        depthWidth_ = width;
        depthHeight_ = height;
    }

    glBindFramebuffer(GL_FRAMEBUFFER, fbo_);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, colorTexture, 0);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, depth_);
    glViewport(0, 0, width, height);

    const bool horror = game.isHorrorTheme();
    const Vec3 sky = horror ? Vec3{0.03f, 0.03f, 0.04f} : Vec3{0.45f, 0.7f, 0.9f};
    glClearColor(sky.x, sky.y, sky.z, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    glUseProgram(program_);
    glBindVertexArray(vao_);
    glUniformMatrix4fv(uViewProj_, 1, GL_FALSE, viewProj);
    glUniform3f(uCameraPosition_, cameraPosition.x, cameraPosition.y, cameraPosition.z);
    glUniform3f(uFogColor_, sky.x, sky.y, sky.z);
    glUniform1f(uFogDensity_, horror ? 0.06f : 0.015f);

    for (const Box& box : game.colliders()) {
        const bool isFloor = box.max.y <= kFloorHeight + 0.01f;
        Vec3 color;
        if (horror) {
            color = isFloor ? Vec3{0.12f, 0.10f, 0.10f} : Vec3{0.25f, 0.22f, 0.20f};
        } else if (box.foliage) {
            color = Vec3{0.12f, 0.40f, 0.12f};
        } else {
            color = isFloor ? Vec3{0.30f, 0.55f, 0.25f} : Vec3{0.45f, 0.30f, 0.15f};
        }
        drawCube((box.min + box.max) * 0.5f, box.max - box.min, color);
    }

    if (const Box* screen = game.computerScreen()) {
        drawComputer(*screen, game);
    }


    for (const MonsterView& monster : game.monsters()) {
        Vec3 fur{0.25f, 0.18f, 0.12f};
        if (monster.state == MonsterState::Chase) fur = {0.55f, 0.08f, 0.05f};
        if (monster.state == MonsterState::Jumpscare) fur = {0.0f, 0.0f, 0.0f};
        const Vec3 base = monster.position;
        drawBlob(base + Vec3{0.0f, 0.55f, 0.0f}, 0.42f, fur);
        drawBlob(base + Vec3{0.0f, 1.25f, 0.0f}, 0.30f, fur);
        drawBlob(base + Vec3{0.0f, 1.55f, 0.05f}, 0.22f, {1.0f, 0.2f, 0.1f});
        drawLimb(base + Vec3{-0.35f, 1.1f, 0.0f}, base + Vec3{-0.5f, 0.1f, 0.0f}, 0.12f, fur);
        drawLimb(base + Vec3{0.35f, 1.1f, 0.0f}, base + Vec3{0.5f, 0.1f, 0.0f}, 0.12f, fur);
    }

    if (game.shopOpen()) {
        const std::vector<ShopItem>& items = game.shopItems();
        for (size_t i = 0; i < items.size(); ++i) {
            const Vec3 color = items[i].purchased ? itemColor(items[i].id) : itemColor(items[i].id) * 0.3f;
            drawCube(game.shopSlotPosition(i), {0.22f, 0.22f, 0.22f}, color);
        }
    }

    const Vec3 fur = game.handColor();
    const Vec3 touching{1.0f, 0.85f, 0.3f};
    const Vec3 leftShoulder = shoulderPosition(cameraPosition, cameraYaw, -1.0f);
    const Vec3 rightShoulder = shoulderPosition(cameraPosition, cameraYaw, 1.0f);
    drawLimb(leftShoulder, game.leftHandPosition(), 0.045f, fur);
    drawLimb(rightShoulder, game.rightHandPosition(), 0.045f, fur);
    drawBlob(game.leftHandPosition(), 0.065f, game.leftHandTouching() ? touching : fur);
    drawBlob(game.rightHandPosition(), 0.065f, game.rightHandTouching() ? touching : fur);

    glBindVertexArray(0);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

void Renderer::drawText(const std::string& text, const Vec3& origin, float pixel, const Vec3& color) {
    for (size_t i = 0; i < text.size(); ++i) {
        const Glyph* glyph = findGlyph(text[i]);
        if (!glyph) continue;
        const float left = origin.x + static_cast<float>(i) * 6.0f * pixel;
        for (int row = 0; row < 7; ++row) {
            for (int col = 0; col < 5; ++col) {
                if (glyph->rows[row][col] != '#') continue;
                drawCube({left + (col + 0.5f) * pixel, origin.y + (6 - row + 0.5f) * pixel, origin.z},
                         {pixel * 0.9f, pixel * 0.9f, 0.002f}, color);
            }
        }
    }
}

// Экран рисуется на грани, обращённой к игроку (max.z): кнопки и текст лежат на ней.
void Renderer::drawComputer(const Box& screen, const Game& game) {
    const Vec3 origin = screen.min;
    const float faceZ = screen.max.z + 0.002f;
    drawCube((screen.min + screen.max) * 0.5f, screen.max - screen.min, {0.2f, 1.0f, 0.35f});
    for (const ComputerButton& button : game.computerButtons()) {
        const Vec3 fill = button.active ? Vec3{0.1f, 0.6f, 0.25f} : Vec3{0.05f, 0.2f, 0.1f};
        drawCube({origin.x + button.x + button.w * 0.5f, origin.y + button.y + button.h * 0.5f, faceZ},
                 {button.w, button.h, 0.004f}, fill);
        drawText(button.label, {origin.x + button.x + 0.008f, origin.y + button.y + button.h * 0.5f - 3.5f * kButtonPixel, faceZ + 0.003f},
                 kButtonPixel, {1.0f, 1.0f, 1.0f});
    }
    if (game.computerTab() == ComputerTab::Name) {
        drawText("NAME: " + game.playerName(), {origin.x + 0.03f, origin.y + 0.3f, faceZ + 0.003f},
                 kTitlePixel, {1.0f, 1.0f, 1.0f});
    }
}

void Renderer::drawMesh(GLint first, GLsizei count, const float* model, const Vec3& color) {
    glUniformMatrix4fv(uModel_, 1, GL_FALSE, model);
    glUniform3f(uColor_, color.x, color.y, color.z);
    glDrawArrays(GL_TRIANGLES, first, count);
}

void Renderer::drawCube(const Vec3& center, const Vec3& size, const Vec3& color) {
    const float model[16] = {
        size.x, 0.0f, 0.0f, 0.0f,
        0.0f, size.y, 0.0f, 0.0f,
        0.0f, 0.0f, size.z, 0.0f,
        center.x, center.y, center.z, 1.0f,
    };
    drawMesh(0, cubeVertexCount_, model, color);
}

void Renderer::drawBlob(const Vec3& center, float radius, const Vec3& color) {
    const float model[16] = {
        radius, 0.0f, 0.0f, 0.0f,
        0.0f, radius, 0.0f, 0.0f,
        0.0f, 0.0f, radius, 0.0f,
        center.x, center.y, center.z, 1.0f,
    };
    drawMesh(cubeVertexCount_, sphereVertexCount_, model, color);
}

// Капсула-предплечье от плеча до кисти: сфера, растянутая вдоль направления.
void Renderer::drawLimb(const Vec3& from, const Vec3& to, float radius, const Vec3& color) {
    const Vec3 axis = (to - from).normalized();
    const Vec3 reference = std::fabs(axis.y) < 0.9f ? Vec3{0.0f, 1.0f, 0.0f} : Vec3{1.0f, 0.0f, 0.0f};
    const Vec3 side = axis.cross(reference).normalized();
    const Vec3 front = side.cross(axis);
    const Vec3 center = (from + to) * 0.5f;
    const float halfLength = from.distanceTo(to) * 0.5f + radius;
    const Vec3 sx = side * radius;
    const Vec3 sy = axis * halfLength;
    const Vec3 sz = front * radius;
    const float model[16] = {
        sx.x, sx.y, sx.z, 0.0f,
        sy.x, sy.y, sy.z, 0.0f,
        sz.x, sz.y, sz.z, 0.0f,
        center.x, center.y, center.z, 1.0f,
    };
    drawMesh(cubeVertexCount_, sphereVertexCount_, model, color);
}
