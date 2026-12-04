#pragma once

#include "assets.hpp"
#include "draw.hpp"
#include "light.hpp"
#include "material.hpp"
#include "post.hpp"
#include "component.hpp"

#include <vector>
#include <unordered_map>
#include <iostream>

namespace pro::ecs {
    struct Entity {
        int id;
    }
    
    std::vector<Entity> entities;

    std::unordered_map<Entity, pro::ecs::components::Transform> transforms;
    std::unordered_map<Entity, pro::ecs::components::DVelocity> velocities;

    void translationSystem(std::unordered_map<Entity, pro::ecs::components::Transform> transforms, std::unordered_map<Entity, pro::ecs::components::DVelocity> velocities) {
        for (Entity id : entities) {
            auto transform = transforms.find(id);
            auto velocity = velocities.find(id);

            if (transform != transforms.end() && velocity != velocities.end() && transform.second.active && velocity.second.active) {
                transform.second.pos.x += velocity.second.delta.x;
                transform.second.pos.y += velocity.second.delta.y;
                transform.second.pos.z += velocity.second.delta.z;
            }
            else {
                std::cout << "Entity " + id.id + " doesnt have a transform or velocity component or theyre not active" << std::endl;
            }
        }
    }


}
