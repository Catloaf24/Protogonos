#pragma once

#include <raylib.h>

#include "assets.hpp"
#include "draw.hpp"
#include "light.hpp"
#include "material.hpp"
#include "post.hpp"
#include "shaders.hpp"

namespace pro::components {

class Component {
public:
    virtual void Load() {}
    virtual void Update(float dt) {}
    virtual void Draw3D() {}
    virtual void Draw2D() {}
    virtual void DrawUI() {}
    virtual void FixedUpdate(float dt) {}
};

#pragma region basics
class Transform : public Component {
public:
    Vector3 position;
    Vector3 rotation;
    Vector3 scale;

    Transform() {
        position = Vector3Zero();
        rotation = Vector3Zero();
        scale = Vector3One();
    }

    void Translate(Vector3 delta) {
        position = Vector3Add(position, delta);
    }

    void Rotate(Vector3 delta) {
        rotation = Vector3RotateByAxisAngle(rotation, Vector3{.x = 1, .y = 0, .z = 0}, delta.x);
        rotation = Vector3RotateByAxisAngle(rotation, Vector3{.x = 0, .y = 1, .z = 0}, delta.y);
        rotation = Vector3RotateByAxisAngle(rotation, Vector3{.x = 0, .y = 0, .z = 1}, delta.z);
    }

    void Scale(Vector3 delta) {
        scale = Vector3Add(scale, delta);
    }
};

#pragma endregion

#pragma region 3D
struct ModelRenderer : public Component {
public:
    Model* model = nullptr;

    void setModel(Model m) {
        model = &m;
    }

    void Draw3D(Transform t, Material m) override {
        draw::model(*model, t.position, t.rotation, t.scale, WHITE, m);
    }
};
#pragma endregion

}
