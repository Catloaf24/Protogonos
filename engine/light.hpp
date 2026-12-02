#pragma once
// proine/light.hpp — scene lights (up to 8) feeding the built-in lit shader.
//
//   pro::lighting.ambient = {40, 40, 55, 255};
//   pro::lighting.add(pro::dirLight({-1, -2, -1}));
//   int lamp = pro::lighting.add(pro::pointLight({0, 3, 0}, ORANGE, 1.5f, 12.f));
//   pro::lighting[lamp].position.x += dt;      // edit lights in update()
//
// With zero lights the lit shader renders flat (fullbright), so models are visible out of the box.
// Lights are uploaded when a 3D view starts (draw::Scope3D), so change them in update(), not mid-draw.

#include <raylib.h>
#include <raymath.h>

#include <array>
#include <cmath>
#include <unordered_map>

namespace pro {

enum class LightType : int { Directional = 0, Point = 1, Spot = 2 };

struct Light {
    LightType type = LightType::Point;
    Vector3 position{0.f, 5.f, 0.f};   // point, spot
    Vector3 direction{0.f, -1.f, 0.f}; // directional, spot (need not be normalized)
    Color color = WHITE;
    float intensity = 1.f;
    float range = 15.f;                // point, spot: light reaches 0 at this distance
    float innerAngle = 20.f;           // spot: full-brightness cone, degrees from the axis
    float outerAngle = 30.f;           // spot: fades to 0 at this angle
    bool enabled = true;
};

inline Light dirLight(Vector3 dir, Color c = WHITE, float intensity = 1.f) {
    Light l;
    l.type = LightType::Directional;
    l.direction = dir;
    l.color = c;
    l.intensity = intensity;
    return l;
}
inline Light pointLight(Vector3 pos, Color c = WHITE, float intensity = 1.f, float range = 15.f) {
    Light l;
    l.type = LightType::Point;
    l.position = pos;
    l.color = c;
    l.intensity = intensity;
    l.range = range;
    return l;
}
inline Light spotLight(Vector3 pos, Vector3 dir, Color c = WHITE, float intensity = 1.f, float range = 20.f,
                       float innerDeg = 20.f, float outerDeg = 30.f) {
    Light l;
    l.type = LightType::Spot;
    l.position = pos;
    l.direction = dir;
    l.color = c;
    l.intensity = intensity;
    l.range = range;
    l.innerAngle = innerDeg;
    l.outerAngle = outerDeg;
    return l;
}

class Lighting {
public:
    static constexpr int MaxLights = 8;

    Color ambient{50, 50, 60, 255};

    // Returns the light's index, or -1 when all slots are used.
    int add(const Light& l) {
        if (count_ >= MaxLights) {
            TraceLog(LOG_WARNING, "LIGHTING: max %d lights reached, light ignored", MaxLights);
            return -1;
        }
        lights_[count_] = l;
        return count_++;
    }
    Light& operator[](int i) { return lights_[(size_t)i]; }
    int count() const { return count_; }
    void clear() { count_ = 0; }

    // --- engine-internal: called by draw::Scope3D and by the material renderer ---
    void beginView(Vector3 viewPos) {
        viewPos_ = viewPos;
        packed_ = 0;
        for (int i = 0; i < count_; i++) {
            const Light& l = lights_[(size_t)i];
            if (!l.enabled) continue;
            Packed& p = pack_[(size_t)packed_++];
            p.type = (int)l.type;
            p.position = l.position;
            p.direction = Vector3Normalize(l.direction);
            p.color = {l.color.r / 255.f, l.color.g / 255.f, l.color.b / 255.f};
            p.intensity = l.intensity;
            p.range = l.range;
            p.cosInner = std::cos(l.innerAngle * DEG2RAD);
            p.cosOuter = std::cos(l.outerAngle * DEG2RAD);
        }
        ++gen_;
    }

    // Uploads lights + view position to `sh` once per beginView(). Missing uniforms are ignored.
    void apply(const Shader& sh) {
        unsigned& done = uploaded_[sh.id];
        if (done == gen_) return;
        done = gen_;
        const Locs& L = locsFor(sh);

        const float amb[3] = {ambient.r / 255.f, ambient.g / 255.f, ambient.b / 255.f};
        const float vp[3] = {viewPos_.x, viewPos_.y, viewPos_.z};
        set(sh, L.ambient, amb, SHADER_UNIFORM_VEC3);
        set(sh, L.viewPos, vp, SHADER_UNIFORM_VEC3);
        set(sh, L.count, &packed_, SHADER_UNIFORM_INT);

        for (int i = 0; i < packed_; i++) {
            const Packed& p = pack_[(size_t)i];
            const Locs::Slot& s = L.slot[i];
            set(sh, s.type, &p.type, SHADER_UNIFORM_INT);
            set(sh, s.position, &p.position, SHADER_UNIFORM_VEC3);
            set(sh, s.direction, &p.direction, SHADER_UNIFORM_VEC3);
            set(sh, s.color, &p.color, SHADER_UNIFORM_VEC3);
            set(sh, s.intensity, &p.intensity, SHADER_UNIFORM_FLOAT);
            set(sh, s.range, &p.range, SHADER_UNIFORM_FLOAT);
            set(sh, s.cosInner, &p.cosInner, SHADER_UNIFORM_FLOAT);
            set(sh, s.cosOuter, &p.cosOuter, SHADER_UNIFORM_FLOAT);
        }
    }

    // Called by pro::run() before the window closes.
    void shutdown() {
        locs_.clear();
        uploaded_.clear();
        count_ = 0;
        packed_ = 0;
    }

private:
    struct Packed {
        int type = 0;
        Vector3 position{}, direction{}, color{};
        float intensity = 1.f, range = 1.f, cosInner = 1.f, cosOuter = 1.f;
    };
    struct Locs {
        struct Slot { int type, position, direction, color, intensity, range, cosInner, cosOuter; };
        int ambient = -1, viewPos = -1, count = -1;
        std::array<Slot, MaxLights> slot{};
    };

    static void set(const Shader& sh, int loc, const void* v, int type) {
        if (loc >= 0) SetShaderValue(sh, loc, v, type);
    }
    const Locs& locsFor(const Shader& sh) {
        auto [it, fresh] = locs_.try_emplace(sh.id);
        if (fresh) {
            Locs& L = it->second;
            L.ambient = GetShaderLocation(sh, "ambient");
            L.viewPos = GetShaderLocation(sh, "viewPos");
            L.count = GetShaderLocation(sh, "lightCount");
            for (int i = 0; i < MaxLights; i++) {
                auto name = [&](const char* f) { return GetShaderLocation(sh, TextFormat("lights[%d].%s", i, f)); };
                L.slot[(size_t)i] = {name("type"),      name("position"), name("direction"), name("color"),
                                     name("intensity"), name("range"),    name("cosInner"),  name("cosOuter")};
            }
        }
        return it->second;
    }

    std::array<Light, MaxLights> lights_{};
    std::array<Packed, MaxLights> pack_{};
    int count_ = 0;
    int packed_ = 0;
    Vector3 viewPos_{};
    unsigned gen_ = 1;
    std::unordered_map<unsigned, unsigned> uploaded_;
    std::unordered_map<unsigned, Locs> locs_;
};

inline Lighting lighting;  // global instance

}  // namespace pro
