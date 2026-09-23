#pragma once
#include "SceneTypes.h"
#include <string>

class Renderer;
class SceneGraph;

class Actor
{
public:
    explicit Actor(std::string name = "Actor", ActorSpace space = ActorSpace::World, ScenePass pass = ScenePass::World);
    virtual ~Actor() = default;
    Actor(const Actor&) = delete;
    Actor& operator=(const Actor&) = delete;
    ActorId Id() const
    {
        return id;
    }
    const std::string& Name() const
    {
        return name;
    }
    Actor* Parent() const
    {
        return parent;
    }
    const std::vector<Actor*>& Children() const
    {
        return children;
    }
    ActorSpace Space() const
    {
        return space;
    }
    ScenePass Pass() const
    {
        return pass;
    }
    Vec2 LocalPosition() const
    {
        return position;
    }
    Vec2 Position() const;
    float Height() const;
    void SetPosition(Vec2 worldPosition);
    void SetLocalPosition(Vec2 localPosition);
    void SetHeight(float localHeight);
    void SetBounds(ClipRect localPixels);
    const ClipRect& Bounds() const
    {
        return bounds;
    }
    const ClipRect& SubtreeBounds() const;
    void SetClip(ClipRect localPixels);
    void ClearClip();
    void SetVisible(bool value);
    void SetEnabled(bool value);
    bool VisibleInHierarchy() const;
    bool ActiveInHierarchy() const;
    bool PendingDestroy() const
    {
        return pendingDestroy;
    }
    void SetTickEnabled(bool value);
    void SetLayer(int value)
    {
        layer = value;
    }
    void SetSortBias(int value)
    {
        sortBias = value;
    }
    int Layer() const
    {
        return layer;
    }
    int SortBias() const
    {
        return sortBias;
    }
    void Destroy();
    virtual void Tick(float dt)
    {
    }
    virtual void Draw(Renderer& renderer, const ActorView& view) const
    {
    }
    virtual void DrawShadow(Renderer& renderer, const ActorView& view) const
    {
    }
    virtual void EmitLights(std::vector<SceneLight>& lights, const ActorView& view) const
    {
    }

private:
    friend class SceneGraph;
    void DirtyBounds();
    Vec2 LocalProjection() const;
    ActorId id = 0;
    SceneGraph* scene = nullptr;
    Actor* parent = nullptr;
    std::vector<Actor*> children;
    std::string name;
    ActorSpace space;
    ScenePass pass;
    Vec2 position;
    float height = 0;
    ClipRect bounds, clip;
    mutable ClipRect subtree;
    mutable bool boundsDirty = true;
    bool visible = true, enabled = true, clipping = false, ticking = false, pendingDestroy = false;
    int layer = 40, sortBias = 0;
};
