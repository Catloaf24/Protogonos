#pragma once
// engine/ecs.hpp — entities, components, and Unity-style behaviours in ONE mechanism.
//
// A component is any struct. If it happens to define hook methods, the scene calls them:
//     start()  update(float dt)  lateUpdate(float dt)  draw3D()  draw2D()  drawUI()  onDestroy()
// Plain data components (no hooks) cost nothing per frame. Deriving from `Behavior` is optional: it adds
// `self`, `scene`, `enabled` and get<T>()/tryGet<T>()/has<T>()/destroy() for talking to sibling components.

#include <algorithm>
#include <array>
#include <bitset>
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <functional>
#include <memory>
#include <type_traits>
#include <utility>
#include <vector>

// Maximum number of distinct component types (behaviours count too). Each entity stores one bit per type,
// so this costs ECS_MAX_COMPONENTS/8 bytes per entity. Override before including the engine:
//   #define ECS_MAX_COMPONENTS 256     (or -DECS_MAX_COMPONENTS=256 in CMake)
// Exceeding it aborts with a clear message in every build type.
#ifndef ECS_MAX_COMPONENTS
#define ECS_MAX_COMPONENTS 128
#endif
static_assert(ECS_MAX_COMPONENTS > 0, "ECS_MAX_COMPONENTS must be positive");

namespace pro {

using Entity = std::int32_t;
using Mask = std::bitset<ECS_MAX_COMPONENTS>;
inline constexpr Entity NullEntity = -1;

class Scene;

namespace detail {
inline int nextComponentId() {
    static int n = 0;
    if (n >= ECS_MAX_COMPONENTS) {
        std::fprintf(stderr,
                     "ECS: more than %d component types (behaviours count too).\n"
                     "     Raise the limit: #define ECS_MAX_COMPONENTS <larger value> before including the engine.\n",
                     ECS_MAX_COMPONENTS);
        std::abort();
    }
    return n++;
}
template <class T> int componentId() { static const int id = nextComponentId(); return id; }

template <class T> concept HasStart      = requires(T& t) { t.start(); };
template <class T> concept HasUpdate     = requires(T& t, float dt) { t.update(dt); };
template <class T> concept HasLateUpdate = requires(T& t, float dt) { t.lateUpdate(dt); };
template <class T> concept HasDraw3D     = requires(T& t) { t.draw3D(); };
template <class T> concept HasDraw2D     = requires(T& t) { t.draw2D(); };
template <class T> concept HasDrawUI     = requires(T& t) { t.drawUI(); };
template <class T> concept HasOnDestroy  = requires(T& t) { t.onDestroy(); };

template <class T> constexpr int orderOf() {
    if constexpr (requires { T::order; }) return T::order; else return 0;
}
enum Hook : unsigned { HStart = 1, HUpdate = 2, HLate = 4, HDraw3D = 8, HDraw2D = 16, HDrawUI = 32, HDestroy = 64 };
}  // namespace detail

enum class Phase { Update, LateUpdate, Draw3D, Draw2D, DrawUI };

// Optional convenience base for components that need to reach their entity / siblings.
struct Behavior {
    Entity self = NullEntity;
    Scene* scene = nullptr;
    bool enabled = true;  // disabled behaviours skip all hooks except onDestroy

    template <class T> T& get() const;     // sibling component (asserts if missing)
    template <class T> T* tryGet() const;  // nullptr if missing
    template <class T> bool has() const;
    void destroy() const;                  // destroys this entity at the end of the frame
};

class IPool {
public:
    virtual ~IPool() = default;
    virtual unsigned hooks() const = 0;
    virtual int order() const = 0;
    virtual bool runStart() { return false; }
    virtual void runUpdate(float) {}
    virtual void runLateUpdate(float) {}
    virtual void runDraw3D() {}
    virtual void runDraw2D() {}
    virtual void runDrawUI() {}
    virtual void callOnDestroy(Entity) {}
    virtual void reset(Entity) = 0;
};

template <class T> class Pool;

class Scene {
public:
    using SystemFn = std::function<void(Scene&, float)>;

    Scene() = default;
    Scene(const Scene&) = delete;
    Scene& operator=(const Scene&) = delete;

    // ---- entities ----
    Entity create() {
        Entity e;
        if (!free_.empty()) { e = free_.back(); free_.pop_back(); }
        else { e = (Entity)masks_.size(); masks_.push_back(Mask{}); alive_.push_back(0); }
        alive_[(size_t)e] = 1;
        masks_[(size_t)e].reset();
        return e;
    }
    void destroy(Entity e) { if (alive(e)) dead_.push_back(e); }  // deferred to end of update()
    bool alive(Entity e) const { return e >= 0 && (size_t)e < alive_.size() && alive_[(size_t)e]; }
    int entityCount() const { return (int)masks_.size(); }        // slots incl. dead ones

    // ---- components ----
    template <class T, class... A> T& add(Entity e, A&&... args) {
        assert(alive(e));
        Pool<T>& p = pool<T>();
        masks_[(size_t)e].set((size_t)detail::componentId<T>());
        return p.set(e, T{std::forward<A>(args)...});
    }
    template <class T> bool has(Entity e) const { return alive(e) && masks_[(size_t)e].test((size_t)detail::componentId<T>()); }
    template <class T> T& get(Entity e) { assert(has<T>(e)); return pool<T>().data[(size_t)e]; }
    template <class T> T* tryGet(Entity e) { return has<T>(e) ? &pool<T>().data[(size_t)e] : nullptr; }
    template <class T> void remove(Entity e) { if (has<T>(e)) removed_.push_back({e, detail::componentId<T>()}); }  // deferred

    // Visit every entity that has all of Ts:  scene.each<Transform, Velocity>([&](Entity e, Transform& t, Velocity& v){...});
    template <class... Ts, class F> void each(F&& f) {
        (pool<Ts>(), ...);
        Mask want;
        (want.set((size_t)detail::componentId<Ts>()), ...);
        const int n = entityCount();
        for (Entity e = 0; e < n; ++e)
            if (alive_[(size_t)e] && (masks_[(size_t)e] & want) == want) f(e, pool<Ts>().data[(size_t)e]...);
    }

    // ---- free-function systems (for bulk data work) ----
    void system(Phase ph, SystemFn fn, int order = 0) {
        auto& list = systems_[(size_t)ph];
        auto it = std::upper_bound(list.begin(), list.end(), order, [](int o, const Sys& s) { return o < s.order; });
        list.insert(it, Sys{order, std::move(fn)});
    }

    // ---- frame (called by pro::run) ----
    void update(float dt) {
        begin();
        runStarts();
        runSystems(Phase::Update, dt);
        for (size_t i = 0; i < update_.size(); ++i) update_[i].pool->runUpdate(dt);
        runSystems(Phase::LateUpdate, dt);
        for (size_t i = 0; i < late_.size(); ++i) late_[i].pool->runLateUpdate(dt);
        end(true);
    }
    void draw3D() { begin(); runSystems(Phase::Draw3D, 0.f); for (size_t i = 0; i < draw3D_.size(); ++i) draw3D_[i].pool->runDraw3D(); end(false); }
    void draw2D() { begin(); runSystems(Phase::Draw2D, 0.f); for (size_t i = 0; i < draw2D_.size(); ++i) draw2D_[i].pool->runDraw2D(); end(false); }
    void drawUI() { begin(); runSystems(Phase::DrawUI, 0.f); for (size_t i = 0; i < drawUI_.size(); ++i) drawUI_[i].pool->runDrawUI(); end(false); }

    // Destroy everything (runs onDestroy hooks). Call outside of update().
    void clear() {
        for (Entity e = 0; e < entityCount(); ++e) destroy(e);
        flush();
    }

private:
    struct Entry { int order; IPool* pool; };
    struct Sys { int order; SystemFn fn; };

    template <class T> Pool<T>& pool() {
        const size_t id = (size_t)detail::componentId<T>();
        if (pools_.size() <= id) pools_.resize(id + 1);
        if (!pools_[id]) {
            auto p = std::make_unique<Pool<T>>(*this);
            IPool* raw = p.get();
            pools_[id] = std::move(p);
            if (iterating_ > 0) deferred_.push_back(raw); else registerHooks(raw);  // never reshuffle lists mid-iteration
        }
        return static_cast<Pool<T>&>(*pools_[id]);
    }

    static void insertByOrder(std::vector<Entry>& list, IPool* p) {
        auto it = std::upper_bound(list.begin(), list.end(), p->order(), [](int o, const Entry& e) { return o < e.order; });
        list.insert(it, Entry{p->order(), p});
    }
    void registerHooks(IPool* p) {
        const unsigned h = p->hooks();
        if (h & detail::HStart)  insertByOrder(start_, p);
        if (h & detail::HUpdate) insertByOrder(update_, p);
        if (h & detail::HLate)   insertByOrder(late_, p);
        if (h & detail::HDraw3D) insertByOrder(draw3D_, p);
        if (h & detail::HDraw2D) insertByOrder(draw2D_, p);
        if (h & detail::HDrawUI) insertByOrder(drawUI_, p);
    }

    void begin() { ++iterating_; }
    void end(bool doFlush) {
        if (--iterating_ == 0) {
            for (IPool* p : deferred_) registerHooks(p);
            deferred_.clear();
            if (doFlush) flush();
        }
    }
    void runStarts() {
        bool again;
        do {
            again = false;
            for (size_t i = 0; i < start_.size(); ++i) again |= start_[i].pool->runStart();
        } while (again);
    }
    void runSystems(Phase ph, float dt) {
        auto& list = systems_[(size_t)ph];
        for (size_t i = 0; i < list.size(); ++i) list[i].fn(*this, dt);
    }

    void dropComponent(Entity e, int id) {
        if (!alive(e) || !masks_[(size_t)e].test((size_t)id)) return;
        pools_[(size_t)id]->callOnDestroy(e);
        pools_[(size_t)id]->reset(e);
        masks_[(size_t)e].reset((size_t)id);
    }
    void flush() {
        while (!removed_.empty() || !dead_.empty()) {
            auto removals = std::move(removed_); removed_.clear();
            auto dying = std::move(dead_);       dead_.clear();
            for (auto& r : removals) dropComponent(r.first, r.second);
            for (Entity e : dying) {
                if (!alive(e)) continue;
                const Mask m = masks_[(size_t)e];
                for (size_t id = 0; id < pools_.size(); ++id)
                    if (pools_[id] && m.test(id)) pools_[id]->callOnDestroy(e);  // siblings still readable here
                for (size_t id = 0; id < pools_.size(); ++id)
                    if (pools_[id] && m.test(id)) pools_[id]->reset(e);
                masks_[(size_t)e].reset();
                alive_[(size_t)e] = 0;
                free_.push_back(e);
            }
        }
    }

    std::vector<Mask> masks_;  // bit i set = entity has component with id i
    std::vector<char> alive_;
    std::vector<Entity> free_, dead_;
    std::vector<std::pair<Entity, int>> removed_;
    std::vector<std::unique_ptr<IPool>> pools_;  // indexed by component id
    std::vector<Entry> start_, update_, late_, draw3D_, draw2D_, drawUI_;
    std::array<std::vector<Sys>, 5> systems_;
    std::vector<IPool*> deferred_;
    int iterating_ = 0;
};

template <class T>
class Pool final : public IPool {
public:
    explicit Pool(Scene& s) : scene_(s) {}

    std::deque<T> data;            // deque: references stay valid while entities are added
    std::vector<char> started;
    std::vector<Entity> pending;   // components waiting for start()

    unsigned hooks() const override {
        using namespace detail;
        return (HasStart<T> ? HStart : 0u) | (HasUpdate<T> ? HUpdate : 0u) | (HasLateUpdate<T> ? HLate : 0u) |
               (HasDraw3D<T> ? HDraw3D : 0u) | (HasDraw2D<T> ? HDraw2D : 0u) | (HasDrawUI<T> ? HDrawUI : 0u) |
               (HasOnDestroy<T> ? HDestroy : 0u);
    }
    int order() const override { return detail::orderOf<T>(); }

    T& set(Entity e, T&& value) {
        const size_t i = (size_t)e;
        if (i >= data.size()) { data.resize(i + 1); started.resize(i + 1, 0); }
        T& slot = data[i];
        slot = std::move(value);
        if constexpr (std::is_base_of_v<Behavior, T>) { slot.self = e; slot.scene = &scene_; }
        if constexpr (detail::HasStart<T>) { started[i] = 0; pending.push_back(e); }
        else started[i] = 1;
        return slot;
    }

    bool runStart() override {
        bool any = false;
        for (size_t i = 0; i < pending.size(); ++i) {  // start() may append to `pending`
            const Entity e = pending[i];
            if (!scene_.has<T>(e) || started[(size_t)e]) continue;
            started[(size_t)e] = 1;
            any = true;
            if constexpr (detail::HasStart<T>) data[(size_t)e].start();
        }
        pending.clear();
        return any;
    }
    void runUpdate(float dt) override     { if constexpr (detail::HasUpdate<T>)     visit([&](T& c) { c.update(dt); }); }
    void runLateUpdate(float dt) override { if constexpr (detail::HasLateUpdate<T>) visit([&](T& c) { c.lateUpdate(dt); }); }
    void runDraw3D() override             { if constexpr (detail::HasDraw3D<T>)     visit([&](T& c) { c.draw3D(); }); }
    void runDraw2D() override             { if constexpr (detail::HasDraw2D<T>)     visit([&](T& c) { c.draw2D(); }); }
    void runDrawUI() override             { if constexpr (detail::HasDrawUI<T>)     visit([&](T& c) { c.drawUI(); }); }

    void callOnDestroy(Entity e) override {
        if constexpr (detail::HasOnDestroy<T>)
            if (scene_.has<T>(e) && started[(size_t)e]) data[(size_t)e].onDestroy();
    }
    void reset(Entity e) override {
        if ((size_t)e < data.size()) { data[(size_t)e] = T{}; started[(size_t)e] = 0; }
    }

private:
    template <class F> void visit(F&& call) {
        const int n = scene_.entityCount();  // entities spawned during this pass wait for the next frame
        for (Entity e = 0; e < n && (size_t)e < data.size(); ++e) {
            if (!started[(size_t)e] || !scene_.has<T>(e)) continue;
            T& c = data[(size_t)e];
            if constexpr (std::is_base_of_v<Behavior, T>) { if (!c.enabled) continue; }
            call(c);
        }
    }
    Scene& scene_;
};

template <class T> T& Behavior::get() const { return scene->get<T>(self); }
template <class T> T* Behavior::tryGet() const { return scene->tryGet<T>(self); }
template <class T> bool Behavior::has() const { return scene->has<T>(self); }
inline void Behavior::destroy() const { scene->destroy(self); }

}  // namespace pro
