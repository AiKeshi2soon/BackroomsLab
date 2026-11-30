#define NOMINMAX
#include "minimap.h"

#include <glm/gtc/matrix_transform.hpp>
#include <vector>
#include <cmath>

namespace {

struct MiniVertex
{
    glm::vec2 p;
    glm::vec4 c;
};

void pushMiniQuad(std::vector<MiniVertex>& v, glm::vec2 a, glm::vec2 b, glm::vec2 c, glm::vec2 d, glm::vec4 col)
{
    v.push_back({ a, col });
    v.push_back({ b, col });
    v.push_back({ c, col });
    v.push_back({ a, col });
    v.push_back({ c, col });
    v.push_back({ d, col });
}

} // namespace

void Minimap::build(const Maze& m)
{
    std::vector<MiniVertex> v;

    const float S = MM_SIZE;

    // ---- background quad + border (pixel space) ----
    pushMiniQuad(v, {0, 0}, {S, 0}, {S, S}, {0, S}, { 0.035f, 0.035f, 0.025f, 0.55f });
    float b = 2.0f;   // border thickness in px
    glm::vec4 bcol(0.85f, 0.80f, 0.62f, 0.90f);
    pushMiniQuad(v, {0, 0}, {S, 0}, {S, b}, {0, b}, bcol);
    pushMiniQuad(v, {0, S - b}, {S, S - b}, {S, S}, {0, S}, bcol);
    pushMiniQuad(v, {0, 0}, {b, 0}, {b, S}, {0, S}, bcol);
    pushMiniQuad(v, {S - b, 0}, {S, 0}, {S, S}, {S - b, S}, bcol);
    bgCount = (int)v.size();

    // ---- world space: open cells / solid blocks / fixture dots ----
    float cs = m.cellSize;
    for (int j = 0; j < m.H; ++j)
        for (int i = 0; i < m.W; ++i)
        {
            float x0 = i * cs, x1 = x0 + cs, z0 = j * cs, z1 = z0 + cs;
            if (m.isOpen(i, j))
                pushMiniQuad(v, {x0, z0}, {x1, z0}, {x1, z1}, {x0, z1}, { 0.52f, 0.45f, 0.27f, 0.80f });
            else
                pushMiniQuad(v, {x0, z0}, {x1, z0}, {x1, z1}, {x0, z1}, { 0.30f, 0.27f, 0.21f, 0.90f });
        }

    worldCount = (int)v.size();

    // ---- player circle at origin (local space, radius 1) ----
    const int seg = 12;
    for (int k = 0; k < seg; ++k)
    {
        float a0 = (float)k / seg * 6.2831853f;
        float a1 = (float)(k + 1) / seg * 6.2831853f;
        glm::vec2 p0(cos(a0), sin(a0));
        glm::vec2 p1(cos(a1), sin(a1));
        pushMiniQuad(v, {0, 0}, p0, p1, p1, { 0.95f, 0.95f, 0.95f, 1.0f });
    }
    playerCount = (int)v.size() - worldCount;

    // ---- heading quad: from (0,0) to (0,3), width 1, centred on +Y ----
    pushMiniQuad(v, { -0.5f, 0.0f }, { 0.5f, 0.0f }, { 0.5f, 3.0f }, { -0.5f, 3.0f }, { 0.9f, 0.9f, 0.9f, 0.9f });
    headingCount = (int)v.size() - worldCount - playerCount;

    glGenVertexArrays(1, &vao);
    glGenBuffers(1, &vbo);
    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, v.size() * sizeof(MiniVertex), v.data(), GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(MiniVertex), (void*)offsetof(MiniVertex, p));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, sizeof(MiniVertex), (void*)offsetof(MiniVertex, c));
    glBindVertexArray(0);

    // world -> pixel mapping
    glm::vec2 mn = m.boundsMin(), mx = m.boundsMax();
    float bw = mx.x - mn.x, bh = mx.y - mn.y;
    float pad = 6.0f;
    scale = (S - 2.0f * pad) / (std::max)(bw, bh);
    mapOffset = glm::vec2(pad - mn.x * scale, pad - mn.y * scale);
}

void Minimap::draw(const Maze& m, Shader& s, const glm::vec3& camPos, const glm::vec3& camFront,
                   const std::vector<glm::vec2>& fixtures, int fbW, int fbH)
{
    (void)m;
    const float S = MM_SIZE;
    int margin = 14;

    glViewport(fbW - (int)S - margin, fbH - (int)S - margin, (int)S, (int)S);
    glDisable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    s.use();
    glm::mat4 ortho = glm::ortho(0.0f, S, 0.0f, S);
    glm::mat4 world = ortho * glm::scale(glm::translate(glm::mat4(1.0f), glm::vec3(mapOffset.x, mapOffset.y, 0.0f)), glm::vec3(scale));

    glBindVertexArray(vao);

    // background + border (pixel space)
    s.setMat4("uMVP", ortho);
    glDrawArrays(GL_TRIANGLES, 0, bgCount);

    // cells (world space) + fixture dots drawn dynamically
    s.setMat4("uMVP", world);
    glDrawArrays(GL_TRIANGLES, bgCount, worldCount - bgCount);

    // fixture dots: small squares at fixture positions (drawn with per-position model)
    float d = 0.45f;
    for (auto& f : fixtures)
    {
        glm::mat4 mdl = ortho * glm::scale(glm::translate(glm::mat4(1.0f), glm::vec3(mapOffset.x + f.x * scale, mapOffset.y + f.y * scale, 0.0f)), glm::vec3(d * scale));
        s.setMat4("uMVP", mdl);
        // reuse the player circle geometry (drawn as unit circle)
        glDrawArrays(GL_TRIANGLES, worldCount, playerCount);
    }

    // player dot
    {
        float r = 0.9f;   // world-units radius of the dot
        glm::mat4 mdl = ortho * glm::scale(glm::translate(glm::mat4(1.0f), glm::vec3(mapOffset.x + camPos.x * scale, mapOffset.y + camPos.z * scale, 0.0f)), glm::vec3(r * scale));
        s.setMat4("uMVP", mdl);
        glDrawArrays(GL_TRIANGLES, worldCount, playerCount);
    }

    // heading tick
    {
        glm::vec2 fr = glm::normalize(glm::vec2(camFront.x, camFront.z) + glm::vec2(1e-6f));
        float ang = std::atan2(-fr.x, fr.y);
        glm::mat4 mdl = glm::translate(glm::mat4(1.0f), glm::vec3(mapOffset.x + camPos.x * scale, mapOffset.y + camPos.z * scale, 0.0f));
        mdl = ortho * glm::rotate(mdl, ang, glm::vec3(0.0f, 0.0f, 1.0f)) * glm::scale(glm::mat4(1.0f), glm::vec3(scale));
        s.setMat4("uMVP", mdl);
        glDrawArrays(GL_TRIANGLES, worldCount + playerCount, headingCount);
    }

    glBindVertexArray(0);
    glDisable(GL_BLEND);
    glEnable(GL_DEPTH_TEST);
}
