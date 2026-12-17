#pragma once
// engine/components.hpp — standard components. The renderers are ordinary behaviours using the same hooks as yours.

#include <raylib.h>

#include <string>

#include "assets.hpp"
#include "draw.hpp"
#include "ecs.hpp"
#include "material.hpp"

namespace pro {

struct Transform3D {  // plain data
    Vector3 position{0.f, 0.f, 0.f};
    Vector3 rotation{0.f, 0.f, 0.f};  // Euler degrees, same convention as draw::model
    Vector3 scale{1.f, 1.f, 1.f};
};

struct Name { std::string value; };  // optional label: findByName(scene, "player")

inline Entity findByName(Scene& s, const std::string& name) {
    Entity found = NullEntity;
    s.each<Name>([&](Entity e, Name& n) { if (found == NullEntity && n.value == name) found = e; });
    return found;
}

struct ModelRenderer : Behavior {
    Model* model = nullptr;
    std::string material;  // name in `materials`; empty = whatever is assigned to the model
    Color tint = WHITE;
    bool visible = true;

    ModelRenderer() = default;
    explicit ModelRenderer(Model* m, std::string mat = {}, Color t = WHITE) : model(m), material(std::move(mat)), tint(t) {}

    void draw3D() {
        const Transform3D* t = tryGet<Transform3D>();
        if (!model || !visible || !t) return;
        const MaterialDef* mat = material.empty() ? nullptr : &materials.get(material);
        draw::model(*model, t->position, t->rotation, t->scale, tint, mat);
    }
};

struct SpriteRenderer : Behavior {  // draws at position.xy, rotation.z (deg), scale.xy
    Texture2D* texture = nullptr;
    Color tint = WHITE;
    Vector2 origin{0.5f, 0.5f};
    bool visible = true;

    SpriteRenderer() = default;
    explicit SpriteRenderer(Texture2D* tex, Color t = WHITE) : texture(tex), tint(t) {}

    void draw2D() {
        const Transform3D* t = tryGet<Transform3D>();
        if (!texture || !visible || !t) return;
        draw::sprite(*texture, {t->position.x, t->position.y}, {t->scale.x, t->scale.y}, t->rotation.z, tint, origin);
    }
};

}  // namespace pro
