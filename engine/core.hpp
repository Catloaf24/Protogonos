#pragma once
// engine/core.hpp — window, main loop, and the Game base class.
//
//   struct MyGame : pro::Game { void update(float dt) override {...} void draw3D() override {...} };
//   int main() { return pro::run<MyGame>({.title = "My game"}); }
//
// Frame order: update -> clear -> draw3D (camera3d) -> draw2D (camera2d) -> post effects -> drawUI (screen space).

#include <raylib.h>

#include <string>

#include "assets.hpp"
#include "draw.hpp"
#include "ecs.hpp"
#include "light.hpp"
#include "material.hpp"
#include "post.hpp"

namespace pro {

    struct WindowConfig {
        int width = 1280;
        int height = 720;
        std::string title = "Game";
        int targetFps = 60;  // 0 = uncapped
        bool vsync = true;
        bool resizable = true;
        bool msaa = true;
        bool audio = true;
        int exitKey = KEY_ESCAPE;  // 0 (KEY_NULL) disables
        Color clear = { 20, 20, 28, 255 };
        std::string assetRoot = "assets";  // folder name; searched near the working dir and the executable (see findAssetFolder)
    };

    class Game {
    public:
        virtual ~Game() = default;

        virtual void load() {}            // window + GL ready: load assets / set up state here
        virtual void update(float /*dt*/) {}  // dt in seconds
        virtual void draw3D() {}          // inside BeginMode3D(camera3d)
        virtual void draw2D() {}          // inside BeginMode2D(camera2d), world space
        virtual void drawUI() {}          // screen space, drawn last
        virtual void unload() {}          // before assets are freed

        void quit() { quit_ = true; }
        bool wantsQuit() const { return quit_; }

        Scene scene;  // entities + behaviours; driven by pro::run()

        Camera3D camera3d = draw::camera3D();
        Camera2D camera2d = draw::camera2D();

    private:
        bool quit_ = false;
    };

    inline int run(const WindowConfig& cfg, Game& game) {
        unsigned flags = 0;
        if (cfg.vsync) flags |= FLAG_VSYNC_HINT;
        if (cfg.resizable) flags |= FLAG_WINDOW_RESIZABLE;
        if (cfg.msaa) flags |= FLAG_MSAA_4X_HINT;
        SetConfigFlags(flags);

        InitWindow(cfg.width, cfg.height, cfg.title.c_str());
        if (!IsWindowReady()) return 1;
        if (cfg.audio) InitAudioDevice();
        if (cfg.targetFps > 0) SetTargetFPS(cfg.targetFps);
        SetExitKey(cfg.exitKey);
        {
            const std::string root = findAssetFolder(cfg.assetRoot);
            if (root.empty())
                TraceLog(LOG_WARNING, "ASSETS: folder '%s' not found near the working dir (%s) or the executable (%s)",
                    cfg.assetRoot.c_str(), GetWorkingDirectory(), GetApplicationDirectory());
            else
                TraceLog(LOG_INFO, "ASSETS: using %s", root.c_str());
            assets.setRoot(root.empty() ? cfg.assetRoot : root);
        }

        game.load();
        while (!WindowShouldClose() && !game.wantsQuit()) {
            const float dt = GetFrameTime();
            game.scene.update(dt);  // start() -> systems -> update() -> lateUpdate() -> deferred destroys
            game.update(dt);        // then game-level logic, which sees this frame's results

            BeginDrawing();
            ClearBackground(cfg.clear);
            const bool fx = post.active();
            if (fx) post.begin(cfg.clear);  // scene goes to an offscreen target
            { draw::Scope3D s(game.camera3d); game.scene.draw3D(); game.draw3D(); }
            { draw::Scope2D s(game.camera2d); game.scene.draw2D(); game.draw2D(); }
            if (fx && post.applyToUI) { game.scene.drawUI(); game.drawUI(); }
            if (fx) post.end();             // effect chain -> window
            if (!(fx && post.applyToUI)) { game.scene.drawUI(); game.drawUI(); }
            EndDrawing();
        }
        game.unload();
        game.scene.clear();    // runs onDestroy() hooks while assets still exist

        post.shutdown();       // GPU resources must be freed while the GL context still exists
        materials.shutdown();  // (also resets lighting)
        assets.unloadAll();
        if (cfg.audio) CloseAudioDevice();
        CloseWindow();
        return 0;
    }

    // Construct the game *after* nothing GL-related is needed: load GPU assets in Game::load(), not the constructor.
    template <class G> int run(const WindowConfig& cfg = {}) {
        G game;
        return run(cfg, game);
    }

}  // namespace pro