#pragma once
// engine/input.hpp — named actions on top of keyboard / mouse / gamepad.
//
//   pro::Actions in;
//   in.key("move_x", KEY_D, +1).key("move_x", KEY_A, -1).padAxis("move_x", GAMEPAD_AXIS_LEFT_X);
//   in.key("jump", KEY_SPACE).padButton("jump", GAMEPAD_BUTTON_RIGHT_FACE_DOWN);
//
//   if (in.pressed("jump")) ...
//   float x = in.value("move_x");             // -1..1
//   Vector2 d = in.vec("move_x", "move_y");   // length clamped to 1
//
// Raw raylib calls (IsKeyDown, GetMousePosition, ...) keep working next to this.

#include <raylib.h>
#include <raymath.h>

#include <cmath>
#include <string>
#include <unordered_map>
#include <vector>

namespace pro {

class Actions {
public:
    float deadzone = 0.2f;  // gamepad stick deadzone

    Actions& key(const std::string& a, int key, float scale = 1.f) { return add(a, Kind::Key, key, scale, 0); }
    Actions& mouse(const std::string& a, int btn, float scale = 1.f) { return add(a, Kind::Mouse, btn, scale, 0); }
    Actions& padButton(const std::string& a, int btn, float scale = 1.f, int pad = 0) { return add(a, Kind::PadButton, btn, scale, pad); }
    Actions& padAxis(const std::string& a, int axis, float scale = 1.f, int pad = 0) { return add(a, Kind::PadAxis, axis, scale, pad); }
    void clear(const std::string& a) { map_.erase(a); }

    bool down(const std::string& a) const {
        for (auto& b : bindings(a)) if (isDown(b)) return true;
        return false;
    }
    bool pressed(const std::string& a) const {  // this frame; digital inputs only
        for (auto& b : bindings(a)) if (edge(b, true)) return true;
        return false;
    }
    bool released(const std::string& a) const {
        for (auto& b : bindings(a)) if (edge(b, false)) return true;
        return false;
    }
    // Sum of all active bindings' contributions, clamped to [-1, 1].
    float value(const std::string& a) const {
        float v = 0.f;
        for (auto& b : bindings(a)) v += analog(b);
        return Clamp(v, -1.f, 1.f);
    }
    Vector2 vec(const std::string& ax, const std::string& ay) const {
        Vector2 v{value(ax), value(ay)};
        return Vector2Length(v) > 1.f ? Vector2Normalize(v) : v;  // no faster diagonals
    }

private:
    enum class Kind { Key, Mouse, PadButton, PadAxis };
    struct Binding { Kind kind; int code; float scale; int pad; };

    Actions& add(const std::string& a, Kind k, int code, float scale, int pad) {
        map_[a].push_back({k, code, scale, pad});
        return *this;
    }
    const std::vector<Binding>& bindings(const std::string& a) const {
        static const std::vector<Binding> none;
        auto it = map_.find(a);
        return it == map_.end() ? none : it->second;
    }
    static bool padOk(const Binding& b) { return IsGamepadAvailable(b.pad); }

    bool isDown(const Binding& b) const {
        switch (b.kind) {
            case Kind::Key:       return IsKeyDown(b.code);
            case Kind::Mouse:     return IsMouseButtonDown(b.code);
            case Kind::PadButton: return padOk(b) && IsGamepadButtonDown(b.pad, b.code);
            case Kind::PadAxis:   return padOk(b) && std::fabs(GetGamepadAxisMovement(b.pad, b.code)) > 0.5f;
        }
        return false;
    }
    static bool edge(const Binding& b, bool wantPressed) {
        switch (b.kind) {
            case Kind::Key:       return wantPressed ? IsKeyPressed(b.code) : IsKeyReleased(b.code);
            case Kind::Mouse:     return wantPressed ? IsMouseButtonPressed(b.code) : IsMouseButtonReleased(b.code);
            case Kind::PadButton: return padOk(b) && (wantPressed ? IsGamepadButtonPressed(b.pad, b.code)
                                                                  : IsGamepadButtonReleased(b.pad, b.code));
            case Kind::PadAxis:   return false;
        }
        return false;
    }
    float analog(const Binding& b) const {
        if (b.kind == Kind::PadAxis) {
            if (!padOk(b)) return 0.f;
            float v = GetGamepadAxisMovement(b.pad, b.code);
            return std::fabs(v) < deadzone ? 0.f : v * b.scale;
        }
        return isDown(b) ? b.scale : 0.f;
    }

    std::unordered_map<std::string, std::vector<Binding>> map_;
};

}  // namespace pro
