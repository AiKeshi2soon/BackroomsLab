#include "shots.h"

#include <fstream>
#include <cstdint>
#include <cstring>

std::vector<ShotSpec> buildShots(const Maze& m, const Scene& s)
{
    std::vector<ShotSpec> shots;
    const float EYE = 1.65f;

    auto eyeAt = [&](glm::vec2 p) -> glm::vec3
    {
        return glm::vec3(p.x, m.floorY(p.x, p.y) + EYE, p.y);
    };

    // 1) longest straight corridor: place the camera so a lit stretch
    //    (ceiling fixture) is visible down the run
    {
        glm::ivec2 cell, dir;
        if (m.findLongestRun(cell, dir))
        {
            // collect the run cells
            std::vector<glm::ivec2> run;
            glm::ivec2 cur = cell;
            while (m.isOpen(cur.x, cur.y)) { run.push_back(cur); cur += dir; }

            // fixture cells on this run (via cellOf on fixture positions)
            std::vector<int> fixIdx;
            for (auto& f : s.fixtures)
            {
                glm::ivec2 fc = m.cellOf(f);
                for (size_t k = 0; k < run.size(); ++k)
                    if (run[k] == fc) { fixIdx.push_back((int)k); break; }
            }

            // prefer: camera one cell before a fixture that has run ahead of it
            glm::ivec2 camCell = run[0];
            for (int k : fixIdx)
            {
                if (k >= 1 && k + 1 < (int)run.size()) { camCell = run[k - 1]; break; }
            }
            if (camCell == run[0] && run.size() >= 3)
                camCell = run[run.size() - 3];

            glm::vec2 p = m.cellCenter(camCell.x, camCell.y);
            glm::vec2 look = glm::vec2(dir.x, dir.y);   // toward the corridor end
            shots.push_back({ "1_corridor", eyeAt(p), glm::vec3(look.x, 0.0f, look.y) });
        }
    }

    // 2) ramp: stand at the lower cell, look up the slope
    {
        auto ramps = m.rampBoundaries();
        if (!ramps.empty())
        {
            auto rb = ramps[ramps.size() / 2];
            glm::ivec2 a = rb.first, b = rb.second;
            int ha = m.heightAt(a.x, a.y), hb = m.heightAt(b.x, b.y);
            glm::ivec2 lo = (ha <= hb) ? a : b;
            glm::ivec2 hi = (ha <= hb) ? b : a;
            glm::vec2 p = m.cellCenter(lo.x, lo.y);
            glm::vec2 d = glm::normalize(m.cellCenter(hi.x, hi.y) - p);
            shots.push_back({ "2_ramp", eyeAt(p), glm::vec3(d.x, 0.0f, d.y) });
        }
    }

    // 3) branch junction: stand at a T/X junction, look down one branch
    {
        auto branches = m.branchCells();
        if (!branches.empty())
        {
            glm::ivec2 bc = branches[branches.size() / 2];
            glm::vec2 p = m.cellCenter(bc.x, bc.y);
            glm::vec2 d(0.0f, -1.0f);
            static const glm::ivec2 dirs[4] = { {1,0}, {-1,0}, {0,1}, {0,-1} };
            for (auto& dd : dirs)
                if (m.isOpen(bc.x + dd.x, bc.y + dd.y)) { d = glm::vec2(dd.x, dd.y); break; }
            shots.push_back({ "3_branch", eyeAt(p), glm::vec3(d.x, 0.0f, d.y) });
        }
    }

    // 4) monitor room: from the room centre, look at the CRT
    {
        glm::vec2 c = s.roomCenter1;
        if (c != glm::vec2(0.0f))
        {
            glm::vec2 p = c + glm::vec2(0.0f, 2.6f);   // south of the desk
            glm::vec2 d = glm::normalize(s.monitorDir); // look north toward the CRT
            shots.push_back({ "4_monitor_room", eyeAt(p), glm::vec3(d.x, 0.0f, d.y) });
        }
    }

    // 5) dark dead end: prefer one whose neighbouring cell has a fixture,
    //    so the lit corridor frames the dark pocket
    {
        auto ends = m.deadEnds();
        static const glm::ivec2 dirs[4] = { {1,0}, {-1,0}, {0,1}, {0,-1} };
        glm::ivec2 pick(-1, -1);
        glm::ivec2 pickNb(-1, -1);
        glm::ivec2 fallback(-1, -1), fallbackNb(-1, -1);
        for (auto& de : ends)
        {
            glm::ivec2 nb(-1, -1);
            for (auto& dd : dirs)
                if (m.isOpen(de.x + dd.x, de.y + dd.y)) nb = glm::ivec2(de.x + dd.x, de.y + dd.y);
            if (nb.x < 0) continue;
            if (fallback.x < 0) { fallback = de; fallbackNb = nb; }

            bool hasFixture = false;
            for (auto& f : s.fixtures)
            {
                glm::ivec2 fc = m.cellOf(f);
                if (fc == nb) { hasFixture = true; break; }
            }
            if (hasFixture && pick.x < 0) { pick = de; pickNb = nb; }
        }
        glm::ivec2 de = (pick.x >= 0) ? pick : fallback;
        glm::ivec2 nb = (pick.x >= 0) ? pickNb : fallbackNb;
        if (de.x >= 0)
        {
            glm::vec2 target = m.cellCenter(de.x, de.y);
            glm::vec2 p = m.cellCenter(nb.x, nb.y);
            glm::vec2 d = glm::normalize(target - p);
            shots.push_back({ "5_dead_end", eyeAt(p), glm::vec3(d.x, 0.0f, d.y) });
        }
    }

    // 6) the silhouette figure: from a straight stretch of its own corridor
    if (s.figureVisible && s.figureHome.x >= 0)
    {
        glm::ivec2 fc = s.figureHome;
        glm::ivec2 d = s.figureDir;                 // open direction out of the dead end
        // walk back along the straight corridor for guaranteed line of sight
        int back = 0;
        while (back < 5 && m.isOpen(fc.x + d.x * back, fc.y + d.y * back)) back++;
        glm::ivec2 camCell = fc + d * (back - 1);
        glm::vec2 p = m.cellCenter(camCell.x, camCell.y);
        glm::vec2 look = glm::vec2(-d.x, -d.y);     // toward the figure
        shots.push_back({ "6_figure", eyeAt(p), glm::vec3(look.x, 0.0f, look.y) });
    }

    // 7) flickering light: stand one cell away from the faulty fixture
    if (s.faultyLight >= 0 && s.faultyLight < (int)s.fixtures.size())
    {
        glm::vec2 f = s.fixtures[s.faultyLight];
        glm::ivec2 fc = m.cellOf(f);
        glm::vec2 p(0.0f);
        static const glm::ivec2 dirs[4] = { {1,0}, {-1,0}, {0,1}, {0,-1} };
        for (auto& dd : dirs)
            if (m.isOpen(fc.x + dd.x, fc.y + dd.y))
            {
                glm::ivec2 nb(fc.x + dd.x, fc.y + dd.y);
                p = m.cellCenter(nb.x, nb.y);
                break;
            }
        glm::vec2 d = glm::normalize(f - p);
        ShotSpec ss;
        ss.name = "7_flicker";
        ss.pos  = eyeAt(p);
        ss.dir  = glm::vec3(d.x, 0.0f, d.y);
        ss.time = 4.488f;   // t where computeFlicker() dips into a "sag": lamp visibly dimmed
        shots.push_back(ss);
    }

    // 8) storage room: look at the crates corner
    {
        glm::vec2 c = s.roomCenter2;
        if (c != glm::vec2(0.0f))
        {
            glm::vec2 p = c + glm::vec2(2.6f, 2.6f);
            glm::vec2 d = glm::normalize(c - p);
            shots.push_back({ "8_storage", eyeAt(p), glm::vec3(d.x, 0.0f, d.y) });
        }
    }

    return shots;
}

bool saveBMP(const std::string& path, int w, int h, const unsigned char* rgb)
{
    int rowSize = (w * 3 + 3) & ~3;
    int dataSize = rowSize * h;
    int fileSize = 54 + dataSize;

    std::ofstream f(path, std::ios::binary);
    if (!f) return false;

    auto put16 = [&](uint16_t v) { f.write((const char*)&v, 2); };
    auto put32 = [&](uint32_t v) { f.write((const char*)&v, 4); };

    f.write("BM", 2);
    put32((uint32_t)fileSize);
    put32(0);
    put32(54);
    put32(40);
    put32((uint32_t)w);
    put32((uint32_t)h);
    put16(1);
    put16(24);
    put32(0);
    put32((uint32_t)dataSize);
    put32(2835); put32(2835);   // ~72 DPI
    put32(0);
    put32(0);

    std::vector<unsigned char> row(rowSize, 0);
    // BMP is bottom-up: the first written row is the bottom of the image.
    // glReadPixels row 0 is the bottom of the window, so write it first.
    for (int y = 0; y < h; ++y)
    {
        const unsigned char* src = rgb + (size_t)y * w * 3;
        for (int x = 0; x < w; ++x)
        {
            row[x * 3 + 0] = src[x * 3 + 2];   // B
            row[x * 3 + 1] = src[x * 3 + 1];   // G
            row[x * 3 + 2] = src[x * 3 + 0];   // R
        }
        f.write((const char*)row.data(), rowSize);
    }
    return true;
}
