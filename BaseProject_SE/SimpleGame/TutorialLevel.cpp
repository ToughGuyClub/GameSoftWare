#include "stdafx.h"
#include "TutorialLevel.h"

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
    playerActor->recoil = shotCooldown > .15f ? -2.f : 0.f;
    playerActor->hurt = hurtTime;
    targetActor->SetPosition(Target());
    targetActor->SetVisible(!trainingComplete && growth.AvailablePoints() == 0);
    minimapActor->SetVisible(showMap);
    r.Begin(worldTime);
    scene.Render(r, ScenePass::World, camera, worldTime);
    r.EndWorld();
    scene.Render(r, ScenePass::Interface, camera, worldTime);
    r.Flush();
}

void TutorialLevel::DrawMinimap(Renderer& r)
{
    r.Rect(1010, 441, 244, 274, Color(.02f, .035f, .05f, .96f));
    r.Text(1024, 463, "주변 지도", Color(.86f, .86f, .79f));
    r.Rect(1023, 477, 218, 218, Color(.095f, .13f, .145f));
    r.Text(1025, 708, "청록: 나  주황: 목표  빨강: 적", Color(.7f, .76f, .74f));
}

void TutorialLevel::DrawMinimapContents(Renderer& r)
{
    const Vec2 origin(1023, 469);
    const float scale = 3.9f;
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
        if (o.kind == Kind::Pillar || o.kind == Kind::Rubble)
            r.Rect(p.x - 2, p.y - 1, 4, 3, Color(.39f, .43f, .43f));
        if (o.kind == Kind::Survivor)
            r.Ellipse(p, 2.5f, 2.5f, Color(.45f, .95f, .65f));
        if (o.kind == Kind::Medicine || o.kind == Kind::Cell)
            r.Ellipse(p, 1.7f, 1.7f, Color(.5f, .75f, 1));
    }
    for (const Zombie* z : zombies)
    {
        if (z->hp > 0 && z->VisibleInHierarchy())
        {
            r.Ellipse(point(z->Position()), 2, 2, Color(.95f, .35f, .28f));
        }
    }
    Vec2 t = point(Target());
    r.Quad(t + Vec2(0, -4), t + Vec2(4, 0), t + Vec2(0, 4), t + Vec2(-4, 0), amber);
    r.Ellipse(point(PlayerPosition()), 4, 4, cyan);
    // Camera footprint uses the same inverse projection as input, so it moves with the camera.
    Vec2 corners[4];
    Vec2 screenCorners[] = {{0, 0}, {1280, 0}, {1280, 800}, {0, 800}};
    for (int i = 0; i < 4; ++i)
        corners[i] = point(camera + Isometric::UnprojectGround(screenCorners[i] - Vec2(640, 425)));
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
