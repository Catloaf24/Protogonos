#pragma once
// engine/post.hpp — full-screen post-processing chain ("global shader").
//
//   pro::post.add(pro::PostFx::Pixelate).set("blockSize", 4.f);
//   pro::post.add(pro::PostFx::Posterize).set("levels", 5.f);
//   auto& crt = pro::post.addFile("crt.fs");   // your own fragment shader (loaded from the asset root)
//   crt.enabled = false;                       // effects can be toggled at any time
//
// Effects run in the order they were added. The scene (3D + 2D) is rendered into an offscreen target,
// each effect is one full-screen pass, the last one lands on the window. drawUI() is drawn after the
// effects (crisp HUD) unless `post.applyToUI = true`. With no enabled effect the engine skips all of this.
//
// Custom shaders: GLSL 330 fragment shader using `in vec2 fragTexCoord; uniform sampler2D texture0;`;
// the engine also fills `uniform vec2 resolution;` and `uniform float time;` when you declare them.
// Note: the offscreen target has no MSAA, so edges are aliased while an effect is active.

#include <raylib.h>

#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

#include "assets.hpp"
#include "shaders.hpp"

namespace pro {

enum class PostFx { Pixelate, Posterize, Vignette, Grayscale, Scanlines };

class PostEffect {
public:
    bool enabled = true;

    // Set a float uniform (kept and re-sent every frame).
    PostEffect& set(const std::string& uniform, float value) {
        const int loc = GetShaderLocation(shader_, uniform.c_str());
        if (loc < 0) TraceLog(LOG_WARNING, "POST: shader has no uniform '%s'", uniform.c_str());
        params_[uniform] = {loc, value};
        return *this;
    }

private:
    friend class Post;
    explicit PostEffect(Shader s)
        : shader_(s), locRes_(GetShaderLocation(s, "resolution")), locTime_(GetShaderLocation(s, "time")) {}

    void upload(float w, float h) const {
        const float res[2] = {w, h};
        const float t = (float)GetTime();
        if (locRes_ >= 0) SetShaderValue(shader_, locRes_, res, SHADER_UNIFORM_VEC2);
        if (locTime_ >= 0) SetShaderValue(shader_, locTime_, &t, SHADER_UNIFORM_FLOAT);
        for (const auto& [name, p] : params_)
            if (p.loc >= 0) SetShaderValue(shader_, p.loc, &p.value, SHADER_UNIFORM_FLOAT);
    }

    struct Param { int loc = -1; float value = 0.f; };
    Shader shader_{};
    int locRes_ = -1, locTime_ = -1;
    std::unordered_map<std::string, Param> params_;
};

class Post {
public:
    bool applyToUI = false;

    PostEffect& add(PostFx kind) {
        const char* body = shaders::postPixelate;
        switch (kind) {
            case PostFx::Pixelate:  body = shaders::postPixelate; break;
            case PostFx::Posterize: body = shaders::postPosterize; break;
            case PostFx::Vignette:  body = shaders::postVignette; break;
            case PostFx::Grayscale: body = shaders::postGrayscale; break;
            case PostFx::Scanlines: body = shaders::postScanlines; break;
        }
        return addSource(std::string(shaders::postHead) + body);
    }
    PostEffect& addSource(const std::string& fragmentGLSL) {
        return push(LoadShaderFromMemory(nullptr, fragmentGLSL.c_str()));
    }
    PostEffect& addFile(const std::string& path) {
        const std::string full = assets.root().empty() ? path : assets.root() + "/" + path;
        return push(LoadShader(nullptr, full.c_str()));
    }

    void clear() {
        for (auto& e : effects_) UnloadShader(e->shader_);
        effects_.clear();
    }
    bool active() const {
        for (const auto& e : effects_)
            if (e->enabled) return true;
        return false;
    }

    // --- engine-internal: wrap the scene drawing ---
    void begin(Color clearColor) {
        const int w = GetScreenWidth(), h = GetScreenHeight();
        if (rt_[0].id == 0 || w != w_ || h != h_) {
            releaseTargets();
            for (auto& t : rt_) t = LoadRenderTexture(w, h);
            w_ = w;
            h_ = h;
        }
        BeginTextureMode(rt_[0]);
        ClearBackground(clearColor);
    }
    void end() {
        EndTextureMode();
        std::vector<PostEffect*> chain;
        for (auto& e : effects_)
            if (e->enabled) chain.push_back(e.get());

        const Rectangle src{0.f, 0.f, (float)w_, -(float)h_};  // render textures are stored flipped
        int cur = 0;
        for (size_t k = 0; k < chain.size(); k++) {
            const bool last = (k + 1 == chain.size());
            chain[k]->upload((float)w_, (float)h_);
            if (!last) BeginTextureMode(rt_[1 - cur]);
            BeginShaderMode(chain[k]->shader_);
            DrawTextureRec(rt_[cur].texture, src, {0.f, 0.f}, WHITE);
            EndShaderMode();
            if (!last) {
                EndTextureMode();
                cur = 1 - cur;
            }
        }
    }

    // Called by pro::run() before the window closes.
    void shutdown() {
        clear();
        releaseTargets();
    }

private:
    PostEffect& push(Shader s) {
        effects_.emplace_back(new PostEffect(s));
        return *effects_.back();
    }
    void releaseTargets() {
        for (auto& t : rt_) {
            if (t.id != 0) UnloadRenderTexture(t);
            t = {};
        }
    }

    std::vector<std::unique_ptr<PostEffect>> effects_;
    RenderTexture2D rt_[2]{};
    int w_ = 0, h_ = 0;
};

inline Post post;  // global instance

}  // namespace pro
