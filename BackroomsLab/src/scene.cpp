#define NOMINMAX
#include "scene.h"

#include <glm/gtc/matrix_transform.hpp>
#include <cmath>
#include <algorithm>
#include <random>
#include <cstddef>

namespace {

struct Vertex
{
    glm::vec3 p;
    glm::vec3 n;
    float     m;   // material id
};

void pushQuad(std::vector<Vertex>& v,
              glm::vec3 a, glm::vec3 b, glm::vec3 c, glm::vec3 d,
              glm::vec3 hint, float mat)
{
    glm::vec3 n = glm::normalize(glm::cross(c - a, d - b));
    if (glm::dot(n, hint) < 0.0f) n = -n;
    v.push_back({ a, n, mat });
    v.push_back({ b, n, mat });
    v.push_back({ c, n, mat });
    v.push_back({ a, n, mat });
    v.push_back({ c, n, mat });
    v.push_back({ d, n, mat });
}

void pushBox(std::vector<Vertex>& v, glm::vec3 lo, glm::vec3 hi, float mat)
{
    // +X
    pushQuad(v, {hi.x, lo.y, lo.z}, {hi.x, hi.y, lo.z}, {hi.x, hi.y, hi.z}, {hi.x, lo.y, hi.z}, { 1,0,0}, mat);
    // -X
    pushQuad(v, {lo.x, lo.y, hi.z}, {lo.x, hi.y, hi.z}, {lo.x, hi.y, lo.z}, {lo.x, lo.y, lo.z}, {-1,0,0}, mat);
    // +Y
    pushQuad(v, {lo.x, hi.y, hi.z}, {hi.x, hi.y, hi.z}, {hi.x, hi.y, lo.z}, {lo.x, hi.y, lo.z}, {0, 1,0}, mat);
    // -Y
    pushQuad(v, {lo.x, lo.y, lo.z}, {hi.x, lo.y, lo.z}, {hi.x, lo.y, hi.z}, {lo.x, lo.y, hi.z}, {0,-1,0}, mat);
    // +Z
    pushQuad(v, {hi.x, lo.y, hi.z}, {hi.x, hi.y, hi.z}, {lo.x, hi.y, hi.z}, {lo.x, lo.y, hi.z}, {0,0, 1}, mat);
    // -Z
    pushQuad(v, {lo.x, lo.y, lo.z}, {lo.x, hi.y, lo.z}, {hi.x, hi.y, lo.z}, {hi.x, lo.y, lo.z}, {0,0,-1}, mat);
}

} // namespace

// forward declarations of the local geometry builders
static void buildWallsAndFloors(std::vector<Vertex>& v, const Maze& m);
static void buildFixtures(std::vector<Vertex>& v, Scene& s, const Maze& m);
static void buildProps(std::vector<Vertex>& v, Scene& s, const Maze& m);
static void buildFigure(Scene& s);

// ------------------------------------------------------------------ build

void Scene::build(const Maze& m, unsigned seed)
{
    std::vector<Vertex> verts;
    buildWallsAndFloors(verts, m);
    buildFixtures(verts, *this, m);
    buildProps(verts, *this, m);

    sceneCount = (int)verts.size();
    glGenVertexArrays(1, &sceneVAO);
    glGenBuffers(1, &sceneVBO);
    glBindVertexArray(sceneVAO);
    glBindBuffer(GL_ARRAY_BUFFER, sceneVBO);
    glBufferData(GL_ARRAY_BUFFER, verts.size() * sizeof(Vertex), verts.data(), GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, p));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, n));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 1, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, m));
    glBindVertexArray(0);

    buildFigure(*this);

    // lights / stains arrays (parallel with shader uniforms)
    lightPos.clear(); lightCol.clear(); lightFlicker.clear();
    for (size_t i = 0; i < fixtures.size() && lightPos.size() < MAX_LIGHTS; ++i)
    {
        glm::vec2 f = fixtures[i];
        float hy = m.floorY(f.x, f.y) + m.wallH - 0.30f;
        lightPos.push_back(glm::vec3(f.x, hy, f.y));
        lightCol.push_back(glm::vec3(1.8f, 1.65f, 1.3f));
        lightFlicker.push_back(1.0f);
    }
    // green CRT glow
    if (monitorPos != glm::vec2(0.0f))
    {
        lightPos.push_back(glm::vec3(monitorPos.x, m.floorY(monitorPos.x, monitorPos.y) + 1.0f, monitorPos.y));
        lightCol.push_back(glm::vec3(0.3f, 1.1f, 0.5f));
        lightFlicker.push_back(1.0f);
    }

    // faulty fluorescent light (random pick)
    if (!lightPos.empty())
    {
        std::mt19937 rng(seed);
        faultyLight = (int)(rng() % lightPos.size());
        fixtureFlicker.assign(fixtures.size(), 1.0f);
    }
    stains.clear();
    for (auto& d : m.deadEnds())
    {
        if (stains.size() >= 12) break;
        stains.push_back(m.cellCenter(d.x, d.y));
    }
}

// walls, floors, ceilings, ramp strips
static void buildWallsAndFloors(std::vector<Vertex>& v, const Maze& m)
{
    const float S = m.cellSize, WH = m.wallH, RH = m.rampHalf;

    for (int j = 0; j < m.H; ++j)
    {
        for (int i = 0; i < m.W; ++i)
        {
            if (!m.isOpen(i, j)) continue;
            float h  = (float)m.heightAt(i, j) * m.stepH;
            float x0 = (float)i * S, x1 = x0 + S;
            float z0 = (float)j * S, z1 = z0 + S;

            // floor + ceiling
            pushQuad(v, {x0,h,z0}, {x1,h,z0}, {x1,h,z1}, {x0,h,z1}, {0, 1,0}, 1);
            pushQuad(v, {x0,h+WH,z0}, {x1,h+WH,z0}, {x1,h+WH,z1}, {x0,h+WH,z1}, {0,-1,0}, 2);

            // +X wall (east), trimmed by neighbouring ramp strips
            if (m.isSolid(i + 1, j))
            {
                float zs = z0 + (m.rampAt(i, j, 0, -1) ? RH : 0.0f);
                float ze = z1 - (m.rampAt(i, j, 0,  1) ? RH : 0.0f);
                if (ze > zs)
                    pushQuad(v, {x1,h,zs}, {x1,h,ze}, {x1,h+WH,ze}, {x1,h+WH,zs}, {-1,0,0}, 0);
            }
            // -X wall
            if (m.isSolid(i - 1, j))
            {
                float zs = z0 + (m.rampAt(i, j, 0, -1) ? RH : 0.0f);
                float ze = z1 - (m.rampAt(i, j, 0,  1) ? RH : 0.0f);
                if (ze > zs)
                    pushQuad(v, {x0,h,ze}, {x0,h,zs}, {x0,h+WH,zs}, {x0,h+WH,ze}, { 1,0,0}, 0);
            }
            // +Z wall (north... here +z side), trimmed by x-ramp strips
            if (m.isSolid(i, j + 1))
            {
                float xs = x0 + (m.rampAt(i, j, -1, 0) ? RH : 0.0f);
                float xe = x1 - (m.rampAt(i, j,  1, 0) ? RH : 0.0f);
                if (xe > xs)
                    pushQuad(v, {xs,h,z1}, {xe,h,z1}, {xe,h+WH,z1}, {xs,h+WH,z1}, {0,0,-1}, 0);
            }
            // -Z wall
            if (m.isSolid(i, j - 1))
            {
                float xs = x0 + (m.rampAt(i, j, -1, 0) ? RH : 0.0f);
                float xe = x1 - (m.rampAt(i, j,  1, 0) ? RH : 0.0f);
                if (xe > xs)
                    pushQuad(v, {xe,h,z0}, {xs,h,z0}, {xs,h+WH,z0}, {xe,h+WH,z0}, {0,0, 1}, 0);
            }
        }
    }

    // ramp strips (floor slope + ceiling slope + two side walls)
    for (auto& rb : m.rampBoundaries())
    {
        glm::ivec2 a = rb.first, b = rb.second;
        float hA = (float)m.heightAt(a.x, a.y) * m.stepH;
        float hB = (float)m.heightAt(b.x, b.y) * m.stepH;

        if (b.y == a.y)   // ramp along +X
        {
            float x0 = (float)b.x * S;               // shared boundary
            float xa = x0 - RH, xb = x0 + RH;
            float z0 = (float)a.y * S, z1 = z0 + S;
            pushQuad(v, {xa,hA,z0}, {xb,hB,z0}, {xb,hB,z1}, {xa,hA,z1}, {0, 1,0}, 1);
            pushQuad(v, {xa,hA+WH,z0}, {xb,hB+WH,z0}, {xb,hB+WH,z1}, {xa,hA+WH,z1}, {0,-1,0}, 2);
            pushQuad(v, {xa,hA,z0}, {xb,hB,z0}, {xb,hB+WH,z0}, {xa,hA+WH,z0}, {0,0, 1}, 0); // z0 side, faces +z interior
            pushQuad(v, {xa,hA,z1}, {xb,hB,z1}, {xb,hB+WH,z1}, {xa,hA+WH,z1}, {0,0,-1}, 0); // z1 side
        }
        else              // ramp along +Z
        {
            float z0 = (float)b.y * S;
            float za = z0 - RH, zb = z0 + RH;
            float x0 = (float)a.x * S, x1 = x0 + S;
            pushQuad(v, {x0,hA,za}, {x1,hA,za}, {x1,hB,zb}, {x0,hB,zb}, {0, 1,0}, 1);
            pushQuad(v, {x0,hA+WH,za}, {x1,hA+WH,za}, {x1,hB+WH,zb}, {x0,hB+WH,zb}, {0,-1,0}, 2);
            pushQuad(v, {x0,hA,za}, {x0,hB,zb}, {x0,hB+WH,zb}, {x0,hA+WH,za}, { 1,0,0}, 0); // x0 side
            pushQuad(v, {x1,hA,za}, {x1,hB,zb}, {x1,hB+WH,zb}, {x1,hA+WH,za}, {-1,0,0}, 0); // x1 side
        }
    }
}

static void buildFixtures(std::vector<Vertex>& v, Scene& s, const Maze& m)
{
    const float S = m.cellSize;

    auto inRoom = [&](int i, int j) -> bool
    {
        for (auto& r : m.rooms)
            if (i >= r.x && i < r.x + 2 && j >= r.y && j < r.y + 2) return true;
        return false;
    };

    auto isDeadEnd = [&](int i, int j) -> bool
    {
        for (auto& d : m.deadEnds())
            if (d.x == i && d.y == j) return true;
        return false;
    };

    s.fixtures.clear();
    for (int j = 0; j < m.H; ++j)
        for (int i = 0; i < m.W; ++i)
        {
            if (!m.isOpen(i, j) || inRoom(i, j) || isDeadEnd(i, j)) continue;
            if ((i * 7 + j * 13) % 3 != 0) continue;   // roughly every third corridor cell

            glm::vec2 c = m.cellCenter(i, j);
            float hy = (float)m.heightAt(i, j) * m.stepH + m.wallH - 0.08f;

            bool horiz = m.isOpen(i - 1, j) || m.isOpen(i + 1, j);
            if (horiz)
                pushBox(v, {c.x - 1.15f, hy - 0.03f, c.y - 0.45f}, {c.x + 1.15f, hy + 0.03f, c.y + 0.45f}, 3);
            else
                pushBox(v, {c.x - 0.45f, hy - 0.03f, c.y - 1.15f}, {c.x + 0.45f, hy + 0.03f, c.y + 1.15f}, 3);

            s.fixtures.push_back(c);
        }

    // backlight for the figure's corridor: a fixture one cell outside its
    // dead end, so the silhouette stands against a lit stretch of corridor
    if (s.figureHome.x >= 0)
    {
        int bi = s.figureHome.x + s.figureDir.x;
        int bj = s.figureHome.y + s.figureDir.y;
        bool already = false;
        for (auto& f : s.fixtures)
            if (fabs(f.x - (bi + 0.5f) * S) < 0.1f && fabs(f.y - (bj + 0.5f) * S) < 0.1f) already = true;
        if (m.isOpen(bi, bj) && !already)
        {
            glm::vec2 c = m.cellCenter(bi, bj);
            float hy = (float)m.heightAt(bi, bj) * m.stepH + m.wallH - 0.08f;
            bool horiz = (s.figureDir.y == 0);
            if (horiz)
                pushBox(v, {c.x - 1.15f, hy - 0.03f, c.y - 0.45f}, {c.x + 1.15f, hy + 0.03f, c.y + 0.45f}, 3);
            else
                pushBox(v, {c.x - 0.45f, hy - 0.03f, c.y - 1.15f}, {c.x + 0.45f, hy + 0.03f, c.y + 1.15f}, 3);
            s.fixtures.push_back(c);
        }
    }

    // storage room gets one bright fixture at its centre
    if (m.rooms.size() > 1)
    {
        glm::ivec2 r = m.rooms[1];
        glm::vec2 c((r.x + 1) * S, (r.y + 1) * S);
        float hy = (float)m.heightAt(r.x, r.y) * m.stepH + m.wallH - 0.08f;
        pushBox(v, {c.x - 0.8f, hy - 0.03f, c.y - 0.8f}, {c.x + 0.8f, hy + 0.03f, c.y + 0.8f}, 3);
        s.fixtures.push_back(c);
    }

    s.fixtureFlicker.assign(s.fixtures.size(), 1.0f);
}

static void buildProps(std::vector<Vertex>& v, Scene& s, const Maze& m)
{
    const float S = m.cellSize;
    if (m.rooms.empty()) return;

    // ---- monitor room (rooms[0]): desk + CRT + chair, lit only by the screen ----
    glm::ivec2 r = m.rooms[0];
    glm::vec2  center((r.x + 1) * S, (r.y + 1) * S);
    float h = (float)m.heightAt(r.x, r.y) * m.stepH;
    float zN = (float)r.y * S;                       // north wall of the room

    // desk against the north wall
    pushBox(v, {center.x - 0.9f, h, zN + 0.1f}, {center.x + 0.9f, h + 0.75f, zN + 1.2f}, 4);

    // CRT monitor on the desk, screen facing the room (south)
    float zCRT = zN + 0.65f;
    pushBox(v, {center.x - 0.30f, h + 0.75f, zCRT - 0.28f}, {center.x + 0.30f, h + 1.28f, zCRT + 0.28f}, 6);
    pushQuad(v,
             {center.x - 0.20f, h + 0.88f, zCRT + 0.281f},
             {center.x + 0.20f, h + 0.88f, zCRT + 0.281f},
             {center.x + 0.20f, h + 1.16f, zCRT + 0.281f},
             {center.x - 0.20f, h + 1.16f, zCRT + 0.281f},
             {0, 0, -1}, 7);                         // green CRT screen

    // stray papers on the desk
    pushBox(v, {center.x + 0.35f, h + 0.75f, zCRT + 0.10f}, {center.x + 0.62f, h + 0.77f, zCRT + 0.36f}, 4);

    // chair
    float zSeat = zN + 1.9f;
    pushBox(v, {center.x - 0.32f, h, zSeat}, {center.x + 0.32f, h + 0.48f, zSeat + 0.5f}, 4);
    pushBox(v, {center.x - 0.32f, h + 0.48f, zSeat - 0.06f}, {center.x + 0.32f, h + 1.12f, zSeat}, 4);

    s.monitorPos = glm::vec2(center.x, zCRT + 0.30f);
    s.monitorDir = glm::vec2(0.0f, -1.0f);
    s.roomCenter1 = center;

    // ---- storage room (rooms[1]): stacked crates in a corner ----
    if (m.rooms.size() > 1)
    {
        glm::ivec2 r2 = m.rooms[1];
        float h2 = (float)m.heightAt(r2.x, r2.y) * m.stepH;
        float cx = (float)r2.x * S + 0.9f;
        float cz = (float)r2.y * S + 0.9f;
        pushBox(v, {cx - 0.4f, h2, cz - 0.4f}, {cx + 0.4f, h2 + 0.8f, cz + 0.4f}, 4);
        pushBox(v, {cx - 0.4f, h2 + 0.8f, cz - 0.4f}, {cx + 0.4f, h2 + 1.6f, cz + 0.4f}, 4);
        pushBox(v, {cx + 0.7f, h2, cz - 0.25f}, {cx + 1.4f, h2 + 0.55f, cz + 0.35f}, 4);
        s.roomCenter2 = glm::vec2((r2.x + 1) * S, (r2.y + 1) * S);
    }
}

static void buildFigure(Scene& s)
{
    std::vector<Vertex> v;
    const float mat = 5.0f;
    // a thin, humanoid black silhouette built from simple boxes, standing on origin, facing +Z
    pushBox(v, { -0.13f, 0.00f, -0.06f }, {  0.13f, 0.90f,  0.06f }, mat);  // legs
    pushBox(v, { -0.32f, 0.95f, -0.09f }, {  0.32f, 1.70f,  0.09f }, mat);  // torso
    pushBox(v, { -0.52f, 1.02f, -0.06f }, { -0.36f, 1.66f,  0.06f }, mat);  // left arm
    pushBox(v, {  0.36f, 1.02f, -0.06f }, {  0.52f, 1.66f,  0.06f }, mat);  // right arm
    pushBox(v, { -0.16f, 1.72f, -0.08f }, {  0.16f, 2.06f,  0.10f }, mat);  // head

    s.figCount = (int)v.size();
    glGenVertexArrays(1, &s.figVAO);
    glGenBuffers(1, &s.figVBO);
    glBindVertexArray(s.figVAO);
    glBindBuffer(GL_ARRAY_BUFFER, s.figVBO);
    glBufferData(GL_ARRAY_BUFFER, v.size() * sizeof(Vertex), v.data(), GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, p));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, n));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 1, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, m));
    glBindVertexArray(0);
}

// ------------------------------------------------------------ per-frame logic

float Scene::computeFlicker(float t) const
{
    float h1 = glm::fract(std::sin(t * 0.7f) * 43758.5f);
    float h2 = glm::fract(std::sin(t * 7.3f + 1.7f) * 12345.6f);
    if (h2 > 0.90f)                     // short bursts of erratic dimming
    {
        float ph = glm::fract(std::sin(t * 61.0f + h2) * 1000.0f);
        return 0.10f + 0.30f * ph;
    }
    if (h1 < 0.05f) return 0.45f + 0.25f * h2;   // occasional slow sag
    return 1.0f;
}

void Scene::updateFigure(const glm::vec3& camPos, const Maze& m, float time)
{
    if (faultyLight >= 0 && faultyLight < (int)lightFlicker.size())
    {
        float f = computeFlicker(time);
        lightFlicker[faultyLight] = f;
        if (faultyLight < (int)fixtureFlicker.size())
            fixtureFlicker[faultyLight] = f;
    }

    if (!figureVisible) return;
    glm::vec2 cam(camPos.x, camPos.z);
    float d = glm::length(cam - figurePos);
    if (d < 13.0f)
    {
        // it vanishes before you get close...
        figureVisible = false;
        // ...and reappears somewhere far away
        auto ends = m.deadEnds();
        glm::vec2 best(0.0f);
        float bestD = -1.0f;
        for (auto& e : ends)
        {
            glm::vec2 c = m.cellCenter(e.x, e.y);
            float dd = glm::length(cam - c);
            if (dd > 28.0f && dd > bestD) { bestD = dd; best = c; }
        }
        if (bestD < 0.0f)
        {
            for (auto& e : ends)
            {
                glm::vec2 c = m.cellCenter(e.x, e.y);
                float dd = glm::length(cam - c);
                if (dd > bestD) { bestD = dd; best = c; }
            }
        }
        if (bestD > 0.0f) { figurePos = best; figureVisible = true; }
    }
}

void Scene::applyUniforms(Shader& s) const
{
    s.setInt("uLightCount", (int)lightPos.size());
    for (size_t i = 0; i < lightPos.size() && i < MAX_LIGHTS; ++i)
    {
        s.setVec3("uLightPos[" + std::to_string(i) + "]", lightPos[i]);
        s.setVec3("uLightCol[" + std::to_string(i) + "]", lightCol[i]);
        s.setFloat("uLightFlicker[" + std::to_string(i) + "]", lightFlicker[i]);
    }
    s.setInt("uFixtureCount", (int)fixtures.size());
    for (size_t i = 0; i < fixtures.size() && i < 24; ++i)
    {
        s.setVec2("uFixturePos[" + std::to_string(i) + "]", fixtures[i]);
        s.setFloat("uFixtureFlicker[" + std::to_string(i) + "]", fixtureFlicker[i]);
    }
    s.setInt("uStainCount", (int)stains.size());
    for (size_t i = 0; i < stains.size() && i < 12; ++i)
        s.setVec2("uStainPos[" + std::to_string(i) + "]", stains[i]);

    s.setVec3("uFogColor", glm::vec3(0.075f, 0.060f, 0.045f));
    s.setFloat("uFogDensity", 0.11f);
}

void Scene::draw(Shader& s) const
{
    s.use();
    s.setMat4("uModel", glm::mat4(1.0f));
    glBindVertexArray(sceneVAO);
    glDrawArrays(GL_TRIANGLES, 0, sceneCount);
    glBindVertexArray(0);
}

void Scene::drawFigure(Shader& s, float time, const glm::vec3& camPos) const
{
    if (!figureVisible) return;
    s.use();
    // billboard: always face the camera
    glm::vec2 d = glm::vec2(camPos.x, camPos.z) - figurePos;
    float yaw = std::atan2(d.x, d.y);
    float sway = std::sin(time * 0.45f) * 0.06f;
    glm::mat4 model = glm::translate(glm::mat4(1.0f), glm::vec3(figurePos.x, 0.0f, figurePos.y));
    model = glm::rotate(model, yaw + sway, glm::vec3(0.0f, 1.0f, 0.0f));
    s.setMat4("uModel", model);
    glBindVertexArray(figVAO);
    glDrawArrays(GL_TRIANGLES, 0, figCount);
    glBindVertexArray(0);
}
