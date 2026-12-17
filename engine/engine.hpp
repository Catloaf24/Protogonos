#pragma once
// engine/engine.hpp — umbrella header. Include this, or pick single systems:
//   core.hpp   window + main loop + Game base class
//   draw.hpp   2D/3D drawing helpers, cameras, RAII render scopes
//   input.hpp  named actions (keyboard / mouse / gamepad)
//   assets.hpp cached asset loading (textures, models, sounds, fonts)
//   light.hpp  scene lights (directional / point / spot) -> pro::lighting
//   material.hpp named materials, assignment to models, lit renderer -> pro::materials
//   post.hpp   full-screen effect chain (pixelate, posterize, ...) -> pro::post
//   shaders.hpp built-in GLSL sources
//
// Backend: raylib. Requires C++20 for the {.title = ...} config syntax (C++17 works if you fill WindowConfig field by field).

#include "assets.hpp"
#include "components.hpp"
#include "core.hpp"
#include "draw.hpp"
#include "ecs.hpp"
#include "input.hpp"
#include "light.hpp"
#include "material.hpp"
#include "post.hpp"
#include "shaders.hpp"
