#include "engine/engine.hpp"

using namespace pro;

struct Demo : Game {
    Actions input;
    Texture2D* tex = nullptr;
    Model* ship = nullptr;
    PostEffect *pixel = nullptr, *poster = nullptr, *vignette = nullptr;
    Vector2 pos{200.f, 200.f};
    float angle = 0.f, t = 0.f;
    int lamp = -1;

    void load() override {
        // Missing files fall back to a magenta checkerboard / unit cube, so this runs with no assets.
        tex  = &assets.texture("player.png");
        ship = &assets.model("ship.obj");

        // Materials: create by name, assign to a model (or override per draw call).
        materials.create("gold",   {.albedo = GOLD, .specular = 1.0f, .shininess = 96.f});
        materials.create("rubber", {.albedo = {200, 60, 60, 255}, .specular = 0.05f, .shininess = 8.f});
        materials.create("glow",   {.albedo = YELLOW, .emissive = {255, 220, 120, 255}, .lit = false});
        materials.assign(*ship, "gold");

        // Lights.
        lighting.ambient = {35, 35, 50, 255};
        lighting.add(dirLight({-1.f, -2.f, -1.f}, {255, 244, 229, 255}, 0.8f));
        lamp = lighting.add(pointLight({0.f, 1.5f, 3.f}, {255, 160, 80, 255}, 1.5f, 12.f));

        // Full-screen effects (toggle with 1/2/3).
        pixel    = &post.add(PostFx::Pixelate).set("blockSize", 3.f);
        poster   = &post.add(PostFx::Posterize).set("levels", 6.f);
        vignette = &post.add(PostFx::Vignette);
        pixel->enabled = poster->enabled = false;

        input.key("move_x", KEY_D, +1).key("move_x", KEY_A, -1).padAxis("move_x", GAMEPAD_AXIS_LEFT_X);
        input.key("move_y", KEY_S, +1).key("move_y", KEY_W, -1).padAxis("move_y", GAMEPAD_AXIS_LEFT_Y);
        input.key("toggle_lamp", KEY_SPACE).padButton("toggle_lamp", GAMEPAD_BUTTON_RIGHT_FACE_DOWN);
    }

    void update(float dt) override {
        t += dt;
        angle += 30.f * dt;
        pos = Vector2Add(pos, Vector2Scale(input.vec("move_x", "move_y"), 250.f * dt));

        lighting[lamp].position = {cosf(t) * 4.f, 1.5f, sinf(t) * 4.f};  // orbiting lamp
        if (input.pressed("toggle_lamp")) lighting[lamp].enabled = !lighting[lamp].enabled;

        if (IsKeyPressed(KEY_ONE))   pixel->enabled = !pixel->enabled;
        if (IsKeyPressed(KEY_TWO))   poster->enabled = !poster->enabled;
        if (IsKeyPressed(KEY_THREE)) vignette->enabled = !vignette->enabled;

        UpdateCamera(&camera3d, CAMERA_ORBITAL);
    }

    void draw3D() override {
        draw::grid();
        draw::model(*ship, {0.f, 0.5f, 0.f}, {angle * 0.5f, angle, 0.f}, {1.f, 1.f, 1.f});                // assigned: gold
        draw::model(*ship, {2.5f, 0.5f, 0.f}, {0.f, -angle, 0.f}, {1.f, 0.5f, 2.f}, WHITE, &materials.get("rubber"));                  // override: rubber
        draw::model(*ship, lighting[lamp].position, 0.25f, WHITE, &materials.get("glow"));             // lamp marker
    }

    void draw2D() override {
        draw::sprite(*tex, pos);
    }

    void drawUI() override {
        DrawFPS(10, 10);
        DrawText("WASD: sprite   Space: lamp on/off   1: pixelate  2: posterize  3: vignette", 10, 36, 20, RAYWHITE);
    }
};

int main() {
    return run<Demo>({.title = "Engine demo"});
}
