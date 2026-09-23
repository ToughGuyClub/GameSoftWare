// 별도 CPU 테스트. Actor.cpp와 SceneGraph.cpp만 연결하며 OpenGL을 사용하지 않는다.
#include "SceneGraph.h"
#include <functional>
#include <iostream>
#include <stdexcept>

namespace
{
    void Require(bool value, const char* message)
    {
        if (!value)
        {
            throw std::runtime_error(message);
        }
    }
    bool Near(float a, float b)
    {
        return std::abs(a - b) < .001f;
    }
    bool Same(Vec2 a, Vec2 b)
    {
        return Near(a.x, b.x) && Near(a.y, b.y);
    }
    const SceneGraph::Item* FindItem(const std::vector<SceneGraph::Item>& items, ActorId id)
    {
        for (const auto& item : items)
        {
            if (item.actor->Id() == id)
            {
                return &item;
            }
        }
        return nullptr;
    }
    class Probe : public Actor
    {
    public:
        explicit Probe(ActorSpace space = ActorSpace::Screen, ScenePass pass = ScenePass::Interface)
            : Actor("Probe", space, pass)
        {
            SetBounds({-5, -5, 5, 5});
            SetTickEnabled(true);
        }
        void Tick(float dt) override
        {
            ++ticks;
            elapsed += dt;
            if (action)
            {
                action();
            }
        }
        int ticks = 0;
        float elapsed = 0;
        std::function<void()> action;
    };

    void CheckTransformAndReparent()
    {
        SceneGraph scene;
        auto& parent = scene.Create<Actor>(nullptr, "Parent");
        parent.SetPosition({2, 3});
        parent.SetHeight(7);
        auto& child = scene.Create<Probe>(&parent, ActorSpace::World, ScenePass::World);
        child.SetLocalPosition({1, -1});
        child.SetHeight(4);
        Require(Same(child.Position(), {3, 2}) && Near(child.Height(), 11), "Inherited world transform");
        const auto* item = FindItem(scene.Collect(ScenePass::World, {}), child.Id());
        Require(item && Same(item->origin, {680, 514}), "Projected hierarchy includes height");
        parent.SetPosition({4, 3});
        Require(Same(child.Position(), {5, 2}), "Parent movement moves child");
        auto& other = scene.Create<Actor>(nullptr, "Other parent");
        other.SetPosition({10, -4});
        other.SetHeight(20);
        Require(scene.Reparent(child.Id(), other.Id()), "Reparent accepted");
        Require(Same(child.Position(), {5, 2}) && Near(child.Height(), 11), "Reparent preserves world transform");
        Require(Same(child.LocalPosition(), {-5, 6}), "New local position");
        Require(!scene.Reparent(other.Id(), child.Id()), "Cycle rejected");
        Require(!scene.Reparent(child.Id(), child.Id()), "Self parent rejected");
        auto& screen = scene.Create<Actor>(nullptr, "Screen", ActorSpace::Screen, ScenePass::World);
        Require(!scene.Reparent(child.Id(), screen.Id()), "Mixed spaces rejected");
        Require(scene.Reparent(child.Id()), "Detach to root");
        Require(!child.Parent() && Same(child.Position(), {5, 2}) && Near(child.Height(), 11),
                "Detach preserves transform");
        Require(scene.Reparent(child.Id(), parent.Id(), false), "Local transform reparent accepted");
        Require(Same(child.Position(), {9, 5}), "Local transform can be preserved instead");
        const auto* shifted = FindItem(scene.Collect(ScenePass::World, {1, 1}), child.Id());
        Require(shifted && Same(shifted->origin,
                                Vec2(640, 425) + Isometric::Project(child.Position() - Vec2(1, 1), child.Height())),
                "Camera offset applied once");
        SceneGraph foreign;
        bool rejected = false;
        try
        {
            foreign.Create<Actor>(&parent, "Invalid child");
        }
        catch (const std::invalid_argument&)
        {
            rejected = true;
        }
        Require(rejected && foreign.Size() == 0, "Foreign parent rejected without adoption");
    }

    void CheckClippingAndDirtyBounds()
    {
        SceneGraph scene;
        auto& root = scene.Create<Actor>(nullptr, "Root", ActorSpace::Screen, ScenePass::Interface);
        root.SetPosition({10, 20});
        root.SetClip({0, 0, 100, 100});
        auto& group = scene.Create<Actor>(&root, "Clip group", ActorSpace::Screen, ScenePass::Interface);
        group.SetLocalPosition({30, 10});
        group.SetClip({0, 0, 60, 60});
        auto& child = scene.Create<Probe>(&group);
        child.SetLocalPosition({5, 5});
        child.SetBounds({-20, -20, 100, 100});
        const auto* item = FindItem(scene.Collect(ScenePass::Interface, {}, {0, 0, 200, 200}), child.Id());
        Require(item && Same(item->origin, {45, 35}), "Screen hierarchy translation");
        Require(item->clip.left == 40 && item->clip.top == 30 && item->clip.right == 100 && item->clip.bottom == 90,
                "Nested clips intersect in screen space");
        group.SetLocalPosition({1000, 10});
        Require(scene.Collect(ScenePass::Interface, {}, {0, 0, 200, 200}).empty(),
                "Parent movement invalidates cached bounds");
        group.SetLocalPosition({30, 10});
        Require(scene.Collect(ScenePass::Interface, {}).size() == 1, "Returning group visible again");
        group.SetClip({0, 0, 0, 0});
        Require(scene.Collect(ScenePass::Interface, {}).empty(), "Empty clip rejects subtree");
        group.ClearClip();
        root.SetVisible(false);
        Require(scene.Collect(ScenePass::Interface, {}).empty(), "Ancestor visibility inherited");
        scene.Update(.25f);
        Require(child.ticks == 1, "Invisible actors still simulate");
        root.SetEnabled(false);
        scene.Update(.25f);
        Require(child.ticks == 1 && !child.ActiveInHierarchy(), "Disabled ancestor stops updates");
        root.SetEnabled(true);
        root.SetVisible(true);
        child.SetLocalPosition({1000, 1000});
        Require(scene.Collect(ScenePass::Interface, {}).empty(), "Child movement invalidates ancestor bounds");
        child.SetPosition({50, 50});
        Require(scene.Collect(ScenePass::Interface, {}).size() == 1, "SetPosition compensates parent transform");
        Require(scene.Collect(ScenePass::World, {}).empty(), "Render passes stay separate");
    }

    void CheckCullingAndOrdering()
    {
        SceneGraph scene;
        auto& nearGroup = scene.Create<Actor>(nullptr, "Near");
        auto& farGroup = scene.Create<Actor>(nullptr, "Far");
        farGroup.SetPosition({100, 100});
        auto& near = scene.Create<Probe>(&nearGroup, ActorSpace::World, ScenePass::World);
        auto& far = scene.Create<Probe>(&nearGroup, ActorSpace::World, ScenePass::World);
        near.SetLocalPosition({-2, 1});
        far.SetLocalPosition({1, 0});
        // 서로 다른 가지의 액터도 동일한 깊이에서는 안정적으로 정렬한다.
        auto& anotherGroup = scene.Create<Actor>(nullptr, "Another visible group");
        auto& tie = scene.Create<Probe>(&anotherGroup, ActorSpace::World, ScenePass::World);
        tie.SetLocalPosition({1, 0});
        for (int i = 0; i < 128; ++i)
        {
            auto& leaf = scene.Create<Probe>(&farGroup, ActorSpace::World, ScenePass::World);
            leaf.SetLocalPosition({static_cast<float>(i % 8), static_cast<float>(i / 8)});
        }
        const auto& items = scene.Collect(ScenePass::World, {});
        Require(items.size() == 3 && items[0].actor == &near && items[1].actor == &far && items[2].actor == &tie,
                "Depth and stable ID sort across branches");
        Require(scene.Stats(ScenePass::World).visited == 6, "Offscreen branch skips its 128 children");
        scene.Update(.1f);
        const auto* offscreen = static_cast<const Probe*>(farGroup.Children().front());
        Require(offscreen->ticks == 1, "Culled actors still update");
        tie.SetSortBias(-1);
        Require(scene.Collect(ScenePass::World, {})[1].actor == &tie, "Sort bias resolves equal depth");
        far.SetLayer(1);
        Require(scene.Collect(ScenePass::World, {})[0].actor == &far, "Layer precedes depth");
    }

    void CheckCreationDuringTick()
    {
        SceneGraph scene;
        auto& first = scene.Create<Probe>(nullptr);
        ActorId spawnedId = 0;
        first.action = [&]()
        {
            if (!spawnedId)
            {
                spawnedId = scene.Create<Probe>(nullptr).Id();
            }
        };
        scene.Update(.1f);
        auto* spawned = static_cast<Probe*>(scene.Find(spawnedId));
        Require(spawned && spawned->ticks == 0, "New actors wait for the next update");
        scene.Update(.1f);
        Require(first.ticks == 2 && spawned->ticks == 1, "New actor joins subsequent updates");
        spawned->SetTickEnabled(false);
        scene.Update(.1f);
        Require(spawned->ticks == 1, "Tick registration can be disabled");
        spawned->SetTickEnabled(true);
        scene.Update(.1f);
        Require(spawned->ticks == 2, "Tick registration can resume");
    }

    void CheckDeferredLifetime()
    {
        SceneGraph scene;
        auto& root = scene.Create<Actor>(nullptr, "Root", ActorSpace::Screen, ScenePass::Interface);
        auto& child = scene.Create<Probe>(&root);
        auto& grandchild = scene.Create<Probe>(&child);
        ActorId rootId = root.Id(), childId = child.Id(), grandchildId = grandchild.Id();
        child.action = [&]()
        {
            root.Destroy();
            scene.FlushDestroyed();
            Require(scene.Find(childId) == &child, "No deletion during update traversal");
        };
        scene.Update(.1f);
        Require(root.PendingDestroy() && child.PendingDestroy() && grandchild.PendingDestroy(),
                "Destroy marks descendants");
        Require(grandchild.ticks == 0 && scene.Collect(ScenePass::Interface, {}).empty(),
                "Destroyed actors stop update and rendering immediately");
        Require(!scene.Reparent(childId), "Pending child cannot escape destruction");
        scene.FlushDestroyed();
        Require(scene.Size() == 0 && !scene.Find(rootId) && !scene.Find(childId) && !scene.Find(grandchildId),
                "Recursive destruction removes all owned actors");
        auto& replacement = scene.Create<Probe>(nullptr);
        ActorId replacementId = replacement.Id();
        Require(replacementId > grandchildId, "Destroyed IDs are not reused");
        scene.Clear();
        auto& fresh = scene.Create<Probe>(nullptr);
        Require(fresh.Id() > replacementId && !scene.Find(replacementId), "Clear cannot revive old handles");
        fresh.action = []()
        {
            throw std::runtime_error("Test update exception");
        };
        try
        {
            scene.Update(.1f);
        }
        catch (const std::runtime_error&)
        {
        }
        scene.Clear();
        Require(scene.Size() == 0, "Traversal guard released on exception");
    }
}

int main()
{
    try
    {
        CheckTransformAndReparent();
        CheckClippingAndDirtyBounds();
        CheckCullingAndOrdering();
        CheckCreationDuringTick();
        CheckDeferredLifetime();
        std::cout << "Scene graph checks passed\n";
        return 0;
    }
    catch (const std::exception& e)
    {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
