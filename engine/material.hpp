#pragma once
// proine/material.hpp — named materials + the lit model renderer.
//
//   using namespace pro;
//   materials.create("gold",  {.albedo = GOLD, .specular = 1.0f, .shininess = 96.f});
//   materials.create("brick", {.albedoMap = &assets.texture("brick.png"), .specular = 0.1f});
//
//   materials.assign(ship, "gold");           // every slot of the model
//   materials.assign(ship, 2, "brick");       // one slot (see Model::materialCount)
//   draw::model(ship, pos);                   // uses what was assigned
//   draw::model(ship, pos, 1.f, WHITE, &materials.get("brick"));   // one-off override for this draw
//
// The type is called MaterialDef because raylib already owns the global name `Material`.
// Unassigned slots use the model's own colour/texture (e.g. from an .obj/.mtl) with default shading.

#include <raylib.h>
#include <raymath.h>

#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

#include "light.hpp"
#include "shaders.hpp"

namespace pro {

struct MaterialDef {
    Color albedo = WHITE;                  // multiplied with the albedo texture
    const Texture2D* albedoMap = nullptr;  // e.g. &assets.texture("x.png"); null = plain colour
    float specular = 0.5f;                 // highlight strength
    float shininess = 32.f;                // highlight tightness
    Color emissive = BLACK;                // added after lighting (glow)
    bool lit = true;                       // false = ignore lights
    const Shader* shader = nullptr;        // custom shader; null = built-in lit shader
};

class Materials {
public:
    MaterialDef defaultMaterial{};

    // ---- creation ----
    // Creates (or overwrites) a named material and returns it for further tweaking.
    MaterialDef& create(const std::string& name, const MaterialDef& def = {}) {
        auto it = index_.find(name);
        if (it != index_.end()) {
            *store_[(size_t)it->second] = def;
            return *store_[(size_t)it->second];
        }
        store_.push_back(std::make_unique<MaterialDef>(def));
        index_[name] = (int)store_.size() - 1;
        return *store_.back();
    }
    bool has(const std::string& name) const { return index_.count(name) > 0; }
    MaterialDef& get(const std::string& name) {
        auto it = index_.find(name);
        if (it == index_.end()) {
            TraceLog(LOG_WARNING, "MATERIALS: unknown material '%s', using default", name.c_str());
            return defaultMaterial;
        }
        return *store_[(size_t)it->second];
    }

    // ---- assignment (stored in the Model's own material slots, so it travels with the Model) ----
    void assign(Model& m, const std::string& name) {
        for (int i = 0; i < m.materialCount; i++) assign(m, i, name);
    }
    void assign(Model& m, int slot, const std::string& name) {
        if (slot < 0 || slot >= m.materialCount) {
            TraceLog(LOG_WARNING, "MATERIALS: model has no material slot %d", slot);
            return;
        }
        auto it = index_.find(name);
        if (it == index_.end()) {
            TraceLog(LOG_WARNING, "MATERIALS: unknown material '%s'", name.c_str());
            return;
        }
        m.materials[slot].params[0] = (float)(it->second + 1);  // 0 = unassigned
    }
    void unassign(Model& m) {
        for (int i = 0; i < m.materialCount; i++) m.materials[i].params[0] = 0.f;
    }

    // ---- rendering ----
    // Draws all meshes of `m` with `world` as transform. `over` (optional) replaces the model's materials.
    void drawModel(const Model& m, const Matrix& xf, Color tint, const MaterialDef* over = nullptr) {
        ensureGpu();
        const Matrix world = MatrixMultiply(m.transform, xf);

        for (int i = 0; i < m.meshCount; i++) {
            const ::Material& rm = m.materials[m.meshMaterial[i]];
            const MaterialDef* mat = over ? over : assigned(rm);

            Color base = WHITE;
            Texture2D tex = white_;
            if (!mat) {  // unassigned: keep what the model file provided
                mat = &defaultMaterial;
                base = rm.maps[MATERIAL_MAP_ALBEDO].color;
                if (rm.maps[MATERIAL_MAP_ALBEDO].texture.id > 0) tex = rm.maps[MATERIAL_MAP_ALBEDO].texture;
            } else {
                base = mat->albedo;
            }
            if (mat->albedoMap && mat->albedoMap->id > 0) tex = *mat->albedoMap;

            const Shader& sh = mat->shader ? *mat->shader : lit_;
            lighting.apply(sh);
            applyUniforms(sh, *mat);

            gpu_.shader = sh;
            gpu_.maps[MATERIAL_MAP_ALBEDO].texture = tex;
            gpu_.maps[MATERIAL_MAP_ALBEDO].color = modulate(base, tint);
            DrawMesh(m.meshes[i], gpu_, world);
        }
    }

    // Called by pro::run() before the window closes.
    void shutdown() {
        if (lit_.id != 0) UnloadShader(lit_);
        if (white_.id != 0) UnloadTexture(white_);
        if (gpu_.maps) RL_FREE(gpu_.maps);  // not UnloadMaterial: it would unload textures we only reference
        lit_ = {};
        white_ = {};
        gpu_ = {};
        locs_.clear();
        store_.clear();
        index_.clear();
        lighting.shutdown();
    }

private:
    struct Locs { int specular = -1, shininess = -1, emissive = -1, lit = -1; };

    static Color modulate(Color a, Color b) {
        return {(unsigned char)(a.r * b.r / 255), (unsigned char)(a.g * b.g / 255),
                (unsigned char)(a.b * b.b / 255), (unsigned char)(a.a * b.a / 255)};
    }
    const MaterialDef* assigned(const ::Material& rm) const {
        const int id = (int)rm.params[0];
        return (id >= 1 && id <= (int)store_.size()) ? store_[(size_t)id - 1].get() : nullptr;
    }
    void ensureGpu() {
        if (lit_.id == 0) lit_ = LoadShaderFromMemory(shaders::litVS, shaders::litFS);
        if (white_.id == 0) {
            Image img = GenImageColor(1, 1, WHITE);
            white_ = LoadTextureFromImage(img);
            UnloadImage(img);
        }
        if (!gpu_.maps) gpu_ = LoadMaterialDefault();
    }
    void applyUniforms(const Shader& sh, const MaterialDef& mat) {
        auto [it, fresh] = locs_.try_emplace(sh.id);
        Locs& L = it->second;
        if (fresh) {
            L.specular = GetShaderLocation(sh, "specularStrength");
            L.shininess = GetShaderLocation(sh, "shininess");
            L.emissive = GetShaderLocation(sh, "emissive");
            L.lit = GetShaderLocation(sh, "lit");
        }
        const float em[3] = {mat.emissive.r / 255.f, mat.emissive.g / 255.f, mat.emissive.b / 255.f};
        const int litI = mat.lit ? 1 : 0;
        if (L.specular >= 0) SetShaderValue(sh, L.specular, &mat.specular, SHADER_UNIFORM_FLOAT);
        if (L.shininess >= 0) SetShaderValue(sh, L.shininess, &mat.shininess, SHADER_UNIFORM_FLOAT);
        if (L.emissive >= 0) SetShaderValue(sh, L.emissive, em, SHADER_UNIFORM_VEC3);
        if (L.lit >= 0) SetShaderValue(sh, L.lit, &litI, SHADER_UNIFORM_INT);
    }

    std::vector<std::unique_ptr<MaterialDef>> store_;  // stable addresses
    std::unordered_map<std::string, int> index_;
    std::unordered_map<unsigned, Locs> locs_;
    Shader lit_{};
    Texture2D white_{};
    ::Material gpu_{};  // one scratch raylib material reused for every mesh draw
};

inline Materials materials;  // global instance

}  // namespace pro
