#pragma once
#include "Actor.h"
#include <memory>
#include <stdexcept>
#include <unordered_map>
#include <utility>

class SceneGraph
{
public:
    struct Item
    {
        Actor* actor;
        Vec2 origin;
        ClipRect clip;
        float depth;
    };
    struct Statistics
    {
        size_t visited = 0, culledBranches = 0, submitted = 0;
    };
    SceneGraph() = default;
    SceneGraph(const SceneGraph&) = delete;
    SceneGraph& operator=(const SceneGraph&) = delete;

    template <typename T, typename... Args> T& Create(Actor* parent, Args&&... args)
    {
        std::unique_ptr<T> value(new T(std::forward<Args>(args)...));
        T& result = *value;
        Adopt(std::move(value), parent);
        return result;
    }
    Actor* Find(ActorId id) const;
    bool Reparent(ActorId child, ActorId parent = 0, bool keepWorldPosition = true);
    void Destroy(ActorId id);
    void FlushDestroyed();
    void Clear();
    void Update(float dt);
    const std::vector<Item>& Collect(ScenePass pass, Vec2 camera, ClipRect viewport = {0, 0, 1280, 800});
    void Render(Renderer& renderer, ScenePass pass, Vec2 camera, float time);
    Statistics Stats(ScenePass pass) const
    {
        return pass == ScenePass::World ? worldStats : uiStats;
    }
    size_t Size() const
    {
        return actors.size();
    }

private:
    friend class Actor;
    struct Traversal
    {
        explicit Traversal(bool& flag) : flag(flag)
        {
            if (flag)
            {
                throw std::logic_error("Scene traversal cannot be nested");
            }
            flag = true;
        }
        ~Traversal()
        {
            flag = false;
        }
        bool& flag;
    };
    void Adopt(std::unique_ptr<Actor> actor, Actor* parent);
    void SetTicking(Actor& actor, bool value);
    void Visit(Actor& actor, Vec2 origin, Vec2 worldPosition, ClipRect clip);
    void MarkDestroyed(Actor& actor);
    std::unordered_map<ActorId, std::unique_ptr<Actor>> actors;
    std::vector<Actor*> roots;
    std::vector<ActorId> ticking, pending;
    std::vector<Item> items;
    ActorId nextId = 1;
    Statistics collecting, worldStats, uiStats;
    bool traversing = false;
};
