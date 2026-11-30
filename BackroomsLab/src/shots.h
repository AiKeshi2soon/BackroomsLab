#pragma once

#include <glm/glm.hpp>
#include <string>
#include <vector>

#include "maze.h"
#include "scene.h"

// Auto-screenshot mode: places the camera at semantically meaningful spots
// (corridor, ramp, branch, rooms, figure, flickering light) derived from the
// generated layout, renders a frame and saves a BMP. Used to produce the
// report screenshots in a reproducible way.
struct ShotSpec
{
    std::string name;
    glm::vec3   pos;
    glm::vec3   dir;
    float       time = -1.0f;   // -1 = automatic
};

std::vector<ShotSpec> buildShots(const Maze& m, const Scene& s);

bool saveBMP(const std::string& path, int w, int h, const unsigned char* rgb);
