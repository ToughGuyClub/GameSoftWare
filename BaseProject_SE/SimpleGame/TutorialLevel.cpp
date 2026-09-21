#include "stdafx.h"
#include "TutorialLevel.h"
#include <algorithm>
#include <cctype>
#include <cstdio>

namespace
{
    const Color ink(0.035f, 0.05f, 0.065f), pale(0.86f, 0.86f, 0.79f);
    const Color amber(0.95f, 0.61f, 0.26f), cyan(0.36f, 0.80f, 0.79f);
    float Noise(int x, int y)
    {
        uint32_t h = static_cast<uint32_t>(x) * 374761393u + static_cast<uint32_t>(y) * 668265263u;
        h = (h ^ (h >> 13)) * 1274126177u;
        return (h & 65535u) / 65535.0f;
    }
}

Vec2 TutorialLevel::Screen(Vec2 p, float z) const
{
    return Isometric::Project(p - camera, z) + Vec2(640, 425);
}

void TutorialLevel::Prism(Renderer& r, Vec2 p, float w, float d, float h, Color c, int material)
{
    r.CachedPrism(Screen(p), w, d, h, c, material);
}

void TutorialLevel::DrawPerson(Renderer& r, Vec2 p, bool marine, float phase, Color c)
{
    Vec2 s = Screen(p);
    r.Ellipse(s + Vec2(4, 2), marine ? 20.0f : 12.0f, 7, Color(0, 0, 0, .30f));
    if (marine)
    {
        float angle = std::atan2(facing.y, facing.x);
        int octant = (static_cast<int>(std::round(angle / 0.78539816f)) + 8) % 8;
        const int rows[8] = {6, 7, 0, 1, 2, 3, 4, 5};
        int frame = moving ? static_cast<int>(phase * 1.2f) % 4 : 1;
        r.Sprite(s, rows[octant], frame, shotCooldown > .15f ? -2.f : 0.f,
                 hurtTime > .5f ? Color(1, .55f, .55f) : Color());
    }
    else
    {
        r.Rect(s.x - 7, s.y - 14, 5, 13, Color(.16f, .18f, .17f));
        r.Rect(s.x + 2, s.y - 14, 5, 13, Color(.16f, .18f, .17f));
        r.Quad(s + Vec2(-7, -30), s + Vec2(7, -30), s + Vec2(10, -9), s + Vec2(-10, -9), c);
        r.Rect(s.x - 6, s.y - 40, 12, 12, Color(.65f, .53f, .40f));
        r.Rect(s.x - 7, s.y - 41, 14, 5, c.Shade(.7f));
        r.Rect(s.x - 2, s.y - 27, 4, 10, amber.Shade(.65f));
    }
}

void TutorialLevel::DrawObject(Renderer& r, const Object& o)
{
    if (o.collected)
    {
        return;
    }
    Vec2 s = Screen(o.pos);
    if (s.x < -150 || s.x > 1430 || s.y < -100 || s.y > 1000)
    {
        return;
    }
    if (o.kind == Kind::Survivor)
    {
        DrawPerson(r, o.pos, false, 0, o.color);
        return;
    }
    int material = (o.kind == Kind::Pillar || o.kind == Kind::Rubble || o.kind == Kind::Fire) ? 1 : 2;
    Prism(r, o.pos, o.w, o.d, o.h, o.color, material);
    if (o.kind == Kind::Fire)
    {
        r.Flame(s + Vec2(0, -8), 66, 118, static_cast<float>(o.id % 13));
    }
    else if (o.kind == Kind::Pillar)
    {
        r.Line(s + Vec2(0, -o.h), s + Vec2(0, -o.h + 13), 2, ink);
        r.Line(s + Vec2(0, -o.h + 13), s + Vec2(6, -o.h + 22), 2, ink);
        if (o.h > 75)
        {
            r.Rect(s.x - 4, s.y - o.h - 15, 2, 17, Color(.22f, .17f, .13f));
        }
    }
    else if (o.kind == Kind::Medicine)
    {
        r.Rect(s.x - 7, s.y - 17, 14, 4, pale);
        r.Rect(s.x - 2, s.y - 22, 4, 14, pale);
    }
    else if (o.kind == Kind::Cell)
    {
        r.Rect(s.x - 8, s.y - 13, 16, 6, cyan);
        r.Glow(s + Vec2(0, -12), 12, Color(.1f, .6f, 1, .5f), 2);
    }
}

void TutorialLevel::Draw(Renderer& r)
{
    if (!modelsPrepared)
    {
        Prepare(r);
    }
    r.Begin(worldTime);
    for (const Object& o : objects)
        if (o.kind == Kind::Fire)
            r.Light(Screen(o.pos, 12), Color(1, .47f, .16f), 230, 2.3f + std::sin(worldTime * 9) * .15f);
    r.Light(Screen(player, 48), Color(.28f, .67f, 1), 170, .55f);
    for (const Bolt& b : bolts)
        r.Light(Screen(b.pos, 42), Color(.18f, .7f, 1), 110, 2);
    for (const Burst& b : bursts)
        r.Light(Screen(b.pos, 40), Color(.2f, .8f, 1), 170, (1 - b.age / .65f) * 4);
    r.Rect(0, 0, 1280, 800, Color(.065f, .085f, .095f));
    // Tile paint varies deterministically. This tutorial intentionally has a finite boundary.
    for (int sum = -WorldLayout::Half * 2; sum <= WorldLayout::Half * 2; ++sum)
        for (int x = -WorldLayout::Half; x <= WorldLayout::Half; ++x)
        {
            int y = sum - x;
            if (y < -WorldLayout::Half || y > WorldLayout::Half)
                continue;
            Vec2 p(static_cast<float>(x), static_cast<float>(y)), s = Screen(p);
            if (s.x < -80 || s.x > 1360 || s.y < -40 || s.y > 850)
                continue;
            float n = Noise(x, y);
            bool path = std::abs(x - y) < 2 || std::abs(x + y) < 2;
            Color c = path ? Color(.24f + n * .035f, .25f + n * .035f, .23f + n * .035f)
                           : Color(.17f + n * .05f, .20f + n * .04f, .20f + n * .04f);
            bool water = layout.At(x, y) == WorldLayout::Water;
            r.MaterialQuad(Screen(p + Vec2(-.5f, -.5f)), Screen(p + Vec2(.5f, -.5f)), Screen(p + Vec2(.5f, .5f)),
                           Screen(p + Vec2(-.5f, .5f)), c, water ? 6 : 3, 1, 1, water ? x - .5f : 0.f,
                           water ? y - .5f : 0.f);
            if (n > .65f)
                r.Line(s + Vec2(-8, -3), s + Vec2(12, 4), 1, c.Shade(.62f));
            if (n < .15f)
                r.Ellipse(s + Vec2(7, 2), 7, 2, Color(.10f, .12f, .12f, .4f));
        }
    DrawShadows(r);
    Vec2 fire = Screen({-2, 1.7f});
    for (int i = 7; i > 0; --i)
        r.Ellipse(fire, static_cast<float>(i * 18), i * 8.0f, Color(.95f, .43f, .12f, .025f));
    if (!trainingComplete && growth.AvailablePoints() == 0)
    {
        Vec2 t = Screen(Target());
        float pulse = 1 + std::sin(worldTime * 3) * .10f;
        r.Ellipse(t, 26 * pulse, 12 * pulse, Color(.95f, .64f, .28f, .18f));
    }
    struct Entry
    {
        RenderSortKey key;
        int index;
    };
    std::vector<Entry> queue;
    for (int i = 0; i < static_cast<int>(objects.size()); ++i)
        queue.push_back({{1, objects[i].pos.x + objects[i].pos.y, 0, objects[i].id}, i});
    queue.push_back({{1, player.x + player.y, 0, 100000}, -1});
    for (int i = 0; i < static_cast<int>(zombies.size()); ++i)
        if (zombies[i].hp > 0)
            queue.push_back({{1, zombies[i].pos.x + zombies[i].pos.y, 0, static_cast<uint32_t>(200000 + i)}, -2 - i});
    std::sort(queue.begin(), queue.end(),
              [](const Entry& a, const Entry& b)
              {
                  return a.key < b.key;
              });
    for (const Entry& e : queue)
        if (e.index <= -2)
            DrawZombie(r, zombies[-e.index - 2]);
        else if (e.index == -1)
            DrawPerson(r, player, true, stride, Color(.20f, .34f, .43f));
        else
            DrawObject(r, objects[e.index]);
    for (const Bolt& b : bolts)
    {
        Vec2 p = Screen(b.pos, 42), trail = Isometric::Project(b.velocity) * .025f;
        r.Glow(p, 22, Color(.1f, .6f, 1, .75f), 3);
        r.Line(p - trail, p, 5, Color(.3f, 1.5f, 2.4f));
        r.Ellipse(p, 4, 3, Color(1.8f, 2.7f, 3));
    }
    for (const Burst& b : bursts)
    {
        Vec2 p = Screen(b.pos, 40);
        float life = 1 - b.age / .65f;
        r.Glow(p, 24 + b.age * 120, Color(.2f, .75f, 1, life * .7f), 3);
        for (int i = 0; i < 14; ++i)
        {
            float a = i * 6.2831853f / 14 + b.seed;
            Vec2 offset(std::cos(a), std::sin(a) * .65f);
            r.Line(p + offset * (b.age * 125), p + offset * (b.age * 125 + 9 * life), 2 * life,
                   Color(.3f, 1.4f, 2, life));
        }
        r.Ellipse(p, 8 * life, 6 * life, Color(1.5f, 2.5f, 3, life));
    }
    // Airborne ash, drifting fog, and edge shade establish the abandoned settlement mood.
    for (int i = 0; i < 54; ++i)
    {
        float x = std::fmod(i * 97.1f + worldTime * (5 + i % 4), 1320.0f) - 20;
        float y = std::fmod(i * 43.7f + worldTime * (2 + i % 3), 840.0f) - 20;
        r.Line({x, y}, {x + 2, y - 1}, 1, Color(.70f, .71f, .65f, .20f));
    }
    for (int i = 0; i < 8; ++i)
    {
        float x = std::fmod(i * 211.0f + worldTime * 7, 1600.0f) - 160;
        r.Ellipse({x, 570.0f + i % 3 * 30}, 220, 23, Color(.48f, .52f, .49f, .012f));
    }
    for (int i = 0; i < 12; ++i)
    {
        r.Rect(0, i * 5.0f, 1280, 5, Color(0, 0, 0, .23f * (1 - i / 12.0f)));
        r.Rect(0, 795 - i * 5.0f, 1280, 5, Color(0, 0, 0, .26f * (1 - i / 12.0f)));
    }
    r.EndWorld();
    DrawHud(r);
    r.Flush();
}

void TutorialLevel::DrawMinimap(Renderer& r)
{
    const Vec2 origin(1023, 469);
    const float scale = 3.9f;
    r.Rect(1010, 441, 244, 274, Color(.02f, .035f, .05f, .96f));
    r.Text(1024, 463, "주변 지도", pale);
    r.Rect(1023, 477, 218, 218, Color(.095f, .13f, .145f));
    auto point = [&](Vec2 p)
    {
        return Vec2(origin.x + 109 + (p.x - p.y) * scale * .5f, origin.y + 117 + (p.x + p.y) * scale * .5f);
    };
    for (const Object& o : objects)
    {
        Vec2 p = point(o.pos);
        if (o.collected)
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
    for (const Zombie& z : zombies)
        if (z.hp > 0)
            r.Ellipse(point(z.pos), 2, 2, Color(.95f, .35f, .28f));
    Vec2 t = point(Target());
    r.Quad(t + Vec2(0, -4), t + Vec2(4, 0), t + Vec2(0, 4), t + Vec2(-4, 0), amber);
    r.Ellipse(point(player), 4, 4, cyan);
    // Camera footprint uses the same inverse projection as input, so it moves with the camera.
    Vec2 corners[4];
    Vec2 screenCorners[] = {{0, 0}, {1280, 0}, {1280, 800}, {0, 800}};
    for (int i = 0; i < 4; ++i)
        corners[i] = point(camera + Isometric::UnprojectGround(screenCorners[i] - Vec2(640, 425)));
    for (int i = 0; i < 4; ++i)
    {
        Vec2 a = corners[i], b = corners[(i + 1) % 4];
        a.x = (std::max)(1024.f, (std::min)(1240.f, a.x));
        a.y = (std::max)(478.f, (std::min)(694.f, a.y));
        b.x = (std::max)(1024.f, (std::min)(1240.f, b.x));
        b.y = (std::max)(478.f, (std::min)(694.f, b.y));
        r.Line(a, b, 1, Color(.6f, .75f, .8f, .5f));
    }
    r.Text(1025, 708, "청록: 나  주황: 목표  빨강: 적", Color(.7f, .76f, .74f));
}

void TutorialLevel::MouseMove(Vec2 p)
{
    mouse = p;
    mouseAim = true;
}

void TutorialLevel::DrawZombie(Renderer& r, const Zombie& z)
{
    Vec2 s = Screen(z.pos);
    if (s.x < -100 || s.x > 1380 || s.y < -100 || s.y > 900)
        return;
    r.Ellipse(s + Vec2(3, 2), 17, 7, Color(0, 0, 0, .3f));
    Vec2 direction = Isometric::Project(player - z.pos);
    int row = std::abs(direction.x) > std::abs(direction.y) ? (direction.x < 0 ? 1 : 3) : (direction.y < 0 ? 2 : 0);
    r.ZombieSprite(s, row, static_cast<int>(z.phase * 1.6f) % 4, z.hit > 0 ? Color(1.6f, 1.6f, 1.5f) : Color());
    if (z.hp < z.maxHp)
    {
        r.Rect(s.x - 15, s.y - 70, 30, 3, Color(.16f, .16f, .15f));
        r.Rect(s.x - 15, s.y - 70, 30 * z.hp / z.maxHp, 3, Color(.82f, .34f, .24f));
    }
}

void TutorialLevel::DrawShadows(Renderer& r)
{
    for (const Object& o : objects)
    {
        if (o.kind == Kind::Fire || o.collected)
            continue;
        Vec2 p = Screen(o.pos);
        if (p.x < -200 || p.x > 1480 || p.y < -150 || p.y > 1000)
            continue;
        // Ground-projected directional shadow plus a soft penumbra and contact darkening.
        float half = (o.w + o.d) * 17;
        Vec2 extension(o.h * .8f, o.h * .33f);
        for (int pass = 5; pass >= 0; --pass)
        {
            float spread = pass * 1.8f;
            r.Quad(p + Vec2(-half - spread, 0), p + Vec2(half + spread, 4),
                   p + extension + Vec2(half + spread, 8 + spread), p + extension + Vec2(-half - spread, 3 + spread),
                   Color(.012f, .018f, .026f, .033f));
        }
        r.Ellipse(p, (o.w + o.d) * 20, 7 + o.d * 9, Color(.015f, .018f, .022f, .20f));
        for (const Object& light : objects)
            if (light.kind == Kind::Fire)
            {
                Vec2 direction = p - Screen(light.pos);
                float distance = Length(direction);
                if (distance > 8 && distance < 190)
                {
                    Vec2 offset = direction * (o.h * .6f / distance);
                    r.Quad(p + Vec2(-half, 0), p + Vec2(half, 3), p + offset + Vec2(half + 5, 8),
                           p + offset + Vec2(-half - 5, 5), Color(.02f, .014f, .01f, (1 - distance / 190) * .14f));
                }
            }
    }
}
