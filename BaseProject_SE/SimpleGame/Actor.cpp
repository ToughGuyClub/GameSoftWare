#include "stdafx.h"
#include "Actor.h"
#include "SceneGraph.h"

Actor::Actor(std::string name, ActorSpace space, ScenePass pass) : name(std::move(name)), space(space), pass(pass)
{
}

Vec2 Actor::Position() const
{
    return parent ? parent->Position() + position : position;
}
float Actor::Height() const
{
    return height + (parent ? parent->Height() : 0);
}
Vec2 Actor::LocalProjection() const
{
    return space == ActorSpace::World ? Isometric::Project(position, height) : position + Vec2(0, -height);
}
void Actor::DirtyBounds()
{
    boundsDirty = true;
    if (parent)
    {
        parent->DirtyBounds();
    }
}
void Actor::SetPosition(Vec2 worldPosition)
{
    SetLocalPosition(parent ? worldPosition - parent->Position() : worldPosition);
}
void Actor::SetLocalPosition(Vec2 localPosition)
{
    if (position.x == localPosition.x && position.y == localPosition.y)
    {
        return;
    }
    position = localPosition;
    if (parent)
    {
        parent->DirtyBounds();
    }
}
void Actor::SetHeight(float localHeight)
{
    if (height == localHeight)
    {
        return;
    }
    height = localHeight;
    if (parent)
    {
        parent->DirtyBounds();
    }
}
void Actor::SetBounds(ClipRect localPixels)
{
    bounds = localPixels;
    DirtyBounds();
}
const ClipRect& Actor::SubtreeBounds() const
{
    if (boundsDirty)
    {
        subtree = bounds;
        for (const Actor* child : children)
        {
            if (child->enabled && child->visible && !child->pendingDestroy)
            {
                subtree.Include(child->SubtreeBounds().Translated(child->LocalProjection()));
            }
        }
        boundsDirty = false;
    }
    return subtree;
}
void Actor::SetClip(ClipRect localPixels)
{
    clip = localPixels;
    clipping = true;
}
void Actor::ClearClip()
{
    clipping = false;
}
void Actor::SetVisible(bool value)
{
    if (visible != value)
    {
        visible = value;
        DirtyBounds();
    }
}
void Actor::SetEnabled(bool value)
{
    if (enabled != value)
    {
        enabled = value;
        DirtyBounds();
    }
}
bool Actor::ActiveInHierarchy() const
{
    return enabled && !pendingDestroy && (!parent || parent->ActiveInHierarchy());
}
bool Actor::VisibleInHierarchy() const
{
    return visible && ActiveInHierarchy() && (!parent || parent->VisibleInHierarchy());
}
void Actor::SetTickEnabled(bool value)
{
    if (scene)
    {
        scene->SetTicking(*this, value);
    }
    else
    {
        ticking = value;
    }
}
void Actor::Destroy()
{
    if (scene)
    {
        scene->Destroy(id);
    }
}
