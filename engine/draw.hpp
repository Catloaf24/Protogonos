#pragma once
// engine/draw.hpp — 2D + 3D drawing helpers and RAII render scopes.
//
// Inside Game::draw3D / draw2D the engine has already opened the camera mode for you.
// For extra cameras or render targets, use the scopes:
//
//   { pro::draw::Scope3D s(otherCamera); pro::draw::model(...); }

#include <raylib.h>
#include <raymath.h>

#include <cmath>

#include "light.hpp"
#include "material.hpp"

namespace pro::draw {

// ---- Cameras ----
inline Camera3D camera3D(Vector3 pos = {0.f, 5.f, 10.f}, Vector3 target = {0.f, 0.f, 0.f}, float fov = 60.f) {
    Camera3D c{};
    c.position = pos;
    c.target = target;
    c.up = {0.f, 1.f, 0.f};
    c.fovy = fov;
    c.projection = CAMERA_PERSPECTIVE;
    return c;
}
inline Camera2D camera2D(Vector2 target = {0.f, 0.f}, Vector2 offset = {0.f, 0.f}, float zoom = 1.f) {
    Camera2D c{};
    c.target = target;
    c.offset = offset;
    c.zoom = zoom;
    return c;
}

// ---- RAII scopes ----
class Scope3D {
public:
    explicit Scope3D(const Camera3D& c) {
        BeginMode3D(c);
        lighting.beginView(c.position);  // lights + view position for the lit shader
    }
    ~Scope3D() { EndMode3D(); }
    Scope3D(const Scope3D&) = delete;
    Scope3D& operator=(const Scope3D&) = delete;
};
class Scope2D {
public:
    explicit Scope2D(const Camera2D& c) { BeginMode2D(c); }
    ~Scope2D() { EndMode2D(); }
    Scope2D(const Scope2D&) = delete;
    Scope2D& operator=(const Scope2D&) = delete;
};
class ScopeTarget {  // draw into a RenderTexture2D (minimap, 2D-on-3D, post effects)
public:
    explicit ScopeTarget(const RenderTexture2D& t) { BeginTextureMode(t); }
    ~ScopeTarget() { EndTextureMode(); }
    ScopeTarget(const ScopeTarget&) = delete;
    ScopeTarget& operator=(const ScopeTarget&) = delete;
};

// ---- 2D ----
// origin is normalized: {0,0} = top-left, {0.5,0.5} = center (default).
inline void sprite(const Texture2D& tex, Vector2 pos, Vector2 scale = {1.f, 1.f}, float rotDeg = 0.f,
                   Color tint = WHITE, Vector2 origin = {0.5f, 0.5f}) {
    Rectangle src{0.f, 0.f, (float)tex.width, (float)tex.height};
    Rectangle dst{pos.x, pos.y, src.width * scale.x, src.height * scale.y};
    DrawTexturePro(tex, src, dst, {dst.width * origin.x, dst.height * origin.y}, rotDeg, tint);
}
// Same, but for a sub-rectangle of the texture (sprite sheets). Negative src.width flips horizontally.
inline void spriteRegion(const Texture2D& tex, Rectangle src, Vector2 pos, Vector2 scale = {1.f, 1.f},
                         float rotDeg = 0.f, Color tint = WHITE, Vector2 origin = {0.5f, 0.5f}) {
    Rectangle dst{pos.x, pos.y, std::fabs(src.width) * scale.x, std::fabs(src.height) * scale.y};
    DrawTexturePro(tex, src, dst, {dst.width * origin.x, dst.height * origin.y}, rotDeg, tint);
}
// Frame `index` of a regular cols x rows sprite sheet (row-major).
inline Rectangle sheetFrame(const Texture2D& tex, int cols, int rows, int index) {
    float w = (float)tex.width / cols, h = (float)tex.height / rows;
    return {(index % cols) * w, (index / cols) * h, w, h};
}

// ---- 3D ----
// Models are drawn lit: with the materials assigned via `materials.assign(...)`, or with `mat` for this draw only.
inline void model(const Model& m, Vector3 pos, float scale = 1.f, Color tint = WHITE, const MaterialDef* mat = nullptr) {
    const Matrix xf = MatrixMultiply(MatrixScale(scale, scale, scale), MatrixTranslate(pos.x, pos.y, pos.z));
    materials.drawModel(m, xf, tint, mat);
}
//construct Transform Matrix from different transform parameters
inline Matrix transformMatrix(Vector3 pos, Vector3 rotDeg, Vector3 scale) {
    const Matrix rot = MatrixMultiply(MatrixMultiply(MatrixRotateX(rotDeg.x * DEG2RAD), MatrixRotateY(rotDeg.y * DEG2RAD)), MatrixRotateZ(rotDeg.z * DEG2RAD));
    return MatrixMultiply(MatrixMultiply(MatrixScale(scale.x, scale.y, scale.z), rot), MatrixTranslate(pos.x, pos.y, pos.z));
}
//draw model with full control
inline void model(const Model& m, Vector3 pos, Vector3 rotDeg, Vector3 scale, Color tint = WHITE, const MaterialDef* mat = nullptr) {
    materials.drawModel(m, transformMatrix(pos, rotDeg, scale), tint, mat);
}
inline void model(const Model& m, Vector3 pos, Vector3 axis, float angleDeg, Vector3 scale, Color tint = WHITE,
                  const MaterialDef* mat = nullptr) {
    const Matrix xf = MatrixMultiply(MatrixMultiply(MatrixScale(scale.x, scale.y, scale.z), MatrixRotate(axis, angleDeg * DEG2RAD)),
                                     MatrixTranslate(pos.x, pos.y, pos.z));
    materials.drawModel(m, xf, tint, mat);
}
inline void billboard(const Camera3D& cam, const Texture2D& tex, Vector3 pos, float size = 1.f, Color tint = WHITE) {
    DrawBillboard(cam, tex, pos, size, tint);
}
inline void grid(int slices = 20, float spacing = 1.f) { DrawGrid(slices, spacing); }

}  // namespace pro::draw
