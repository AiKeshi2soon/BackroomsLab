// ============================================================
//  Backrooms Lab - Level 0
//  First-person low-horror backrooms scene.
//  OpenGL 3.3 core + GLFW + GLAD + GLM, procedural everything.
//
//  Controls:
//    WASD            move        Shift  sprint
//    Mouse           look around
//    ESC             release / capture mouse (click to recapture)
//    F               toggle minimap
//
//  Command line:
//    --seed N        fixed random seed (default: time-based)
//    --shots DIR     headless render of 8 report screenshots into DIR
// ============================================================

#define NOMINMAX
#include <glad/glad.h>
#include <GLFW/glfw3.h>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include "Shader.h"
#include "Camera.h"
#include "maze.h"
#include "scene.h"
#include "minimap.h"
#include "shots.h"

#include <iostream>
#include <fstream>
#include <string>
#include <vector>
#include <chrono>
#include <cstring>
#include <cmath>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

// ------------------------------------------------------------ globals

static Camera   camera;
static bool     cursorLocked = true;
static bool     firstMouse   = true;
static float    lastMX = 0.0f, lastMY = 0.0f;
static int      winW = 1280, winH = 720;
static bool     showMinimap = true;

// ------------------------------------------------------------ callbacks

static void framebufferSizeCallback(GLFWwindow*, int w, int h)
{
    winW = w; winH = h;
    glViewport(0, 0, w, h);
}

static void mouseCallback(GLFWwindow*, double x, double y)
{
    if (!cursorLocked) return;
    if (firstMouse) { lastMX = (float)x; lastMY = (float)y; firstMouse = false; }
    camera.ProcessMouseMovement((float)x - lastMX, lastMY - (float)y);
    lastMX = (float)x; lastMY = (float)y;
}

static void mouseButtonCallback(GLFWwindow* window, int button, int action, int)
{
    if (button == GLFW_MOUSE_BUTTON_LEFT && action == GLFW_PRESS && !cursorLocked)
    {
        cursorLocked = true;
        firstMouse = true;
        glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
    }
}

static void keyCallback(GLFWwindow* window, int key, int, int action, int)
{
    if (key == GLFW_KEY_ESCAPE && action == GLFW_PRESS)
    {
        cursorLocked = false;
        glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_NORMAL);
    }
    if (key == GLFW_KEY_F && action == GLFW_PRESS)
        showMinimap = !showMinimap;
}

// ------------------------------------------------------------ collision

// Push a circle (player) out of every solid cell it overlaps.
static glm::vec2 resolveCircle(const Maze& m, glm::vec2 p, float r)
{
    float S = m.cellSize;
    for (int iter = 0; iter < 3; ++iter)
    {
        glm::ivec2 c = m.cellOf(p);
        for (int dj = -1; dj <= 1; ++dj)
            for (int di = -1; di <= 1; ++di)
            {
                int i = c.x + di, j = c.y + dj;
                if (m.isOpen(i, j)) continue;
                float x0 = i * S, x1 = x0 + S, z0 = j * S, z1 = z0 + S;
                glm::vec2 n = glm::clamp(p, glm::vec2(x0, z0), glm::vec2(x1, z1));
                glm::vec2 d = p - n;
                float dl = glm::length(d);
                if (dl < r)
                {
                    if (dl > 1e-4f)
                        p = n + d / dl * r;
                    else
                    {
                        float px = (p.x < (x0 + x1) * 0.5f) ? (x0 - r - p.x) : (p.x - x1 - r);
                        float pz = (p.y < (z0 + z1) * 0.5f) ? (z0 - r - p.y) : (p.y - z1 - r);
                        if (std::fabs(px) < std::fabs(pz)) p.x += px; else p.y += pz;
                    }
                }
            }
    }
    return p;
}

// ------------------------------------------------------------ input / movement

static void processMovement(GLFWwindow* window, const Maze& m, float dt)
{
    if (!cursorLocked) return;

    float speed = camera.MovementSpeed;
    if (glfwGetKey(window, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS) speed *= 1.7f;

    glm::vec3 frontXZ = glm::normalize(glm::vec3(camera.Front.x, 0.0f, camera.Front.z) + glm::vec3(1e-6f));
    glm::vec3 rightXZ = glm::normalize(glm::vec3(camera.Right.x, 0.0f, camera.Right.z) + glm::vec3(1e-6f));

    glm::vec3 move(0.0f);
    if (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS) move += frontXZ;
    if (glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS) move -= frontXZ;
    if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS) move -= rightXZ;
    if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS) move += rightXZ;
    if (glm::length(move) > 0.01f) move = glm::normalize(move) * speed * dt;

    glm::vec2 np(camera.Position.x + move.x, camera.Position.z + move.z);
    np = resolveCircle(m, np, 0.35f);

    // never escape the walkable area
    if (m.pointOpen(np))
    {
        camera.Position.x = np.x;
        camera.Position.z = np.y;
        camera.Position.y = m.floorY(np.x, np.y) + 1.65f;
    }
}

// ------------------------------------------------------------ rendering

static void renderFrame(GLFWwindow* window, const Maze& m, Scene& scene, Minimap& minimap,
                        Shader& sceneShader, Shader& miniShader, float time)
{
    int fbW, fbH;
    glfwGetFramebufferSize(window, &fbW, &fbH);
    glViewport(0, 0, fbW, fbH);

    glEnable(GL_DEPTH_TEST);
    glClearColor(0.075f, 0.060f, 0.045f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    glm::mat4 proj = glm::perspective(glm::radians(camera.Zoom), (float)fbW / (float)fbH, 0.05f, 90.0f);

    sceneShader.use();
    sceneShader.setMat4("uProj", proj);
    sceneShader.setMat4("uView", camera.GetViewMatrix());
    sceneShader.setVec3("uCamPos", camera.Position);
    sceneShader.setFloat("uTime", time);
    sceneShader.setVec2("uScreenSize", glm::vec2((float)fbW, (float)fbH));
    scene.applyUniforms(sceneShader);

    scene.draw(sceneShader);
    scene.drawFigure(sceneShader, time, camera.Position);

    if (showMinimap)
        minimap.draw(m, miniShader, camera.Position, camera.Front, scene.fixtures, fbW, fbH);

    glViewport(0, 0, fbW, fbH);
    glDisable(GL_BLEND);
    glEnable(GL_DEPTH_TEST);
}

// ------------------------------------------------------------ helpers

static bool fileExists(const std::string& p)
{
    std::ifstream f(p);
    return f.good();
}

static std::string findShaderDir()
{
#ifdef _WIN32
    char buf[2048];
    GetModuleFileNameA(NULL, buf, sizeof(buf));
    std::string exe(buf);
    size_t pos = exe.find_last_of("\\/");
    std::string dir = (pos == std::string::npos) ? "" : exe.substr(0, pos + 1);
    if (fileExists(dir + "shaders/scene.vert")) return dir + "shaders/";
    if (fileExists(dir + "../shaders/scene.vert")) return dir + "../shaders/";
#endif
    if (fileExists("shaders/scene.vert")) return "shaders/";
    return "";
}

// ------------------------------------------------------------ main

int main(int argc, char** argv)
{
    unsigned seed = 0;
    bool fixedSeed = false;
    std::string shotsDir;
    for (int i = 1; i < argc; ++i)
    {
        if (!strcmp(argv[i], "--seed") && i + 1 < argc) { seed = (unsigned)std::stoul(argv[++i]); fixedSeed = true; }
        else if (!strcmp(argv[i], "--shots") && i + 1 < argc) shotsDir = argv[++i];
    }
    if (!fixedSeed) seed = (unsigned)time(nullptr);

    // ---------------- window ----------------
    glfwInit();
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_SAMPLES, 4);
    glfwWindowHint(GLFW_VISIBLE, shotsDir.empty() ? GLFW_TRUE : GLFW_FALSE);

    GLFWwindow* window = glfwCreateWindow(winW, winH, "Backrooms Lab - Level 0", NULL, NULL);
    if (!window)
    {
        std::cerr << "Failed to create GLFW window" << std::endl;
        glfwTerminate();
        return -1;
    }
    glfwMakeContextCurrent(window);
    glfwSetFramebufferSizeCallback(window, framebufferSizeCallback);
    glfwSetCursorPosCallback(window, mouseCallback);
    glfwSetMouseButtonCallback(window, mouseButtonCallback);
    glfwSetKeyCallback(window, keyCallback);
    if (!shotsDir.empty()) glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_HIDDEN);

    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress))
    {
        std::cerr << "Failed to initialize GLAD" << std::endl;
        return -1;
    }

    glEnable(GL_MULTISAMPLE);

    // ---------------- world ----------------
    Maze maze;
    maze.generate(seed);

    int maxRun = 0;
    {
        glm::ivec2 cell, dir;
        if (maze.findLongestRun(cell, dir))
        {
            glm::ivec2 cur = cell;
            while (maze.isOpen(cur.x, cur.y)) { maxRun++; cur += dir; }
        }
    }
    std::cout << "[maze] seed=" << seed
              << " openCells=" << maze.openCells().size()
              << " corridors=" << maze.corridorCount()
              << " ramps=" << maze.rampCount()
              << " maxRun=" << maxRun
              << " branches=" << (maze.hasBranch() ? "yes" : "no")
              << std::endl;

    Scene scene;

    // spawn point: a random open cell
    {
        std::mt19937 rng(seed ^ 0x9E3779B9u);
        auto cells = maze.openCells();
        glm::ivec2 sc = cells[rng() % cells.size()];
        glm::vec2 sp = maze.cellCenter(sc.x, sc.y);
        scene.spawnPos = sp;
        scene.spawnYaw = (float)(rng() % 628) / 100.0f;
        camera = Camera(glm::vec3(sp.x, maze.floorY(sp.x, sp.y) + 1.65f, sp.y),
                        glm::vec3(0.0f, 1.0f, 0.0f), scene.spawnYaw - 180.0f);
    }

    // the silhouette: pick the dead end farthest from the player (before
    // scene.build so a backlight fixture can be placed in its corridor)
    {
        static const glm::ivec2 dirs[4] = { {1,0}, {-1,0}, {0,1}, {0,-1} };
        auto ends = maze.deadEnds();
        glm::ivec2 best(-1);
        float bestD = -1.0f;
        for (auto& e : ends)
        {
            glm::vec2 c = maze.cellCenter(e.x, e.y);
            float d = glm::length(c - scene.spawnPos);
            if (d > 15.0f && d > bestD) { bestD = d; best = e; }
        }
        if (bestD < 0.0f)
        {
            for (auto& e : ends)
            {
                glm::vec2 c = maze.cellCenter(e.x, e.y);
                float d = glm::length(c - scene.spawnPos);
                if (d > 8.0f && d > bestD) { bestD = d; best = e; }
            }
        }
        if (best.x >= 0)
        {
            scene.figureHome = best;
            for (auto& dd : dirs)
                if (maze.isOpen(best.x + dd.x, best.y + dd.y)) scene.figureDir = dd;
            scene.figurePos = maze.cellCenter(best.x, best.y);
            scene.figureVisible = true;
        }
    }

    scene.build(maze, seed);

    Minimap minimap;
    minimap.build(maze);

    // ---------------- shaders ----------------
    std::string shaderDir = findShaderDir();
    if (shaderDir.empty())
    {
        std::cerr << "Cannot find the shaders/ directory (looked next to the exe and in cwd)." << std::endl;
        return -1;
    }
    std::cout << "[shaders] " << shaderDir << std::endl;

    Shader sceneShader((shaderDir + "scene.vert").c_str(), (shaderDir + "scene.frag").c_str());
    Shader miniShader((shaderDir + "minimap.vert").c_str(), (shaderDir + "minimap.frag").c_str());
    if (!sceneShader.ok() || !miniShader.ok())
    {
        std::cerr << "Shader compile/link failed." << std::endl;
        return -1;
    }

    // ---------------- screenshot mode ----------------
    if (!shotsDir.empty())
    {
        std::vector<ShotSpec> shots = buildShots(maze, scene);
        std::cout << "[shots] " << shots.size() << " views" << std::endl;

        std::vector<unsigned char> pixels((size_t)winW * winH * 3);
        for (size_t i = 0; i < shots.size(); ++i)
        {
            camera.Position = shots[i].pos;
            camera.LookAt(shots[i].dir);
            float t = (shots[i].time >= 0.0f) ? shots[i].time : (float)i * 0.37f + 0.13f;
            scene.updateFigure(camera.Position, maze, t);
            renderFrame(window, maze, scene, minimap, sceneShader, miniShader, t);
            glFinish();
            glReadPixels(0, 0, winW, winH, GL_RGB, GL_UNSIGNED_BYTE, pixels.data());

            std::string path = shotsDir + "/" + shots[i].name + ".bmp";
            if (saveBMP(path, winW, winH, pixels.data()))
                std::cout << "[shot] saved " << path << std::endl;
        }
        glfwDestroyWindow(window);
        glfwTerminate();
        std::cout << "[shots] done" << std::endl;
        return 0;
    }

    // ---------------- main loop ----------------
    glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);

    auto lastT = std::chrono::steady_clock::now();
    double fpsAcc = 0.0;
    int    fpsFrames = 0;
    double fps = 0.0;
    double titleAcc = 0.0;
    double time = 0.0;

    while (!glfwWindowShouldClose(window))
    {
        auto now = std::chrono::steady_clock::now();
        float dt = std::chrono::duration<float>(now - lastT).count();
        lastT = now;
        dt = std::min(dt, 0.1f);
        time += dt;

        processMovement(window, maze, dt);
        scene.updateFigure(camera.Position, maze, (float)time);
        renderFrame(window, maze, scene, minimap, sceneShader, miniShader, (float)time);
        glfwSwapBuffers(window);
        glfwPollEvents();

        // FPS
        fpsAcc += dt;
        fpsFrames++;
        if (fpsAcc >= 0.5)
        {
            fps = (double)fpsFrames / fpsAcc;
            fpsAcc = 0.0;
            fpsFrames = 0;
        }

        // window title: FPS + camera position, refreshed periodically
        titleAcc += dt;
        if (titleAcc >= 0.25)
        {
            titleAcc = 0.0;
            char title[256];
            snprintf(title, sizeof(title),
                     "Backrooms Lab - Level 0 | FPS: %.1f | Pos: (%.2f, %.2f, %.2f) | seed: %u",
                     fps, camera.Position.x, camera.Position.y, camera.Position.z, seed);
            glfwSetWindowTitle(window, title);
        }
    }

    glfwDestroyWindow(window);
    glfwTerminate();
    return 0;
}
