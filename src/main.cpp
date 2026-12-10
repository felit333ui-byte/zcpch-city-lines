#include "raylib.h"
#include "raymath.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

// ЗЦПЧ: Ночная магистраль
// A fictional, deliberately arcade-style 3D rail-runner. The player starts
// on the outside of a moving train; all hazards and physics are game abstractions.

namespace {
constexpr float PI_F = 3.14159265358979323846f;
constexpr float ROUTE_LENGTH = 2600.0f;
constexpr int MAX_HITS = 3;

struct Stop { float at; const char* name; Color accent; const char* district; };
struct Obstacle { float at; int lane; int kind; bool passed = false; };
struct Pickup { float at; int lane; bool taken = false; };
struct Building { float x, z, w, h, d; Color color; };

static float ClampF(float v, float lo, float hi) { return std::max(lo, std::min(hi, v)); }
static float LerpF(float a, float b, float t) { return a + (b - a) * t; }
static Color LerpColor(Color a, Color b, float t) {
    t = ClampF(t, 0.0f, 1.0f);
    return Color{(unsigned char)LerpF((float)a.r, (float)b.r, t),
                 (unsigned char)LerpF((float)a.g, (float)b.g, t),
                 (unsigned char)LerpF((float)a.b, (float)b.b, t), 255};
}
static unsigned Hash(unsigned x) {
    x ^= x >> 16; x *= 0x7feb352du; x ^= x >> 15; x *= 0x846ca68bu; x ^= x >> 16; return x;
}
static float Hash01(unsigned x) { return (Hash(x) & 0x00ffffffu) / 16777215.0f; }
static void Box(Vector3 p, Vector3 s, Color c) {
    DrawCubeV(p, s, c);
    DrawCubeWiresV(p, s, Fade(BLACK, 0.16f));
}
static Vector3 LanePosition(float lane, float yOffset = 0.0f) {
    if (lane < 0.0f) {
        float t = ClampF(-lane, 0.0f, 1.0f);
        return Vector3{LerpF(0.0f, -1.92f, t), LerpF(4.78f, 2.55f, t) + yOffset, 0.0f};
    }
    if (lane > 0.0f) {
        float t = ClampF(lane, 0.0f, 1.0f);
        return Vector3{LerpF(0.0f, 1.92f, t), LerpF(4.78f, 2.55f, t) + yOffset, 0.0f};
    }
    return Vector3{0.0f, 4.78f + yOffset, 0.0f};
}
static void DrawTextUI(Font font, bool custom, const char* text, Vector2 pos, float size, Color color) {
    if (custom) DrawTextEx(font, text, pos, size, 1.0f, color);
    else DrawText(text, (int)pos.x, (int)pos.y, (int)size, color);
}
static Font LoadUiFont(bool* loaded) {
    *loaded = false;
    const char* candidates[] = {
        "assets/DejaVuSans.ttf", "C:/Windows/Fonts/arial.ttf", "C:/Windows/Fonts/segoeui.ttf",
        "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
        "/usr/share/fonts/truetype/liberation2/LiberationSans-Regular.ttf",
        "/System/Library/Fonts/Supplemental/Arial.ttf"
    };
    int cps[351]; int n = 0;
    for (int c = 32; c <= 126; ++c) cps[n++] = c;
    for (int c = 0x400; c <= 0x45f; ++c) cps[n++] = c;
    for (int c = 0x460; c <= 0x4ff; ++c) cps[n++] = c;
    for (const char* path : candidates) {
        if (FileExists(path)) {
            Font f = LoadFontEx(path, 30, cps, n);
            if (f.texture.id != 0) { *loaded = true; SetTextureFilter(f.texture, TEXTURE_FILTER_BILINEAR); return f; }
        }
    }
    return GetFontDefault();
}

static void DrawFallbackTrain() {
    // Simple coach fallback if the supplied GLB cannot be loaded.
    Box({0, 2.18f, 0}, {3.55f, 4.3f, 20.0f}, Color{43, 61, 78, 255});
    Box({0, 4.30f, 0}, {3.42f, 0.22f, 19.5f}, Color{67, 87, 105, 255});
    Box({0, 2.88f, 0}, {3.60f, 0.12f, 19.5f}, Color{28, 35, 44, 255});
    for (int side : {-1, 1}) {
        for (int i = -4; i <= 4; ++i) {
            Box({side * 1.79f, 3.30f, i * 1.92f}, {0.045f, 0.80f, 1.38f}, Color{107, 167, 193, 255});
            Box({side * 1.84f, 3.30f, i * 1.92f}, {0.04f, 0.91f, 1.48f}, Color{17, 26, 38, 255});
        }
        for (int i = -1; i <= 1; ++i) DrawCylinder({side * 1.47f, 0.48f, i * 6.2f}, 0.56f, 0.56f, 0.22f, 18, Color{23, 28, 34, 255});
    }
    Box({0, 4.46f, 0}, {3.0f, 0.10f, 18.9f}, Color{35, 45, 54, 255});
}

static void DrawPlayer(Vector3 p, float jump, bool crouch, bool hurt, float t) {
    float bob = std::sin(t * 11.0f) * 0.035f;
    float bodyH = crouch ? 0.62f : 0.92f;
    Color jacket = hurt ? Color{255, 92, 82, 255} : Color{35, 205, 218, 255};
    DrawCylinder({p.x, p.y + 0.12f + jump + bob, p.z}, 0.23f, 0.25f, 0.20f, 10, Color{28, 37, 48, 255});
    Box({p.x, p.y + bodyH * 0.5f + jump + bob, p.z}, {0.50f, bodyH, 0.34f}, jacket);
    DrawSphere({p.x, p.y + bodyH + 0.22f + jump + bob, p.z}, 0.22f, Color{222, 181, 149, 255});
    Box({p.x, p.y + 0.14f + jump + bob, p.z - 0.03f}, {0.48f, 0.15f, 0.38f}, Color{23, 34, 48, 255});
    DrawSphere({p.x - 0.10f, p.y + bodyH * 0.52f + jump + bob, p.z - 0.20f}, 0.085f, Color{245, 198, 155, 255});
    DrawSphere({p.x + 0.10f, p.y + bodyH * 0.52f + jump + bob, p.z - 0.20f}, 0.085f, Color{245, 198, 155, 255});
}

static void DrawCity(float distance, float timeOfDay, bool rainy) {
    Color ground = LerpColor(Color{22, 28, 39, 255}, Color{49, 59, 67, 255}, timeOfDay);
    DrawPlane({0, -0.75f, 0}, {180, 400}, ground);
    // Railway and sleepers sweep toward the camera while the consist stays at the origin.
    Box({0, -0.50f, 0}, {4.65f, 0.18f, 260}, Color{53, 56, 61, 255});
    for (int rail : {-1, 1}) Box({rail * 1.18f, -0.34f, 0}, {0.16f, 0.15f, 260}, Color{151, 160, 166, 255});
    const int base = (int)std::floor(distance / 3.0f);
    for (int i = -12; i < 80; ++i) {
        float z = (base + i) * 3.0f - distance;
        Box({0, -0.40f, z}, {4.05f, 0.10f, 0.24f}, Color{87, 64, 50, 255});
    }
    // City blocks: deterministic per segment so the world feels large without allocating a huge map.
    int seg = (int)std::floor(distance / 24.0f);
    for (int k = -7; k < 34; ++k) {
        int id = seg + k;
        float z = id * 24.0f - distance;
        for (int side : {-1, 1}) {
            unsigned h = Hash((unsigned)(id * 17 + side * 131));
            float w = 7.0f + Hash01(h + 3) * 8.0f;
            float height = 8.0f + Hash01(h + 7) * 39.0f;
            float depth = 11.0f + Hash01(h + 11) * 10.0f;
            float x = side * (19.0f + Hash01(h + 13) * 22.0f);
            Color day = Color{(unsigned char)(42 + Hash01(h + 19) * 28),
                              (unsigned char)(55 + Hash01(h + 23) * 32),
                              (unsigned char)(74 + Hash01(h + 29) * 38), 255};
            Color night = Color{(unsigned char)(16 + Hash01(h + 19) * 14),
                                (unsigned char)(24 + Hash01(h + 23) * 17),
                                (unsigned char)(42 + Hash01(h + 29) * 26), 255};
            Box({x, height * 0.5f - 0.74f, z}, {w, height, depth}, LerpColor(night, day, timeOfDay));
            // lit windows, only on the nearest facade
            if (std::fabs(x) < 39.0f) {
                for (int row = 1; row < (int)(height / 3.4f); ++row) {
                    for (int col = 0; col < 3; ++col) {
                        float wx = x - w * 0.30f + col * w * 0.30f;
                        Color win = (Hash01(h + row * 37 + col * 91) > 0.42f)
                            ? LerpColor(Color{22, 39, 57, 255}, Color{255, 205, 125, 255}, 1.0f - timeOfDay)
                            : Color{40, 62, 77, 255};
                        Box({wx, row * 3.2f - 0.1f, z - depth * 0.5f - 0.07f}, {0.72f, 1.12f, 0.07f}, win);
                    }
                }
            }
        }
    }
    // Lamp poles and overhead portal frames.
    for (int i = -3; i < 23; ++i) {
        float z = i * 15.0f - std::fmod(distance, 15.0f);
        for (int side : {-1, 1}) {
            float x = side * 4.0f;
            DrawCylinder({x, 2.35f, z}, 0.075f, 0.075f, 5.3f, 8, Color{76, 91, 105, 255});
            DrawSphere({x, 5.08f, z}, 0.18f, Color{255, 217, 153, 255});
        }
        if (i % 3 == 0) {
            DrawCylinder({0, 6.0f, z}, 0.06f, 0.06f, 0.8f, 8, Color{87, 100, 114, 255});
            Box({0, 6.42f, z}, {9.0f, 0.12f, 0.12f}, Color{97, 112, 126, 255});
        }
    }
    if (rainy) {
        for (int i = 0; i < 90; ++i) {
            float x = (Hash01((unsigned)i * 23 + (unsigned)(distance * 6)) - 0.5f) * 28.0f;
            float z = Hash01((unsigned)i * 71 + (unsigned)(distance * 3)) * 80.0f - 25.0f;
            DrawLine3D({x, 7.0f, z}, {x - 0.22f, 5.8f, z + 0.3f}, Fade(Color{185, 210, 230, 255}, 0.42f));
        }
    }
}

static void DrawStation(const Stop& s, float z) {
    Color base = Color{38, 54, 70, 255};
    Box({5.5f, 0.0f, z}, {9.0f, 0.42f, 46.0f}, base);
    Box({5.5f, 4.2f, z}, {9.0f, 0.22f, 46.0f}, Color{27, 40, 56, 255});
    for (int i = -2; i <= 2; ++i) {
        DrawCylinder({2.0f, 2.0f, z + i * 8.0f}, 0.12f, 0.12f, 4.0f, 8, Color{99, 123, 142, 255});
    }
    Box({5.5f, 4.55f, z - 11.0f}, {7.4f, 0.20f, 0.24f}, s.accent);
    Box({5.5f, 2.65f, z + 4.0f}, {0.08f, 1.5f, 0.08f}, Color{190, 202, 209, 255});
    DrawSphere({5.5f, 3.55f, z + 4.0f}, 0.22f, s.accent);
}

static void DrawObstacle(const Obstacle& o, float z) {
    Color warning = Color{255, 109, 84, 255};
    if (o.kind == 0) { // abstract side sweep
        float x = o.lane < 0 ? -2.25f : 2.25f;
        Box({x, 3.0f, z}, {0.75f, 2.5f, 1.3f}, warning);
        Box({x, 4.38f, z}, {1.0f, 0.12f, 1.55f}, Color{255, 211, 117, 255});
    } else if (o.kind == 1) { // low overhead bar
        Box({0, 5.0f, z}, {4.7f, 0.35f, 1.25f}, warning);
        Box({0, 5.38f, z}, {4.8f, 0.12f, 1.4f}, Color{255, 205, 104, 255});
    } else if (o.kind == 2) { // roof obstacle
        Box({0, 5.2f, z}, {1.25f, 0.95f, 1.25f}, Color{188, 81, 80, 255});
        Box({0, 5.72f, z}, {1.5f, 0.10f, 1.5f}, Color{255, 186, 100, 255});
    } else { // neighboring train: stylized moving wall
        Box({o.lane * 2.0f, 2.85f, z}, {2.4f, 4.8f, 6.5f}, Color{77, 100, 119, 255});
        for (int k = -1; k <= 1; ++k) Box({o.lane * 2.0f, 3.45f, z + k * 1.7f}, {2.45f, 0.65f, 0.08f}, Color{139, 192, 209, 255});
    }
    DrawSphere({o.lane * 1.65f, 6.25f, z}, 0.10f, Color{255, 64, 55, 255});
}

static void DrawHud(Font font, bool custom, int width, int height, float distance,
                    float stamina, int score, int hits, int lane, int stopIndex,
                    const Stop* stops, bool paused, bool mapOpen, bool crashed,
                    bool started, bool crouching, bool rainy, float speed) {
    DrawRectangleGradientV(0, 0, width, 116, Fade(Color{5, 12, 24, 255}, 0.96f), Fade(Color{5, 12, 24, 255}, 0.10f));
    DrawTextUI(font, custom, "ЗЦПЧ  /  НОЧНАЯ МАГИСТРАЛЬ", {24, 17}, 27, RAYWHITE);
    DrawTextUI(font, custom, TextFormat("МАРШРУТ: %s", stops[stopIndex].name), {27, 57}, 19, stops[stopIndex].accent);
    DrawTextUI(font, custom, TextFormat("%04.0f м", distance), {width - 195.0f, 17}, 27, RAYWHITE);
    DrawTextUI(font, custom, TextFormat("ОЧКИ: %06d", score), {width - 195.0f, 57}, 19, Color{255, 211, 112, 255});
    DrawRectangle(26, 127, 210, 12, Fade(BLACK, 0.55f));
    DrawRectangle(26, 127, (int)(210.0f * stamina / 100.0f), 12, Color{69, 219, 171, 255});
    DrawTextUI(font, custom, "ВЫНОСЛИВОСТЬ", {26, 145}, 14, Fade(WHITE, 0.88f));
    for (int i = 0; i < MAX_HITS; ++i) {
        DrawCircle(width - 90 + i * 24, 137, 8, i < MAX_HITS - hits ? Color{255, 104, 90, 255} : Fade(WHITE, 0.18f));
    }
    DrawTextUI(font, custom, TextFormat("ПОЛОЖЕНИЕ: %s", lane == 0 ? "КРЫША" : (lane < 0 ? "ЛЕВАЯ СТОРОНА" : "ПРАВАЯ СТОРОНА")), {26.0f, (float)height - 61.0f}, 15, Fade(WHITE, 0.92f));
    DrawTextUI(font, custom, TextFormat("СКОРОСТЬ: %02.0f", speed), {26.0f, (float)height - 39.0f}, 14, Fade(WHITE, 0.72f));
    DrawTextUI(font, custom, "A/D — СЕКТОР   SPACE — ПРЫЖОК   S — ПРИГНУТЬСЯ   SHIFT — РЫВОК   M — КАРТА   ESC — ПАУЗА", {26.0f, (float)height - 22.0f}, 13, Fade(WHITE, 0.82f));
    if (rainy) DrawTextUI(font, custom, "ДОЖДЬ", {width - 86.0f, 164}, 13, Color{172, 212, 240, 255});
    if (!started) {
        DrawRectangle(0, 0, width, height, Fade(Color{4, 8, 17, 255}, 0.72f));
        DrawTextUI(font, custom, "ЗЦПЧ: НОЧНАЯ МАГИСТРАЛЬ", {width * 0.5f - 280, height * 0.31f}, 34, RAYWHITE);
        DrawTextUI(font, custom, "АРКАДНЫЙ ЗАЕЗД ПО БОЛЬШОМУ ГОРОДУ", {width * 0.5f - 250, height * 0.40f}, 18, Color{92, 217, 236, 255});
        DrawTextUI(font, custom, "A/D — перемещение по секторам состава", {width * 0.5f - 205, height * 0.51f}, 17, RAYWHITE);
        DrawTextUI(font, custom, "SPACE — прыжок     S — пригнуться     SHIFT — рывок", {width * 0.5f - 250, height * 0.55f}, 17, RAYWHITE);
        DrawTextUI(font, custom, "Нажми ENTER, чтобы начать", {width * 0.5f - 175, height * 0.66f}, 22, Color{255, 214, 125, 255});
    }
    if (mapOpen) {
        DrawRectangle(0, 0, width, height, Fade(BLACK, 0.72f));
        DrawRectangle(width / 2 - 390, height / 2 - 225, 780, 450, Color{12, 24, 41, 247});
        DrawTextUI(font, custom, "СХЕМА ЛИНИИ / CITY NETWORK", {width / 2.0f - 265, height / 2.0f - 190}, 24, RAYWHITE);
        DrawLine(width / 2 - 320, height / 2, width / 2 + 320, height / 2, Color{67, 183, 213, 255});
        for (int i = 0; i < 7; ++i) {
            int x = width / 2 - 310 + i * 103;
            DrawCircle(x, height / 2, 9, stops[i].accent);
            DrawTextUI(font, custom, stops[i].name, {x - 43.0f, height / 2.0f + 25}, 13, RAYWHITE);
            DrawTextUI(font, custom, stops[i].district, {x - 40.0f, height / 2.0f + 46}, 11, Fade(WHITE, 0.62f));
        }
        DrawTextUI(font, custom, "M — ЗАКРЫТЬ КАРТУ", {width / 2.0f - 110, height / 2.0f + 178}, 16, Fade(WHITE, 0.8f));
    }
    if (paused) {
        DrawRectangle(0, 0, width, height, Fade(BLACK, 0.65f));
        DrawTextUI(font, custom, "ПАУЗА", {width / 2.0f - 65, height / 2.0f - 25}, 36, RAYWHITE);
        DrawTextUI(font, custom, "ESC — ПРОДОЛЖИТЬ", {width / 2.0f - 105, height / 2.0f + 24}, 17, Fade(WHITE, 0.8f));
    }
    if (crashed) {
        DrawRectangle(0, 0, width, height, Fade(Color{35, 5, 9, 255}, 0.78f));
        DrawTextUI(font, custom, "ЗАЕЗД ОКОНЧЕН", {width / 2.0f - 145, height / 2.0f - 48}, 34, Color{255, 126, 112, 255});
        DrawTextUI(font, custom, TextFormat("РЕЗУЛЬТАТ: %d ОЧКОВ", score), {width / 2.0f - 150, height / 2.0f + 5}, 19, RAYWHITE);
        DrawTextUI(font, custom, "R — ПОВТОРИТЬ", {width / 2.0f - 110, height / 2.0f + 48}, 18, Color{255, 218, 135, 255});
    }
    (void)crouching;
}
}

int main() {
    SetConfigFlags(FLAG_MSAA_4X_HINT | FLAG_WINDOW_RESIZABLE | FLAG_VSYNC_HINT);
    InitWindow(1600, 900, "ЗЦПЧ: Ночная магистраль | raylib");
    SetTargetFPS(120);
    SetExitKey(KEY_NULL);

    bool fontLoaded = false;
    Font uiFont = LoadUiFont(&fontLoaded);
    Shader post = LoadShader(0, "shaders/city_lighting.fs");
    Model train = {0};
    bool trainLoaded = false;
    if (FileExists("assets/commuter_train.glb")) {
        train = LoadModel("assets/commuter_train.glb");
        trainLoaded = train.meshCount > 0;
    }

    const Stop stops[7] = {
        {0, "ЦЕНТРАЛЬНАЯ", Color{72, 210, 240, 255}, "ЦЕНТР"},
        {360, "СТАРЫЙ ГОРОД", Color{255, 182, 91, 255}, "ИСТОРИЧЕСКИЙ РАЙОН"},
        {735, "ПОРТОВАЯ", Color{100, 224, 180, 255}, "ПОРТ"},
        {1100, "ИНДУСТРИАЛЬНАЯ", Color{255, 126, 112, 255}, "ПРОМЗОНА"},
        {1510, "СОСНОВЫЙ БОР", Color{141, 222, 158, 255}, "ПРИГОРОД"},
        {1950, "АЭРОПОРТ", Color{191, 157, 255, 255}, "АЭРОПОРТ"},
        {2350, "НОВАЯ ЛИНИЯ", Color{91, 191, 255, 255}, "НОВЫЙ ГОРОД"}
    };

    std::vector<Obstacle> obstacles;
    std::vector<Pickup> pickups;
    unsigned seed = 0x1234abcd;
    auto rnd = [&seed]() { seed = seed * 1664525u + 1013904223u; return (seed >> 8) * (1.0f / 16777216.0f); };
    for (int i = 0; i < 96; ++i) {
        float at = 55.0f + i * 26.0f + rnd() * 9.0f;
        int lane = (int)(rnd() * 3.0f) - 1;
        int kind = (int)(rnd() * 4.0f);
        if (kind == 1 || kind == 2) lane = 0;
        if (kind == 0 && lane == 0) lane = (rnd() < 0.5f ? -1 : 1);
        if (kind == 3 && lane == 0) lane = 1;
        obstacles.push_back({at, lane, kind, false});
        if (i % 2 == 0) pickups.push_back({at - 9.0f, (int)(rnd() * 3.0f) - 1, false});
    }
    // Dense scripted city gate sections and station approaches.
    for (int s = 0; s < 7; ++s) {
        float at = stops[s].at + 90.0f;
        for (int k = 0; k < 4; ++k) obstacles.push_back({at + k * 5.5f, (k % 2) ? 1 : -1, k % 3, false});
    }

    Camera3D camera{};
    camera.position = {7.5f, 9.0f, -15.0f};
    camera.target = {0.0f, 3.5f, 2.0f};
    camera.up = {0, 1, 0};
    camera.fovy = 62.0f;
    camera.projection = CAMERA_PERSPECTIVE;

    float distance = 0.0f;
    float speed = 16.0f;
    float stamina = 100.0f;
    float jumpY = 0.0f, jumpV = 0.0f;
    float laneBlend = 0.0f;
    float time = 0.0f;
    float shake = 0.0f;
    float hurtFlash = 0.0f;
    int lane = 0, score = 0, hits = 0, stopIndex = 0;
    bool grounded = true, started = false, paused = false, mapOpen = false, crashed = false;
    bool rainy = false;
    int weatherCycle = 0;

    while (!WindowShouldClose()) {
        float dt = std::min(GetFrameTime(), 0.033f);
        time += dt;
        if (IsKeyPressed(KEY_M)) mapOpen = !mapOpen;
        if (IsKeyPressed(KEY_ESCAPE) && started && !crashed) paused = !paused;
        if (!started && IsKeyPressed(KEY_ENTER)) started = true;
        if (crashed && IsKeyPressed(KEY_R)) {
            distance = 0; speed = 16; stamina = 100; jumpY = jumpV = 0; laneBlend = 0;
            lane = 0; score = 0; hits = 0; stopIndex = 0; shake = hurtFlash = 0;
            grounded = true; crashed = false; paused = false; started = true;
            for (auto& o : obstacles) o.passed = false;
            for (auto& p : pickups) p.taken = false;
        }

        if (started && !paused && !crashed) {
            bool boost = IsKeyDown(KEY_LEFT_SHIFT);
            bool crouching = IsKeyDown(KEY_S) || IsKeyDown(KEY_DOWN);
            if (IsKeyPressed(KEY_A) || IsKeyPressed(KEY_LEFT)) lane = std::max(-1, lane - 1);
            if (IsKeyPressed(KEY_D) || IsKeyPressed(KEY_RIGHT)) lane = std::min(1, lane + 1);
            if (IsKeyPressed(KEY_SPACE) && grounded && !crouching) { jumpV = 8.7f; grounded = false; }
            if (IsKeyPressed(KEY_W) && lane != 0) lane = 0;

            float targetSpeed = boost && stamina > 2.0f ? 21.0f : 16.0f;
            if (stamina <= 0.0f) targetSpeed = 12.0f;
            speed = LerpF(speed, targetSpeed, dt * 2.0f);
            distance += speed * dt;
            stamina = ClampF(stamina + (boost ? -17.0f : 7.5f) * dt, 0.0f, 100.0f);
            if (!grounded) { jumpV -= 23.0f * dt; jumpY += jumpV * dt; if (jumpY <= 0.0f) { jumpY = 0; jumpV = 0; grounded = true; } }
            laneBlend = LerpF(laneBlend, (float)lane, ClampF(dt * 8.0f, 0.0f, 1.0f));
            shake = std::max(0.0f, shake - dt * 2.5f);
            hurtFlash = std::max(0.0f, hurtFlash - dt * 1.8f);

            for (auto& p : pickups) {
                float dz = p.at - distance;
                if (!p.taken && std::fabs(dz) < 1.8f && p.lane == lane) { p.taken = true; score += 100; stamina = ClampF(stamina + 5.0f, 0, 100); }
            }
            bool crouchingNow = crouching;
            for (auto& o : obstacles) {
                float dz = o.at - distance;
                if (!o.passed && dz < -2.5f) { o.passed = true; continue; }
                if (!o.passed && std::fabs(dz) < 1.45f) {
                    bool laneHit = (o.kind == 1) ? (lane == 0) : (o.kind == 3 ? lane == o.lane : lane == o.lane);
                    bool avoided = (o.kind == 1 && crouchingNow) || (o.kind == 2 && jumpY > 0.7f) || (o.kind == 0 && lane != o.lane);
                    if (laneHit && !avoided) {
                        o.passed = true; ++hits; stamina = ClampF(stamina - 29.0f, 0, 100); shake = 1.0f; hurtFlash = 1.0f;
                        distance = std::max(0.0f, distance - 8.0f);
                        if (hits >= MAX_HITS || stamina <= 0.1f) crashed = true;
                    } else if (!o.passed) { o.passed = true; score += 35; }
                }
            }
            score += (int)(dt * (boost ? 18.0f : 10.0f));
            for (int i = 0; i < 7; ++i) if (distance >= stops[i].at) stopIndex = i;
            if (distance > ROUTE_LENGTH) crashed = true;
            if ((int)(distance / 500.0f) != weatherCycle) { weatherCycle = (int)(distance / 500.0f); rainy = (weatherCycle % 2) == 1; }
        }

        float day = 0.42f + 0.28f * std::sin(time * 0.08f - 1.1f);
        Color skyNight{9, 15, 30, 255};
        Color skyDay{87, 125, 153, 255};
        Color sky = LerpColor(skyNight, skyDay, day);
        Vector3 player = LanePosition(laneBlend, jumpY);
        player.z = -0.3f;
        camera.target = {player.x * 0.45f, player.y + 0.35f, 2.0f};
        camera.position = {player.x + 7.0f + std::sin(time * 1.5f) * 0.12f, player.y + 6.2f,
                           -13.5f - (lane == 0 ? 0.0f : 1.0f)};
        if (shake > 0.0f) { camera.position.x += std::sin(time * 47.0f) * shake * 0.22f; camera.position.y += std::cos(time * 39.0f) * shake * 0.15f; }

        BeginDrawing();
        ClearBackground(sky);
        if (post.id > 0) BeginShaderMode(post);
        BeginMode3D(camera);
        DrawCity(distance, day, rainy);
        for (int i = 0; i < 7; ++i) {
            float z = stops[i].at - distance;
            if (std::fabs(z) < 80.0f) DrawStation(stops[i], z);
        }
        // Three connected coaches make the train feel like a continuous consist.
        if (trainLoaded) {
            DrawModelEx(train, {0, 0.0f, -20.0f}, {0, 1, 0}, 0.0f, {1, 1, 1}, WHITE);
            DrawModelEx(train, {0, 0.0f, 0.0f}, {0, 1, 0}, 0.0f, {1, 1, 1}, WHITE);
            DrawModelEx(train, {0, 0.0f, 20.0f}, {0, 1, 0}, 0.0f, {1, 1, 1}, WHITE);
        } else {
            DrawFallbackTrain();
        }
        // Dynamic route objects slide toward the player as the train advances.
        for (const auto& o : obstacles) {
            float z = o.at - distance;
            if (!o.passed && z > -3.0f && z < 85.0f) DrawObstacle(o, z);
        }
        for (const auto& p : pickups) {
            float z = p.at - distance;
            if (!p.taken && z > -2.0f && z < 75.0f) {
                Vector3 pos = LanePosition((float)p.lane);
                pos.y += (p.lane == 0 ? 0.25f : 0.28f);
                pos.z = z;
                DrawCylinderWires(pos, 0.42f, 0.42f, 0.13f, 18, Color{255, 211, 100, 255});
                DrawSphere(pos, 0.15f, Color{255, 223, 134, 255});
            }
        }
        DrawPlayer(player, 0.0f, IsKeyDown(KEY_S) || IsKeyDown(KEY_DOWN), hurtFlash > 0, time);
        EndMode3D();
        if (post.id > 0) EndShaderMode();
        int w = GetScreenWidth(), h = GetScreenHeight();
        DrawHud(uiFont, fontLoaded, w, h, distance, stamina, score, hits, lane, stopIndex,
                stops, paused, mapOpen, crashed, started, IsKeyDown(KEY_S), rainy, speed);
        if (hurtFlash > 0.0f) DrawRectangle(0, 0, w, h, Fade(Color{255, 52, 45, 255}, hurtFlash * 0.12f));
        EndDrawing();
        SetWindowTitle(TextFormat("ЗЦПЧ: Ночная магистраль | %04.0f м | %d pts", distance, score));
    }

    if (trainLoaded) UnloadModel(train);
    if (post.id > 0) UnloadShader(post);
    if (fontLoaded) UnloadFont(uiFont);
    CloseWindow();
    return 0;
}
