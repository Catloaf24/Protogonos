#pragma once

#include <raylib.h>

namespace pro::ecs::components {
	struct Transform {
		bool active;
		Vec3 pos;
		Vec3 rotation;
		Vec3 scale;
	};

	struct DVelocity {
		bool active;
		Vec3 delta;
    };
    
    struct DRotation {
        bool active;
        Vec3 delta;
    }

    struct DScale {
        bool active;
        Vec3 delta;
    }

    struct ModelData {
        bool active;
        Model model;
    }

    struct ModelRenderer {
        bool active;
    }
}
