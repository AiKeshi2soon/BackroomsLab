#pragma once

#include <glad/glad.h>
#include <glm/glm.hpp>
#include <vector>

#include "maze.h"
#include "Shader.h"

// Overhead minimap drawn in the top-right corner of the window (second
// render pass, orthographic, no depth test, alpha blended).
class Minimap
{
public:
    static const int MM_SIZE = 260;   // minimap square size in pixels

    void build(const Maze& m);
    void draw(const Maze& m, Shader& s, const glm::vec3& camPos, const glm::vec3& camFront,
              const std::vector<glm::vec2>& fixtures, int fbW, int fbH);

private:
    GLuint vao = 0, vbo = 0;
    int bgCount = 0;          // background + border (drawn in pixel space)
    int worldCount = 0;       // cells + fixture dots (world space)
    int playerCount = 0;      // player circle (local space, drawn with model)
    int headingCount = 0;     // heading quad (local space)
    float scale = 1.0f;
    glm::vec2 mapOffset = glm::vec2(0.0f);
};
