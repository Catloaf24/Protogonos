#include "engine/engine.hpp"

using namespace pro;

// ---- plain data component: no hooks, costs nothing per frame ----
struct Health { int hp = 100; };

// ---- behaviours: ordinary components that happen to define hooks ----
struct Spinner : Behavior {
    Vector3 degPerSec{0.f, 45.f, 0.f};
    void update(float dt) {
        auto& t = get<Transform3D>();
        t.rotation = Vector3Add(t.rotation, Vector3Scale(degPerSec, dt));
    }
};

struct PlayerController : Behavior {
    Actions* input = nullptr;
    float speed = 4.f;
    Transform3D* tr = nullptr;
    void start() { tr = &get<Transform3D>(); }                 // cache sibling once; pointers stay valid
    void update(float dt) {
        const Vector2 d = input->vec("move_x", "move_y");
        tr->position.x += d.x * speed * dt;
        tr->position.z += d.y * speed * dt;
    }
};

struct Lifetime : Behavior {
    float seconds = 1.f;
    void update(float dt) { if ((seconds -= dt) <= 0.f) destroy(); }
    void onDestroy() { TraceLog(LOG_INFO, "Lifetime: entity %d expired", self); }
};

struct Spawner : Behavior {
    Model* model = nullptr;
    float every = 0.4f, timer = 0.f;
    void update(float dt) {
        if ((timer -= dt) > 0.f) return;
        timer = every;
        Entity e = scene->create();
        scene->add<Transform3D>(e, Transform3D{.position = {(float)GetRandomValue(-4, 4), 3.f, (float)GetRandomValue(-4, 4)}, .scale = {0.3f, 0.3f, 0.3f}});
        scene->add<ModelRenderer>(e, model, "rubber");
        scene->add<Spinner>(e).degPerSec = {90.f, 120.f, 0.f};
        scene->add<Lifetime>(e).seconds = 1.5f;
    }
};

struct Demo : Game {
    Actions input;

    void load() override {
        Model* cube = &assets.model("ship.obj");   // missing file -> unit cube fallback
        materials.create("gold",   {.albedo = GOLD, .specular = 1.0f, .shininess = 96.f});
        materials.create("rubber", {.albedo = {200, 60, 60, 255}, .specular = 0.05f, .shininess = 8.f});
        lighting.ambient = {35, 35, 50, 255};
        lighting.add(dirLight({-1.f, -2.f, -1.f}, {255, 244, 229, 255}, 0.9f));

        input.key("move_x", KEY_D, +1).key("move_x", KEY_A, -1);
        input.key("move_y", KEY_S, +1).key("move_y", KEY_W, -1);

        Entity player = scene.create();
        scene.add<Name>(player, Name{"player"});
        scene.add<Transform3D>(player, Transform3D{.position = {0.f, 0.5f, 0.f}});
        scene.add<ModelRenderer>(player, cube, "gold");
        scene.add<Health>(player);
        scene.add<Spinner>(player);
        auto& pc = scene.add<PlayerController>(player);
        pc.input = &input;

        Entity spawner = scene.create();
        auto& sp = scene.add<Spawner>(spawner);
        sp.model = cube;
    }

    void drawUI() override {
        DrawFPS(10, 10);
        DrawText(TextFormat("entities: %d  health: %d", scene.entityCount(),
                            scene.get<Health>(findByName(scene, "player")).hp), 10, 36, 20, RAYWHITE);
    }
};

int main() { return run<Demo>({.title = "ECS + behaviours"}); }
