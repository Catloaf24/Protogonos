# Protogonos 
Is a general-purpose header-only C++ game engine that was built out of hatred for Unity and with the intent to enable my creative process by not forcing me to learn a new software/language to make games

## General
**The engine is contained in several header files** that can be included seperately or with an umbrella header *'engine.hpp'*. <br>
**Each header contains a seperate system** needed/used for the engine (e.g. *'materials.hpp'* or *'lights.hpp'*). <br>
Every symbol/function of the engine is contained in the **namespace *'pro'***

**Every game is defined as a struct that inherits off the *'Game'* class** <br>

## The first run & building

When cloning it is imperative you also recurse the submodules since raylib is a dependency and included as a submodule <br>
`git clone --recurse-submodules https://github.com/Catloaf24/Protogonos.git`

### On Windows:
Building requires CMake and a CMake-compatible compiler. It would be best to just install the 'C++ build tools' by Microsoft. (_genuinely why tf would you not bundle a c++ compiler with your os written largely in c++???? Wtf Microsoft_)
TODO: Add build script & instructions for Windows 

### On Linux:
Building requires CMake and g++ (mingw is optional if you want to cross compile for Windows in the same go): <br>
`sudo apt install cmake g++` <br>
(`sudo apt install g++-mingw-w64-x86-64`)

Then just run build.sh: <br>
(`sudo chmod +x build.sh`) <br>
`./build.sh`

When compiling/building for the first time it will take significantly longer since it compiles raylib into libraries for Linux and Windows 

## Usage

1. Define the struct that contains the game. Every function(except *main()*) and variable is declared and edited in here. <br> From *demo/main.cpp*: <br>
        `struct Demo : Game {
            [...]
        }`

2. Within the struct define the override for *'load()'*. This can be used to initialize/load all the assets and game-relevant info. <br> From *demo/main.cpp*:

       void load() override {
            // Missing files fall back to a magenta checkerboard / unit cube, this runs with no assets.
            tex  = &assets.texture("player.png");
            ship = &assets.model("ship.obj");

            // Materials: create by name, assign to a model (or override per draw call).
            materials.create("gold", {.albedo = GOLD, .specular = 1.0f, .shininess = 96.f});
            materials.assign(*ship, "gold");
            
            // Lights
            lighting.ambient = {35, 35, 50, 255};
            lighting.add(dirLight({-1.f, -2.f, -1.f}, {255, 244, 229, 255}, 0.8f));
            lamp = lighting.add(pointLight({0.f, 1.5f, 3.f}, {255, 160, 80, 255}, 1.5f, 12.f));
            
            // Full-screen effects (toggle with 1).
            pixel = &post.add(PostFx::Pixelate).set("blockSize", 3.f);
            pixel->enabled = false;
            
            input.key("move_x", KEY_D, +1).key("move_x", KEY_A, -1).padAxis("move_x", GAMEPAD_AXIS_LEFT_X);
            input.key("move_y", KEY_S, +1).key("move_y", KEY_W, -1).padAxis("move_y", GAMEPAD_AXIS_LEFT_Y);
            input.key("toggle_lamp", KEY_SPACE).padButton("toggle_lamp", GAMEPAD_BUTTON_RIGHT_FACE_DOWN);
        } `
3. Define *'update(dt)'*. This is the function where variables get updated and shit gets moved. <br> From *demo/main.cpp*:

        void update(float dt) override {
            t += dt;
            angle += 30.f * dt;
            pos = Vector2Add(pos, Vector2Scale(input.vec("move_x", "move_y"), 250.f * dt));
    
            lighting[lamp].position = {cosf(t) * 4.f, 1.5f, sinf(t) * 4.f};  // orbiting lamp
            if (input.pressed("toggle_lamp")) lighting[lamp].enabled = !lighting[lamp].enabled;
    
            if (IsKeyPressed(KEY_ONE))   pixel->enabled = !pixel->enabled;
    
            UpdateCamera(&camera3d, CAMERA_ORBITAL);
        }

4. Then define all the *'DrawX()'* functions. They draw the models/sprites/UI. <br> From *demo/main.cpp*:

        void draw3D() override {
            draw::grid();
            draw::model(*ship, {0.f, 0.5f, 0.f}, {0.f, 1.f, 0.f}, angle, {1.f, 1.f, 1.f});                // assigned: gold
            draw::model(*ship, {2.5f, 0.5f, 0.f}, 1.f, WHITE, &materials.get("rubber"));                  // override: rubber
            draw::model(*ship, lighting[lamp].position, 0.25f, WHITE, &materials.get("glow"));             // lamp marker
        }

        void draw2D() override {
            draw::sprite(*tex, pos);
        }
    
        void drawUI() override {
            DrawFPS(10, 10);
            DrawText("WASD: sprite   Space: lamp on/off   1: pixelate, 10, 36, 20, RAYWHITE);
        }

7. Lastly the *main()* function. It opens and runs the engine. The engine returns a success/failure code. <br> From *demo/main.cpp*:

       int main() {
           return run<Demo>({.title = "Engine demo"});
       }

  For the complete starter code look into the included source files



