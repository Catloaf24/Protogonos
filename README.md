
# Protogonos 
Is a general-purpose header-only C++ game engine that was built out of hatred for Unity and with the intent to enable my creative process by not forcing me to learn a new software/language to make games

## General
**The engine is contained in several header files** that can be included seperately or with an umbrella header *'engine.hpp'*. <br>
**Each header contains a seperate system** needed/used for the engine (e.g. *'materials.hpp'* or *'lights.hpp'*). <br>
Every symbol/function of the engine is contained in the **namespace *'pro'***

**Every game is defined as a struct that inherits off the *'Game'* class** <br>

## First run & building

When cloning it is imperative you also recurse the submodules since raylib is a dependency and included as a submodule <br>
    ```
    git clone --recurse-submodules https://github.com/Catloaf24/Protogonos.git
    ```

### <ins>On Windows: </ins>
Building requires CMake and a CMake-compatible compiler. It would be best to just install the 'C++ build tools' by Microsoft. (*genuinely why tf would you not bundle a C++ compiler with your os written largely in C++? WTF Microsoft*) <br>
The *'CMakeLists.txt'* works fine with Visual Studio 2022 and should work fine with any other C++ capable CMake environment

### <ins>On Linux: </ins>
Building requires CMake and g++ (mingw is optional if you want to cross compile for Windows in the same go): <br>
    ```
    sudo apt install cmake g++
    ``` <br>
    ```
    (sudo apt install g++-mingw-w64-x86-64)
    ```

Then just run build.sh: <br>
    ```
    (sudo chmod +x build.sh) 
    ``` <br>
    ```
    ./build.sh
    ```

When compiling/building for the first time it will take significantly longer since it compiles raylib into libraries for Linux and Windows 

## Usage

 Define the struct that contains the game. Every function(except *main()*) and variable is declared and edited in here. <br> From *demo/main.cpp*: <br>

```cpp
struct Demo : Game {
    [...]
}
```

Within the struct define **'load()'**. This can be used to initialize/load all the assets and game-relevant info. Also create entities here and assign components to them<br> From *demo/main.cpp*:

```cpp
void load() override {
    Model* cube = &assets.model("ship.obj");   // missing file -> unit cube fallback
    materials.create("gold",   {.albedo = GOLD, .specular = 1.0f, .shininess = 96.f});
    materials.create("rubber", {.albedo = {200, 60, 60, 255}, .specular = 0.05f, .shininess = 8.f});
    lighting.ambient = {35, 35, 50, 255};
    lighting.add(dirLight({-1.f, -2.f, -1.f}, {255, 244, 229, 255}, 0.9f));

    input.key("move_x", KEY_D, +1).key("move_x", KEY_A, -1);
    input.key("move_y", KEY_S, +1).key("move_y", KEY_W, -1);

    Entity player = scene.create();
    scene.add<Name>(player, Name{"player"});
    scene.add<Transform3D>(player, Transform3D{.position = {0.f, 0.5f, 0.f}});
    scene.add<ModelRenderer>(player, cube, "gold");
    scene.add<Health>(player);
    scene.add<Spinner>(player);
    auto& pc = scene.add<PlayerController>(player);
    pc.input = &input;

    Entity spawner = scene.create();
    auto& sp = scene.add<Spawner>(spawner);
    sp.model = cube;
}
```

Define the *'drawUI()'* function. 

```cpp
void drawUI() override {
    DrawFPS(10, 10);
    DrawText(TextFormat("entities: %d  health: %d", scene.entityCount(), scene.get<Health>(findByName(scene, "player")).hp), 10, 36, 20, RAYWHITE);
}
```

Lastly the *main()* function. It opens and runs the engine. The engine returns a success/failure code. <br> From *demo/main.cpp*:

```cpp
int main() {
    return run<Demo>({.title = "Engine demo"});
}
```

  For the complete starter code look into the included source files


## Components

The engine uses a hybrid of ecs and unity-behavior style components. There are components that only hold data and there are ones that are behaviors and inherit off 'behavior'<br>
A few basic components are already defined in *'components.hpp'*, but you can always define more there or in *'main.cpp'*.

### Basic component structure
```cpp
//Only inherit off 'Behavior' if the hooks are needed, otherwise keep it plain
struct ComponentX : Behavior {
    int foo;
    std::string bar;

    void start() {
        bar = "This is a basic component";
    }

    void onDestroy() {
        std::cout << "Some integer: " + foo << std::endl;
    }
}
```

### Example for a plain-data component
    
```cpp
struct Transform3D {
    Vector3 position{0.f, 0.f, 0.f};
    Vector3 rotation{0.f, 0.f, 0.f};  // Euler degrees, same convention as draw::model
    Vector3 scale{1.f, 1.f, 1.f};
};
```

### Examples for behavior components

```cpp
//This component spins the object it is attached to by 45 degrees every second
struct Spinner : Behavior {
    Vector3 degPerSec{0.f, 45.f, 0.f};
    void update(float dt) {
        auto& t = get<Transform3D>();
        t.rotation = Vector3Add(t.rotation, Vector3Scale(degPerSec, dt));
    }
};

//This component first gets this objects Transform component and then moves the object as input is done
struct PlayerController : Behavior {
    Actions* input = nullptr;
    float speed = 4.f;
    Transform3D* tr = nullptr;
    void start() { tr = &get<Transform3D>(); }                 // cache sibling once; pointers stay valid
    void update(float dt) {
        const Vector2 d = input->vec("move_x", "move_y");
        tr->position.x += d.x * speed * dt;
        tr->position.z += d.y * speed * dt;
    }
};

//This component renders a 3D model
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

//This component watches the lifetime of an entity and destroys it if it was alive long enough
struct Lifetime : Behavior {
    float seconds = 1.f;
    void update(float dt) { if ((seconds -= dt) <= 0.f) destroy(); }
    void onDestroy() { TraceLog(LOG_INFO, "Lifetime: entity %d expired", self); }
};
```

### There are 7 different hooks a component can call:
```cpp
    start() {} //Runs before the first update() of the component
    update() {} //Runs every frame 
    lateUpdate() {} //Runs every frame after update()
    draw3D() {} //Draws a model
    draw2D() {} //Draws sprites
    drawUI() {} //Draws UI, similar to Draw2D
    onDestroy() {} //Runs when an entity is destroyed, but at the end of the update in which the entity was destroyed
```
