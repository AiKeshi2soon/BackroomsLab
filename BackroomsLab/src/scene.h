#pragma once

#include <glad/glad.h>
#include <glm/glm.hpp>
#include <vector>

#include "maze.h"
#include "Shader.h"

// All world geometry is generated from code (vertex data only), no external
// models/textures. Materials are identified per-vertex (aMat):
//   0 wall | 1 floor | 2 ceiling | 3 light fixture
//   4 furniture | 5 silhouette figure | 6 monitor bezel | 7 CRT screen
struct Scene
{
    // static maze geometry
    GLuint sceneVAO = 0, sceneVBO = 0;
    int    sceneCount = 0;

    // the distant silhouette (billboard, black)
    GLuint figVAO = 0, figVBO = 0;
    int    figCount = 0;

    // lights
    static const int MAX_LIGHTS = 24;
    std::vector<glm::vec3> lightPos;
    std::vector<glm::vec3> lightCol;
    std::vector<float>     lightFlicker;
    int faultyLight = -1;

    // ceiling fixtures (for emissive panels in the shader)
    std::vector<glm::vec2> fixtures;
    std::vector<float>     fixtureFlicker;

    // mold stains on the carpet (dead ends)
    std::vector<glm::vec2> stains;

    // silhouette figure state
    glm::vec2 figurePos   = glm::vec2(0.0f);
    float     figureYaw   = 0.0f;
    bool      figureVisible = false;
    glm::ivec2 figureHome = glm::ivec2(-1);   // dead-end cell it first stands in
    glm::ivec2 figureDir  = glm::ivec2(0);    // open direction out of that dead end

    // monitor room (CRT + desk)
    glm::vec2 monitorPos   = glm::vec2(0.0f);   // screen world pos (xz)
    glm::vec2 monitorDir   = glm::vec2(1.0f, 0.0f); // screen facing
    glm::vec2 roomCenter1  = glm::vec2(0.0f);
    glm::vec2 roomCenter2  = glm::vec2(0.0f);

    glm::vec2 spawnPos     = glm::vec2(0.0f);
    float     spawnYaw     = 0.0f;

    void build(const Maze& m, unsigned seed);
    void updateFigure(const glm::vec3& camPos, const Maze& m, float time);
    void applyUniforms(Shader& s) const;
    void draw(Shader& s) const;
    void drawFigure(Shader& s, float time, const glm::vec3& camPos) const;

    float computeFlicker(float t) const;
};
