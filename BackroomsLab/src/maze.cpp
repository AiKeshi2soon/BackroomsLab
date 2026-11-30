#include "maze.h"

#include <algorithm>
#include <queue>
#include <cassert>

// ------------------------------------------------------------------ helpers

bool Maze::rampAt(int i, int j, int di, int dj) const
{
    int ni = i + di, nj = j + dj;
    return isOpen(i, j) && isOpen(ni, nj) && heightAt(i, j) != heightAt(ni, nj);
}

bool Maze::safeRampBoundary(int i, int j, int di, int dj) const
{
    // A ramp between (i,j) and (i+di,j+dj) is only allowed when the strip's
    // side neighbours are solid, i.e. the corridor is a plain 1-wide run here
    // (no T-junction / corner interaction). Keeps the geometry watertight.
    int a = i, b = j, c = i + di, d = j + dj;
    if (dj == 0) // horizontal boundary, strip runs along z
    {
        return isSolid(a, b - 1) && isSolid(c, d - 1) &&
               isSolid(a, b + 1) && isSolid(c, d + 1);
    }
    else         // vertical boundary, strip runs along x
    {
        return isSolid(a - 1, b) && isSolid(a - 1, d) &&
               isSolid(a + 1, b) && isSolid(a + 1, d);
    }
}

bool Maze::pointOpen(glm::vec2 p) const
{
    int i = (int)(p.x / cellSize);
    int j = (int)(p.y / cellSize);
    return isOpen(i, j);
}

glm::ivec2 Maze::cellOf(glm::vec2 p) const
{
    return glm::ivec2((int)(p.x / cellSize), (int)(p.y / cellSize));
}

float Maze::floorY(float x, float z) const
{
    int i = (int)(x / cellSize);
    int j = (int)(z / cellSize);
    if (!inGrid(i, j) || cell[idx(i, j)] < 0) return 0.0f;

    float h = (float)heightAt(i, j) * stepH;
    glm::vec2 p(x, z);

    // if the point lies on a ramp strip, interpolate its height
    static const glm::ivec2 dirs[4] = { {1,0}, {-1,0}, {0,1}, {0,-1} };
    for (auto& d : dirs)
    {
        int ni = i + d.x, nj = j + d.y;
        if (!rampAt(i, j, d.x, d.y)) continue;

        float ha = (float)heightAt(i, j) * stepH;
        float hb = (float)heightAt(ni, nj) * stepH;

        if (d.x != 0)
        {
            float x0 = (d.x > 0) ? (float)(i + 1) * cellSize : (float)i * cellSize;
            float z0 = (float)j * cellSize, z1 = z0 + cellSize;
            if (p.y >= z0 - 1e-4f && p.y <= z1 + 1e-4f &&
                p.x >= x0 - rampHalf - 1e-4f && p.x <= x0 + rampHalf + 1e-4f)
            {
                float t = (p.x - (x0 - rampHalf)) / (2.0f * rampHalf);
                h = (d.x > 0) ? ha + (hb - ha) * t : hb + (ha - hb) * t;
            }
        }
        else
        {
            float z0 = (d.y > 0) ? (float)(j + 1) * cellSize : (float)j * cellSize;
            float x0 = (float)i * cellSize, x1 = x0 + cellSize;
            if (p.x >= x0 - 1e-4f && p.x <= x1 + 1e-4f &&
                p.y >= z0 - rampHalf - 1e-4f && p.y <= z0 + rampHalf + 1e-4f)
            {
                float t = (p.y - (z0 - rampHalf)) / (2.0f * rampHalf);
                h = (d.y > 0) ? ha + (hb - ha) * t : hb + (ha - hb) * t;
            }
        }
    }
    return h;
}

// ------------------------------------------------------------- generation

void Maze::generate(unsigned seed)
{
    rng.seed(seed);
    lastSeed = seed;
    bool ok = false;
    for (int attempt = 0; attempt < 120 && !ok; ++attempt)
    {
        ok = tryGenerate();
    }
    if (!ok) tryGenerate();   // last resort: whatever we get
}

bool Maze::tryGenerate()
{
    cell.assign(W * H, -1);
    rooms.clear();

    // ---- carve two 2x2 rooms (one becomes the monitor room) ----
    auto carveRoom = [&](int i, int j) -> bool
    {
        if (i < 0 || i + 1 >= W || j < 0 || j + 1 >= H) return false;
        for (int a = 0; a < 2; ++a)
            for (int b = 0; b < 2; ++b)
                cell[idx(i + a, j + b)] = 0;
        rooms.push_back(glm::ivec2(i, j));
        return true;
    };

    carveRoom(1 + (int)(rng() % (W - 2)), 1 + (int)(rng() % (H - 2)));
    for (int t = 0; t < 30; ++t)
    {
        int i = 1 + (int)(rng() % (W - 2));
        int j = 1 + (int)(rng() % (H - 2));
        bool overlap = false;
        for (auto& r : rooms)
            if (abs(r.x - i) < 2 && abs(r.y - j) < 2) { overlap = true; break; }
        if (!overlap) { carveRoom(i, j); break; }
    }

    // ---- corridor walkers: straight-biased random walks carve passages ----
    // Every walk starts on an already-open cell, so the whole layout is
    // guaranteed connected. Restarts on random open cells create branches;
    // walkers crossing each other create loops. Carving density is kept
    // around half the grid so the result reads as corridors, not a hall.
    static const glm::ivec2 dirs[4] = { {1,0}, {-1,0}, {0,1}, {0,-1} };

    int walkers = 10 + (int)(rng() % 6);
    for (int k = 0; k < walkers; ++k)
    {
        // random open start
        std::vector<glm::ivec2> open;
        for (int j = 0; j < H; ++j)
            for (int i = 0; i < W; ++i)
                if (cell[idx(i, j)] >= 0) open.push_back(glm::ivec2(i, j));
        if (open.empty()) break;
        glm::ivec2 cur = open[rng() % open.size()];
        glm::ivec2 dir = dirs[rng() % 4];

        int steps = 8 + (int)(rng() % 9);
        for (int s = 0; s < steps; ++s)
        {
            // strong straight bias (75%): long corridors, occasional turns
            glm::ivec2 next(cur.x + dir.x, cur.y + dir.y);
            if (!inGrid(next.x, next.y) || (int)(rng() % 100) >= 75)
            {
                // pick a random new direction, prefer in-bounds
                int tries = 0;
                do { dir = dirs[rng() % 4]; ++tries; }
                while (!inGrid(cur.x + dir.x, cur.y + dir.y) && tries < 12);
                next = glm::ivec2(cur.x + dir.x, cur.y + dir.y);
            }
            if (!inGrid(next.x, next.y)) break;
            cell[idx(next.x, next.y)] = 0;      // carve (re-carving fine = crossing)
            cur = next;
        }
    }

    // ---- connectivity guarantee: every open cell must reach rooms[0] ----
    for (int pass = 0; pass < 10; ++pass)
    {
        std::vector<char> seen(W * H, 0);
        std::queue<glm::ivec2> q;
        q.push(rooms[0]);
        seen[idx(rooms[0].x, rooms[0].y)] = 1;
        while (!q.empty())
        {
            glm::ivec2 c = q.front(); q.pop();
            for (auto& d : dirs)
            {
                int ni = c.x + d.x, nj = c.y + d.y;
                if (isOpen(ni, nj) && !seen[idx(ni, nj)])
                {
                    seen[idx(ni, nj)] = 1;
                    q.push(glm::ivec2(ni, nj));
                }
            }
        }
        // find an unreached open cell; carve a Manhattan path toward the
        // nearest reached cell
        glm::ivec2 from(-1, -1);
        for (int j = 0; j < H && from.x < 0; ++j)
            for (int i = 0; i < W && from.x < 0; ++i)
                if (isOpen(i, j) && !seen[idx(i, j)]) from = glm::ivec2(i, j);
        if (from.x < 0) break;   // all connected

        // nearest reached cell
        glm::ivec2 to(-1, -1);
        int bestD = 1 << 30;
        for (int j = 0; j < H; ++j)
            for (int i = 0; i < W; ++i)
                if (seen[idx(i, j)])
                {
                    int dd = abs(i - from.x) + abs(j - from.y);
                    if (dd < bestD) { bestD = dd; to = glm::ivec2(i, j); }
                }
        if (to.x < 0) break;

        // carve the L-shaped path from -> to
        glm::ivec2 c = from;
        while (c.x != to.x)
        {
            cell[idx(c.x, c.y)] = 0;
            c.x += (to.x > c.x) ? 1 : -1;
        }
        while (c.y != to.y)
        {
            cell[idx(c.x, c.y)] = 0;
            c.y += (to.y > c.y) ? 1 : -1;
        }
        cell[idx(c.x, c.y)] = 0;
    }

    // ---- assign height levels (0..2) via random walk over safe boundaries ----
    assignHeights();

    // ---- verify hard requirements ----
    int oc = (int)openCells().size();
    if (corridorCount() < 6 || !hasBranch() || rampCount() < 1) return false;
    if (oc > H * W * 3 / 4 || oc < H * W * 2 / 5) return false;   // keep a maze-like density
    return true;
}

void Maze::assignHeights()
{
    std::vector<char> visited(W * H, 0);
    std::queue<glm::ivec2> q;

    // seed: first open cell, height 0
    for (int j = 0; j < H && q.empty(); ++j)
        for (int i = 0; i < W && q.empty(); ++i)
            if (isOpen(i, j)) { q.push(glm::ivec2(i, j)); visited[idx(i, j)] = 1; }

    static const glm::ivec2 dirs[4] = { {1,0}, {-1,0}, {0,1}, {0,-1} };
    while (!q.empty())
    {
        glm::ivec2 cur = q.front(); q.pop();
        int hc = heightAt(cur.x, cur.y);

        for (auto& d : dirs)
        {
            int ni = cur.x + d.x, nj = cur.y + d.y;
            if (!isOpen(ni, nj) || visited[idx(ni, nj)]) continue;
            visited[idx(ni, nj)] = 1;

            int hn;
            if (safeRampBoundary(cur.x, cur.y, d.x, d.y) && (rng() % 100) < 45)
                hn = hc + ((rng() % 2) ? 1 : -1);   // allow a ramp here
            else
                hn = hc;                            // keep level (junctions stay flat)

            hn = std::max(0, std::min(2, hn));
            cell[idx(ni, nj)] = hn;
            q.push(glm::ivec2(ni, nj));
        }
    }
}

// ------------------------------------------------------------------ metrics

std::vector<glm::ivec2> Maze::openCells() const
{
    std::vector<glm::ivec2> out;
    for (int j = 0; j < H; ++j)
        for (int i = 0; i < W; ++i)
            if (isOpen(i, j)) out.push_back(glm::ivec2(i, j));
    return out;
}

int Maze::corridorCount() const
{
    int count = 0;
    // horizontal runs
    for (int j = 0; j < H; ++j)
    {
        int run = 0;
        for (int i = 0; i <= W; ++i)
        {
            if (i < W && isOpen(i, j)) run++;
            else { if (run >= 2) count++; run = 0; }
        }
    }
    // vertical runs
    for (int i = 0; i < W; ++i)
    {
        int run = 0;
        for (int j = 0; j <= H; ++j)
        {
            if (j < H && isOpen(i, j)) run++;
            else { if (run >= 2) count++; run = 0; }
        }
    }
    return count;
}

bool Maze::hasBranch() const
{
    static const glm::ivec2 dirs[4] = { {1,0}, {-1,0}, {0,1}, {0,-1} };
    for (int j = 0; j < H; ++j)
        for (int i = 0; i < W; ++i)
        {
            if (!isOpen(i, j)) continue;
            int n = 0;
            for (auto& d : dirs) if (isOpen(i + d.x, j + d.y)) n++;
            if (n >= 3) return true;
        }
    return false;
}

int Maze::rampCount() const
{
    return (int)rampBoundaries().size();
}

std::vector<std::pair<glm::ivec2, glm::ivec2>> Maze::rampBoundaries() const
{
    std::vector<std::pair<glm::ivec2, glm::ivec2>> out;
    static const glm::ivec2 dirs[2] = { {1,0}, {0,1} };
    for (int j = 0; j < H; ++j)
        for (int i = 0; i < W; ++i)
        {
            if (!isOpen(i, j)) continue;
            for (auto& d : dirs)
                if (rampAt(i, j, d.x, d.y))
                    out.push_back({ glm::ivec2(i, j), glm::ivec2(i + d.x, j + d.y) });
        }
    return out;
}

std::vector<glm::ivec2> Maze::deadEnds() const
{
    static const glm::ivec2 dirs[4] = { {1,0}, {-1,0}, {0,1}, {0,-1} };
    std::vector<glm::ivec2> out;
    for (int j = 0; j < H; ++j)
        for (int i = 0; i < W; ++i)
        {
            if (!isOpen(i, j)) continue;
            int n = 0;
            for (auto& d : dirs) if (isOpen(i + d.x, j + d.y)) n++;
            if (n == 1) out.push_back(glm::ivec2(i, j));
        }
    return out;
}

std::vector<glm::ivec2> Maze::branchCells() const
{
    static const glm::ivec2 dirs[4] = { {1,0}, {-1,0}, {0,1}, {0,-1} };
    std::vector<glm::ivec2> out;
    for (int j = 0; j < H; ++j)
        for (int i = 0; i < W; ++i)
        {
            if (!isOpen(i, j)) continue;
            int n = 0;
            for (auto& d : dirs) if (isOpen(i + d.x, j + d.y)) n++;
            if (n >= 3) out.push_back(glm::ivec2(i, j));
        }
    return out;
}

bool Maze::findLongestRun(glm::ivec2& outCell, glm::ivec2& outDir) const
{
    int bestLen = 0, bestI = 0, bestJ = 0, bestAxis = 0;

    for (int j = 0; j < H; ++j)
    {
        int run = 0;
        for (int i = 0; i <= W; ++i)
        {
            if (i < W && isOpen(i, j)) run++;
            else
            {
                if (run > bestLen)
                {
                    bestLen = run; bestI = i - run; bestJ = j; bestAxis = 0;
                }
                run = 0;
            }
        }
    }
    for (int i = 0; i < W; ++i)
    {
        int run = 0;
        for (int j = 0; j <= H; ++j)
        {
            if (j < H && isOpen(i, j)) run++;
            else
            {
                if (run > bestLen)
                {
                    bestLen = run; bestI = i; bestJ = j - run; bestAxis = 1;
                }
                run = 0;
            }
        }
    }

    if (bestLen < 2) return false;
    outCell = glm::ivec2(bestI, bestJ);
    outDir  = (bestAxis == 0) ? glm::ivec2(1, 0) : glm::ivec2(0, 1);
    return true;
}
