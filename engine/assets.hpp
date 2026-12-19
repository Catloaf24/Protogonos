#pragma once
// engine/assets.hpp — path-based, cached asset loading.
//
//   auto& tex = pro::assets.texture("player.png");   // loaded once, cached by name
//   auto& mdl = pro::assets.model("ship.obj");
//
// A missing/broken file never crashes: you get a visible fallback
// (magenta checkerboard, unit cube, silent sound, default font) and a log warning.
// References stay valid until unload()/unloadAll().

#include <raylib.h>

#include <memory>
#include <string>
#include <typeindex>
#include <unordered_map>

namespace pro {

    namespace detail {
        inline std::string stripSeparators(std::string p) {
            while (!p.empty() && (p.back() == '/' || p.back() == '\\')) p.pop_back();
            return p;
        }
        // Parent folder of a path; understands '/' and '\\' (raylib returns backslashes on Windows). "" at the top.
        inline std::string parentDir(const std::string& path) {
            const std::string p = stripSeparators(path);
            const size_t pos = p.find_last_of("/\\");
            if (pos == std::string::npos || pos == 0) return "";
            std::string parent = p.substr(0, pos);
            if (parent.size() == 2 && parent[1] == ':') return "";  // drive root ("C:") reached
            return parent;
        }
    }  // namespace detail

    // Locates the asset folder no matter where the executable was started from (IDE, build folder, shell):
    // looks for <name> in the working directory and the executable's directory, then up to `maxUp` parent folders
    // of each. Returns an absolute path, or "" if nothing was found.
    inline std::string findAssetFolder(const std::string& name, int maxUp = 6) {
        const bool absolute = !name.empty() && (name[0] == '/' || name[0] == '\\' || (name.size() > 1 && name[1] == ':'));
        if (absolute) return DirectoryExists(name.c_str()) ? name : std::string{};
        const std::string starts[2] = { GetWorkingDirectory(), GetApplicationDirectory() };
        for (const std::string& start : starts) {
            std::string dir = detail::stripSeparators(start);
            for (int up = 0; up <= maxUp && !dir.empty(); ++up) {
                const std::string candidate = dir + "/" + name;
                if (DirectoryExists(candidate.c_str())) return candidate;
                dir = detail::parentDir(dir);
            }
        }
        return {};
    }

    // ---- Per-type loading rules. Specialize AssetTraits<T> to support a new asset type. ----
    template <class T> struct AssetTraits;

    template <> struct AssetTraits<Texture2D> {
        static Texture2D load(const std::string& p) { return LoadTexture(p.c_str()); }
        static bool valid(const Texture2D& t) { return t.id != 0; }
        static Texture2D fallback() {
            Image img = GenImageChecked(64, 64, 8, 8, MAGENTA, BLACK);
            Texture2D t = LoadTextureFromImage(img);
            UnloadImage(img);
            return t;
        }
        static void unload(Texture2D& t) { UnloadTexture(t); }
    };

    template <> struct AssetTraits<Model> {
        static Model load(const std::string& p) { return LoadModel(p.c_str()); }
        static bool valid(const Model& m) { return m.meshCount > 0; }
        static Model fallback() { return LoadModelFromMesh(GenMeshCube(1.f, 1.f, 1.f)); }
        static void unload(Model& m) { UnloadModel(m); }
    };

    template <> struct AssetTraits<Sound> {
        static Sound load(const std::string& p) { return LoadSound(p.c_str()); }
        static bool valid(const Sound& s) { return s.frameCount > 0; }
        static Sound fallback() {  // one frame of silence
            Wave w{};
            w.frameCount = 1;
            w.sampleRate = 44100;
            w.sampleSize = 16;
            w.channels = 1;
            w.data = RL_CALLOC(1, 2);
            Sound s = LoadSoundFromWave(w);
            UnloadWave(w);
            return s;
        }
        static void unload(Sound& s) { UnloadSound(s); }
    };

    template <> struct AssetTraits<Font> {
        static Font load(const std::string& p) { return LoadFont(p.c_str()); }
        static bool valid(const Font& f) { return f.texture.id != 0; }
        static Font fallback() { return GetFontDefault(); }
        static void unload(Font& f) {
            if (f.texture.id != GetFontDefault().texture.id) UnloadFont(f);
        }
    };

    // ---- The manager ----
    class Assets {
    public:
        Assets() = default;
        Assets(const Assets&) = delete;
        Assets& operator=(const Assets&) = delete;
        ~Assets() { unloadAll(); }

        void setRoot(std::string root) { root_ = std::move(root); }
        const std::string& root() const { return root_; }

        // Load on first use, return the cached asset afterwards.
        template <class T> T& get(const std::string& name) {
            auto& items = cache<T>().items;
            auto it = items.find(name);
            if (it != items.end()) return it->second;

            const std::string path = resolve(name);
            T asset = AssetTraits<T>::load(path);
            if (!AssetTraits<T>::valid(asset)) {
                if (!FileExists(path.c_str()))
                    TraceLog(LOG_WARNING, "ASSETS: file not found: '%s' (asset root: '%s', working dir: '%s'), using fallback",
                        path.c_str(), root_.c_str(), GetWorkingDirectory());
                else
                    TraceLog(LOG_WARNING, "ASSETS: '%s' exists but could not be loaded (unsupported or corrupt?), using fallback",
                        path.c_str());
                asset = AssetTraits<T>::fallback();
            }
            return items.emplace(name, asset).first->second;
        }

        // Convenience names for the built-in types.
        Texture2D& texture(const std::string& n) { return get<Texture2D>(n); }
        Model& model(const std::string& n) { return get<Model>(n); }
        Sound& sound(const std::string& n) { return get<Sound>(n); }
        Font& font(const std::string& n) { return get<Font>(n); }

        template <class T> void unload(const std::string& name) {
            auto& items = cache<T>().items;
            auto it = items.find(name);
            if (it == items.end()) return;
            AssetTraits<T>::unload(it->second);
            items.erase(it);
        }

        // Called by pro::run() before the window closes (GPU resources need the GL context).
        void unloadAll() {
            for (auto& [type, c] : caches_) c->clear();
        }

    private:
        // <root>/<name>; also accepts names that already contain the root folder or are relative to the working dir.
        std::string resolve(const std::string& name) const {
            const std::string primary = root_.empty() ? name : root_ + "/" + name;
            if (FileExists(primary.c_str()) || !FileExists(name.c_str())) return primary;
            return name;
        }

        struct ICache {
            virtual ~ICache() = default;
            virtual void clear() = 0;
        };
        template <class T> struct Cache : ICache {
            std::unordered_map<std::string, T> items;  // node-based: references stay valid
            void clear() override {
                for (auto& [name, asset] : items) AssetTraits<T>::unload(asset);
                items.clear();
            }
        };
        template <class T> Cache<T>& cache() {
            auto& slot = caches_[std::type_index(typeid(T))];
            if (!slot) slot = std::make_unique<Cache<T>>();
            return static_cast<Cache<T>&>(*slot);
        }

        std::string root_;
        std::unordered_map<std::type_index, std::unique_ptr<ICache>> caches_;
    };

    inline Assets assets;  // global instance: pro::assets.texture("...")

}  // namespace pro