#include "stdafx.h"
#include "SceneGraph.h"

void SceneGraph::Adopt(std::unique_ptr<Actor> actor, Actor* parent)
{
    if (parent && (parent->scene != this || parent->pendingDestroy || parent->space != actor->space ||
                   parent->pass != actor->pass))
    {
        throw std::invalid_argument("Actor parent must belong to the same scene, space and render pass");
    }
    actor->id = nextId++;
    actor->scene = this;
    actor->parent = parent;
    Actor* pointer = actor.get();
    actors.emplace(pointer->id, std::move(actor));
    (parent ? parent->children : roots).push_back(pointer);
    if (parent)
    {
        parent->DirtyBounds();
    }
    if (pointer->ticking)
    {
        ticking.push_back(pointer->id);
    }
}
Actor* SceneGraph::Find(ActorId id) const
{
    auto found = actors.find(id);
    return found == actors.end() ? nullptr : found->second.get();
}
bool SceneGraph::Reparent(ActorId childId, ActorId parentId, bool keepWorldPosition)
{
    if (traversing)
    {
        return false;
    }
    Actor* child = Find(childId);
    Actor* parent = Find(parentId);
    if (!child || child->pendingDestroy || (parentId && !parent) ||
        (parent && (parent->pendingDestroy || parent->space != child->space || parent->pass != child->pass)))
    {
        return false;
    }
    for (Actor* p = parent; p; p = p->parent)
    {
        if (p == child)
        {
            return false;
        }
    }
    Vec2 position = child->Position();
    float height = child->Height();
    auto& siblings = child->parent ? child->parent->children : roots;
    siblings.erase(std::remove(siblings.begin(), siblings.end(), child), siblings.end());
    if (child->parent)
    {
        child->parent->DirtyBounds();
    }
    child->parent = parent;
    (parent ? parent->children : roots).push_back(child);
    if (keepWorldPosition)
    {
        child->position = parent ? position - parent->Position() : position;
        child->height = height - (parent ? parent->Height() : 0);
    }
    child->DirtyBounds();
    return true;
}
void SceneGraph::SetTicking(Actor& actor, bool value)
{
    if (actor.ticking == value)
    {
        return;
    }
    actor.ticking = value;
    if (value)
    {
        ticking.push_back(actor.id);
    }
    else
    {
        ticking.erase(std::remove(ticking.begin(), ticking.end(), actor.id), ticking.end());
    }
}
void SceneGraph::MarkDestroyed(Actor& actor)
{
    if (actor.pendingDestroy)
    {
        return;
    }
    actor.pendingDestroy = true;
    actor.DirtyBounds();
    for (Actor* child : actor.children)
    {
        MarkDestroyed(*child);
    }
    pending.push_back(actor.id);
}
void SceneGraph::Destroy(ActorId id)
{
    if (Actor* actor = Find(id))
    {
        MarkDestroyed(*actor);
    }
}
void SceneGraph::FlushDestroyed()
{
    if (traversing)
    {
        return;
    }
    for (ActorId id : pending)
    {
        Actor* actor = Find(id);
        if (!actor)
        {
            continue;
        }
        auto& siblings = actor->parent ? actor->parent->children : roots;
        siblings.erase(std::remove(siblings.begin(), siblings.end(), actor), siblings.end());
        ticking.erase(std::remove(ticking.begin(), ticking.end(), id), ticking.end());
        actors.erase(id);
    }
    pending.clear();
    items.clear();
}
void SceneGraph::Clear()
{
    if (traversing)
    {
        throw std::logic_error("Cannot clear a scene during traversal");
    }
    roots.clear();
    ticking.clear();
    pending.clear();
    items.clear();
    actors.clear();
    worldStats = {};
    uiStats = {};
    // ID를 재사용하지 않아 이전 장면에서 받은 ID가 다른 액터를 가리키지 않는다.
}
void SceneGraph::Update(float dt)
{
    auto snapshot = ticking;
    Traversal guard(traversing);
    for (ActorId id : snapshot)
    {
        Actor* actor = Find(id);
        if (actor && actor->ticking && actor->ActiveInHierarchy())
        {
            actor->Tick(dt);
        }
    }
}
void SceneGraph::Visit(Actor& actor, Vec2 origin, Vec2 worldPosition, ClipRect inheritedClip)
{
    ++collecting.visited;
    if (!actor.enabled || !actor.visible || actor.pendingDestroy)
    {
        ++collecting.culledBranches;
        return;
    }
    origin = origin + actor.LocalProjection();
    worldPosition = worldPosition + actor.position;
    ClipRect clip = actor.clipping ? inheritedClip.Intersect(actor.clip.Translated(origin)) : inheritedClip;
    if (clip.Empty() || !actor.SubtreeBounds().Translated(origin).Intersects(clip))
    {
        ++collecting.culledBranches;
        return;
    }
    if (actor.bounds.Translated(origin).Intersects(clip))
    {
        items.push_back(
            {&actor, origin, clip, actor.space == ActorSpace::World ? worldPosition.x + worldPosition.y : 0.f});
    }
    for (Actor* child : actor.children)
    {
        Visit(*child, origin, worldPosition, clip);
    }
}
const std::vector<SceneGraph::Item>& SceneGraph::Collect(ScenePass pass, Vec2 camera, ClipRect viewport)
{
    if (traversing)
    {
        throw std::logic_error("Cannot collect a scene during traversal");
    }
    items.clear();
    collecting = {};
    for (Actor* root : roots)
    {
        if (root->pass != pass)
        {
            continue;
        }
        Vec2 offset = root->space == ActorSpace::World ? Vec2(640, 425) - Isometric::Project(camera) : Vec2();
        Visit(*root, offset, {}, viewport);
    }
    std::sort(items.begin(), items.end(),
              [](const Item& a, const Item& b)
              {
                  return RenderSortKey{a.actor->layer, a.depth, a.actor->sortBias, a.actor->id} <
                         RenderSortKey{b.actor->layer, b.depth, b.actor->sortBias, b.actor->id};
              });
    collecting.submitted = items.size();
    (pass == ScenePass::World ? worldStats : uiStats) = collecting;
    return items;
}
