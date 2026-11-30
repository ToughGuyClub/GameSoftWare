#include "stdafx.h"
#include "TutorialLevel.h"
#include <chrono>

Vec2 TutorialLevel::Screen(Vec2 p, float z) const
{
    return Isometric::Project(p - camera, z) + Vec2(640, 425);
}

void TutorialLevel::Draw(Renderer& r)
{
    if (!modelsPrepared)
    {
        Prepare(r);
    }
    playerActor->facing = facing;
    playerActor->stride = stride;
    playerActor->moving = moving;
    playerActor->recoil = shotCooldown;
    playerActor->hurt = hurtTime;
    Vec2 target;
    bool hasTarget = Target(target);
    targetActor->SetPosition(target);
    targetActor->SetVisible(hasTarget && !journalOpen);
    minimapActor->SetVisible(showMap);
    r.Begin(worldTime);
    const auto worldStart = std::chrono::steady_clock::now();
    scene.Render(r, ScenePass::World, camera, worldTime);
    const auto postStart = std::chrono::steady_clock::now();
    const auto worldActors = scene.Stats(ScenePass::World);
    r.EndWorld();
    const auto interfaceStart = std::chrono::steady_clock::now();
    scene.Render(r, ScenePass::Interface, camera, worldTime);
    const auto uploadStart = std::chrono::steady_clock::now();
    r.Flush();
    const auto end = std::chrono::steady_clock::now();
    auto milliseconds = [](auto start, auto finish)
    {
        return std::chrono::duration<double, std::milli>(finish - start).count();
    };
    renderProfile.worldMilliseconds = milliseconds(worldStart, postStart);
    renderProfile.postMilliseconds = milliseconds(postStart, interfaceStart);
    renderProfile.interfaceMilliseconds = milliseconds(interfaceStart, uploadStart);
    renderProfile.uploadMilliseconds = milliseconds(uploadStart, end);
    renderProfile.visibleWorldActors = worldActors.submitted;
    renderProfile.visitedWorldActors = worldActors.visited;
}

void TutorialLevel::DrawMinimap(Renderer& r)
{
    r.Rect(1010, 441, 244, 274, Color(.02f, .035f, .05f, .96f));
    r.Text(1024, 463, "지도 · 목격과 소문", Color(.86f, .86f, .79f));
    r.Rect(1023, 477, 218, 218, Color(.095f, .13f, .145f));
    r.Text(1025, 708, "빨강: 적 · 빈 점: 과거 정보", Color(.7f, .76f, .74f));
}

void TutorialLevel::DrawMinimapContents(Renderer& r)
{
    const Vec2 origin(1023, 469);
    const float scale = 200.f / (WorldLayout::Side - 1);
    const Color amber(.95f, .61f, .26f), cyan(.36f, .80f, .79f);
    auto point = [&](Vec2 p)
    {
        return Vec2(origin.x + 109 + (p.x - p.y) * scale * .5f, origin.y + 117 + (p.x + p.y) * scale * .5f);
    };
    for (const Object* oPtr : objects)
    {
        const Object& o = *oPtr;
        Vec2 p = point(o.Position());
        if (!o.VisibleInHierarchy())
        {
            continue;
        }
        if (o.kind == Kind::Pillar || o.kind == Kind::Rubble || o.kind == Kind::Building)
        {
            r.Rect(p.x - 2, p.y - 1, 4, 3, Color(.39f, .43f, .43f));
        }
        if (o.kind == Kind::Medicine || o.kind == Kind::Cell)
        {
            r.Ellipse(p, 1.7f, 1.7f, Color(.5f, .75f, 1));
        }
    }
    const char* labels[] = {"중앙", "서부", "동부", "남부", "북부"};
    for (int i = 0; i < VillageLayout::Count; ++i)
    {
        Vec2 p = point(VillageLayout::Villages()[i].center);
        Color color = expedition.Discovered(i) ? Color(.46f, .73f, .5f) : Color(.4f, .43f, .45f);
        r.Rect(p.x - 4, p.y - 3, 8, 6, color);
        r.Text(p.x + 5, p.y - 4, expedition.Discovered(i) ? labels[i] : "?", color);
    }
    for (const CharacterMemory& memory : playerActor->awareness.Memories())
    {
        if (!memory.alive || memory.Confidence(worldTime) < .15f)
        {
            continue;
        }
        Vec2 p = point(memory.position);
        Color color = memory.kind == CharacterKind::Zombie ? Color(.95f, .35f, .28f) : Color(.45f, .95f, .65f);
        r.Ellipse(p, 2.5f, 2.5f, color.Shade(.45f + memory.Confidence(worldTime) * .55f));
        if (!memory.visible)
        {
            r.Ellipse(p, 1.3f, 1.3f, Color(.095f, .13f, .145f));
        }
    }
    Vec2 target;
    if (Target(target))
    {
        Vec2 t = point(target);
        r.Quad(t + Vec2(0, -4), t + Vec2(4, 0), t + Vec2(0, 4), t + Vec2(-4, 0), amber);
    }
    r.Ellipse(point(PlayerPosition()), 4, 4, cyan);
    // Camera footprint uses the same inverse projection as input, so it moves with the camera.
    Vec2 corners[4];
    Vec2 screenCorners[] = {{0, 0}, {1280, 0}, {1280, 800}, {0, 800}};
    for (int i = 0; i < 4; ++i)
    {
        corners[i] = point(camera + Isometric::UnprojectGround(screenCorners[i] - Vec2(640, 425)));
    }
    for (int i = 0; i < 4; ++i)
    {
        Vec2 a = corners[i], b = corners[(i + 1) % 4];
        r.Line(a, b, 1, Color(.6f, .75f, .8f, .5f));
    }
}

void TutorialLevel::MouseMove(Vec2 p)
{
    mouse = p;
    mouseAim = true;
}
