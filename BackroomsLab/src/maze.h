#pragma once

#include <glm/glm.hpp>
#include <vector>
#include <random>

// Procedural "backrooms" layout: a grid maze of open corridor cells and
// solid wall blocks. Every launch generates a fresh random layout that
// satisfies the hard requirements:
//   * >= 6 corridors (maximal straight runs)
//   * multiple turns and >= 1 branch
//   * >= 1 ramp (adjacent open cells on different height levels)
//   * fully connected and walkable
struct Maze
{
    int   W = 12, H = 10;          // grid size
    float cellSize = 5.0f;         // world size of one cell
    float wallH    = 3.4f;         // floor-to-ceiling clearance
    float stepH    = 1.5f;         // height difference between levels
    float rampHalf = 0.75f;        // half length of a ramp strip

    std::vector<int> cell;         // -1 = solid block, >=0 = open (height level 0..2)
    std::vector<glm::ivec2> rooms; // carved 2x2 room origins (top-left cell)

    int idx(int i, int j) const { return j * W + i; }
    bool inGrid(int i, int j) const { return i >= 0 && i < W && j >= 0 && j < H; }
    bool isOpen(int i, int j) const { return inGrid(i, j) && cell[idx(i, j)] >= 0; }
    bool isSolid(int i, int j) const { return !isOpen(i, j); }  // out of grid = solid wall

    int  heightAt(int i, int j) const { return inGrid(i, j) ? cell[idx(i, j)] : 0; }
    bool rampAt(int i, int j, int di, int dj) const;           // boundary (i,j)->(i+di,j+dj) is a ramp

    glm::vec2 cellCenter(int i, int j) const
    {
        return glm::vec2((i + 0.5f) * cellSize, (j + 0.5f) * cellSize);
    }
    glm::vec2 boundsMin() const { return glm::vec2(0.0f, 0.0f); }
    glm::vec2 boundsMax() const { return glm::vec2(W * cellSize, H * cellSize); }

    // ---- world-space queries ----
    bool  pointOpen(glm::vec2 p) const;          // inside an open cell
    float floorY(float x, float z) const;        // ground height incl. ramp interpolation
    glm::ivec2 cellOf(glm::vec2 p) const;

    // ---- generation ----
    void generate(unsigned seed);                // retries internally until requirements met

    // ---- metrics & queries (used for requirements check and screenshots) ----
    int  corridorCount() const;                  // maximal straight runs of open cells (len >= 2)
    bool hasBranch() const;                      // open cell with >= 3 open neighbours
    int  rampCount() const;
    std::vector<glm::ivec2> openCells() const;
    std::vector<glm::ivec2> deadEnds() const;    // open cells with exactly 1 open neighbour
    std::vector<std::pair<glm::ivec2, glm::ivec2>> rampBoundaries() const;
    std::vector<glm::ivec2> branchCells() const;
    bool findLongestRun(glm::ivec2& outCell, glm::ivec2& outDir) const; // straight run start + direction
    unsigned lastSeed = 0;

private:
    std::mt19937 rng;
    bool tryGenerate();
    void assignHeights();
    bool safeRampBoundary(int i, int j, int di, int dj) const;
};
