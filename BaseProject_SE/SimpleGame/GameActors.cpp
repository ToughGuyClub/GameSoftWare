#include "stdafx.h"
#include "GameActors.h"
#include "Renderer.h"
#include <utility>

namespace
{
    const Color Pale(.86f, .86f, .79f), Amber(.95f, .61f, .26f), Cyan(.36f, .80f, .79f);
    float Noise(int x, int y)
    {
        uint32_t h = static_cast<uint32_t>(x) * 374761393u + static_cast<uint32_t>(y) * 668265263u;
        h = (h ^ (h >> 13)) * 1274126177u;
        return (h & 65535u) / 65535.f;
    }
}

TileActor::TileActor(Vec2 p, bool water, bool road)
    : Actor("Ground tile"), water(water), variation(Noise(static_cast<int>(p.x), static_cast<int>(p.y)))
{
    SetPosition(p);
    SetLayer(10);
    SetBounds({-41, -21, 41, 21});
    bool path = road;
    color = path ? Color(.24f + variation * .035f, .25f + variation * .035f, .23f + variation * .035f)
                 : Color(.17f + variation * .05f, .20f + variation * .04f, .20f + variation * .04f);
}
void TileActor::Draw(Renderer& r, const ActorView& view) const
{
    Vec2 s = view.origin, p = Position();
    if (water)
    {
        r.MaterialQuad(s + Vec2(0, -20), s + Vec2(40, 0), s + Vec2(0, 20), s + Vec2(-40, 0), color, 6, 1, 1,
                       p.x - .5f, p.y - .5f);
    }
    else
    {
        r.DrawModel(color.r > .22f ? "road" : "floor", s, Isometric::Project({0, -1}),
                    Color(.78f + variation * .10f, .83f + variation * .08f, .79f + variation * .08f));
    }
    if (variation > .65f)
    {
        r.Line(s + Vec2(-8, -3), s + Vec2(12, 4), 1, color.Shade(.62f));
    }
    if (variation < .15f)
    {
        r.Ellipse(s + Vec2(7, 2), 7, 2, Color(.10f, .12f, .12f, .4f));
    }
}

PropActor::PropActor(Kind kind, Vec2 p, float w, float d, float h, Color color, bool solid)
    : Actor("World prop"), kind(kind), w(w), d(d), h(h), color(color), solid(solid)
{
    SetPosition(p);
    float reach = (w + d) * 40 + h + 24;
    SetBounds({-reach, -h - 30, reach, reach});
    if (kind == Kind::Fire)
    {
        SetBounds({-235, -247, 235, 235});
    }
    if (kind == Kind::Survivor)
    {
        SetBounds({-45, -65, 85, 55});
    }
    if (kind == Kind::Building)
    {
        SetBounds({-180, -h - 80, 240, 140});
    }
}
void PropActor::Draw(Renderer& r, const ActorView& view) const
{
    Vec2 s = view.origin;
    if (kind == Kind::Survivor)
    {
        r.Ellipse(s + Vec2(4, 2), 12, 7, Color(0, 0, 0, .30f));
        r.DrawModel("survivor", s, Isometric::Project({0, -1}), Color(1, 1, 1));
        return;
    }
    const char* model = nullptr;
    switch (kind)
    {
    case Kind::Rubble:
        model = Id() % 3 == 0 ? "rubble_a" : Id() % 3 == 1 ? "rubble_b" : "rubble_c";
        break;
    case Kind::Pillar:
        model = Id() % 3 == 0 ? "pillar" : "wall_fragment";
        break;
    case Kind::Medicine:
        model = "medicine";
        break;
    case Kind::Cell:
        model = "cell";
        break;
    case Kind::Fire:
        model = "fire_stove";
        break;
    case Kind::Building:
        model = Id() % 4 == 0 ? "building_ruined" : "building";
        break;
    case Kind::Workbench:
        model = "workbench";
        break;
    case Kind::Relay:
        model = "relay";
        break;
    case Kind::Barrel:
        model = "barrel";
        break;
    case Kind::Lantern:
        model = "lantern";
        break;
    case Kind::Survivor:
        break;
    }
    if (model)
    {
        r.DrawModel(model, s, Isometric::Project({0, -1}), Color(1, 1, 1));
    }
    if (kind == Kind::Building)
    {
        return;
    }
    if (kind == Kind::Fire)
    {
        r.Flame(s + Vec2(0, -8), 66, 118, static_cast<float>(Id() % 13));
    }
    if (kind == Kind::Medicine)
    {
        r.Rect(s.x - 7, s.y - 17, 14, 4, Pale);
        r.Rect(s.x - 2, s.y - 22, 4, 14, Pale);
    }
    if (kind == Kind::Cell)
    {
        r.Rect(s.x - 8, s.y - 13, 16, 6, Cyan);
        r.Glow(s + Vec2(0, -12), 12, Color(.1f, .6f, 1, .5f), 2);
    }
}
void PropActor::DrawShadow(Renderer& r, const ActorView& view) const
{
    if (kind == Kind::Fire)
    {
        return;
    }
    Vec2 p = view.origin;
    float half = (w + d) * 17;
    Vec2 extension(h * .8f, h * .33f);
    for (int pass = 5; pass >= 0; --pass)
    {
        float spread = pass * 1.8f;
        r.Quad(p + Vec2(-half - spread, 0), p + Vec2(half + spread, 4), p + extension + Vec2(half + spread, 8 + spread),
               p + extension + Vec2(-half - spread, 3 + spread), Color(.012f, .018f, .026f, .033f));
    }
    r.Ellipse(p, (w + d) * 20, 7 + d * 9, Color(.015f, .018f, .022f, .20f));
    for (const SceneLight& light : view.lights)
    {
        if (!light.castsShadow)
        {
            continue;
        }
        Vec2 direction = p - light.position - Vec2(0, 12);
        float distance = Length(direction);
        if (distance > 8 && distance < 190)
        {
            Vec2 offset = direction * (h * .6f / distance);
            r.Quad(p + Vec2(-half, 0), p + Vec2(half, 3), p + offset + Vec2(half + 5, 8),
                   p + offset + Vec2(-half - 5, 5), Color(.02f, .014f, .01f, (1 - distance / 190) * .14f));
        }
    }
}
void PropActor::EmitLights(std::vector<SceneLight>& lights, const ActorView& view) const
{
    if (kind == Kind::Fire)
    {
        lights.push_back(
            {view.origin + Vec2(0, -12), Color(1, .47f, .16f), 230, 2.3f + std::sin(view.time * 9) * .15f, true});
    }
}

NpcActor::NpcActor(Vec2 position, std::string displayName, NpcRole role, int village, std::vector<RoutineStop> routine,
                   Color color)
    : PropActor(Kind::Survivor, position, .4f, .4f, 34, color, false), awareness({role == NpcRole::Guard     ? 8.f
                                                                                  : role == NpcRole::Courier ? 7.f
                                                                                                             : 6.f,
                                                                                  2.2f, 90, true}),
      behavior(role, village, std::move(routine)), interaction(role, village), displayName(std::move(displayName))
{
    SetBounds({-72, -125, 150, 55});
}

void NpcActor::Draw(Renderer& r, const ActorView& view) const
{
    ActorView body = view;
    r.Ellipse(body.origin + Vec2(4, 2), 12, 7, Color(0, 0, 0, .30f));
    const char* appearance = behavior.Role() == NpcRole::Guard ? "guard" :
                             behavior.Role() == NpcRole::Administrator ? "administrator" : "survivor";
    const char* clip = counterattack > 0 ? "attack" : hurt > .55f ? "hit" : muzzleFlash > 0 ? "attack" : moving ? "walk" : "idle";
    float phase = counterattack > 0 ? 1 - counterattack / .25f : hurt > .55f ? (.75f - hurt) / .2f : muzzleFlash > 0 ? 1 - muzzleFlash / .12f :
                  moving ? stride / 6.2831853f : view.time / 2.f + Id() * .11f;
    phase = (counterattack > 0 || hurt > .55f || muzzleFlash > 0) ? (std::min)(.999f, (std::max)(0.f, phase)) : phase - std::floor(phase);
    r.DrawAnimatedModel(appearance, clip, phase, body.origin, facing, Color(1, 1, 1));
    Vec2 p = body.origin;
    if (hp < MaxHealth)
    {
        r.Rect(p.x - 15, p.y - 58, 30, 3, Color(.16f, .16f, .15f));
        r.Rect(p.x - 15, p.y - 58, 30 * hp / MaxHealth, 3, Color(.35f, .8f, .4f));
    }
    if (behavior.Role() == NpcRole::Administrator)
    {
        r.Quad(p + Vec2(0, -56), p + Vec2(6, -50), p + Vec2(0, -44), p + Vec2(-6, -50), Amber);
    }
    else if (behavior.Role() == NpcRole::Guard)
    {
        Vec2 aim = Length(facing) > .01f ? facing * (1.f / Length(facing)) : Vec2(1, 0);
        r.Line(p + Vec2(0, -23), p + Vec2(0, -23) + aim * 23, 4, Color(.15f, .18f, .2f));
        if (muzzleFlash > 0)
        {
            r.Glow(p + Vec2(0, -23) + aim * 23, 16, Color(.2f, .9f, 1, muzzleFlash * 8), 3);
        }
    }
    else if (behavior.Role() == NpcRole::Medic)
    {
        r.Rect(p.x - 5, p.y - 26, 10, 3, Pale);
        r.Rect(p.x - 2, p.y - 30, 3, 11, Pale);
    }
    else if (behavior.Role() == NpcRole::Engineer)
    {
        float swing = behavior.Activity() == NpcActivity::Repairing ? std::sin(view.time * 7) * 5 : 0;
        r.Line(p + Vec2(7, -20), p + Vec2(17, -30 + swing), 3, Amber);
    }
    else
    {
        r.Rect(p.x + 7, p.y - 27, 8, 13, Color(.18f, .26f, .27f));
        r.Line(p + Vec2(13, -26), p + Vec2(15, -46), 1, Cyan);
        if (interaction.Cargo() > 0)
        {
            r.Rect(p.x - 14, p.y - 23, 10, 12, Amber);
        }
    }
    auto activity = behavior.Activity();
    Color status = activity == NpcActivity::Retreating                                       ? Color(1, .4f, .25f)
                   : activity == NpcActivity::Defending || activity == NpcActivity::Cautious ? Amber
                                                                                             : Cyan;
    r.Text(view.origin.x - 35, view.origin.y - 87, displayName + " · " + behavior.RoleName(), Pale);
    std::string label = behavior.ActivityName();
    if (behavior.Role() == NpcRole::Guard)
    {
        label += " · 탄 " + std::to_string(interaction.Ammo());
    }
    r.Text(view.origin.x - 26, view.origin.y - 66, label, status);
}

PlayerActor::PlayerActor() : Actor("Player")
{
    SetBounds({-175, -225, 175, 130});
}
void PlayerActor::Draw(Renderer& r, const ActorView& view) const
{
    r.Ellipse(view.origin + Vec2(4, 2), 20, 7, Color(0, 0, 0, .30f));
    Vec2 feet = view.origin;
    const char* clip = hurt > .5f ? "hit" : recoil > 0 ? "attack" : moving ? "run" : "idle";
    float phase = hurt > .5f ? 1 - (hurt - .5f) / .25f : recoil > 0 ? 1 - recoil / .23f :
                  moving ? stride / 6.2831853f : view.time / 2.f;
    phase = (std::max)(0.f, phase);
    phase = hurt > .5f || recoil > 0 ? (std::min)(.999f, phase) : phase - std::floor(phase);
    r.DrawAnimatedModel("warden", clip, phase, feet, facing,
                        hurt > .5f ? Color(1, .55f, .55f) : Color(1, 1, 1));
}
void PlayerActor::EmitLights(std::vector<SceneLight>& lights, const ActorView& view) const
{
    lights.push_back({view.origin + Vec2(0, -48), Color(.28f, .67f, 1), 170, .55f, false});
}
ZombieActor::ZombieActor(Vec2 p, float phase, float hp)
    : Actor("Zombie"), phase(phase), hp(hp), maxHp(hp), home(p), wanderTarget(p)
{
    SetPosition(p);
    SetBounds({-90, -100, 90, 35});
}
void ZombieActor::Draw(Renderer& r, const ActorView& view) const
{
    Vec2 s = view.origin;
    r.Ellipse(s + Vec2(3, 2), 17, 7, Color(0, 0, 0, .3f));
    const char* clip = hit > 0 ? "hit" : cooldown > .75f ? "attack" : moving ? "run" : "idle";
    float clipPhase = hit > 0 ? 1 - hit / .2f : cooldown > .75f ? (1 - cooldown) / .25f :
                      moving ? phase / 6.2831853f : view.time / 2.f + Id() * .13f;
    clipPhase = (std::max)(0.f, clipPhase);
    clipPhase = hit > 0 || cooldown > .75f ? (std::min)(.999f, clipPhase) : clipPhase - std::floor(clipPhase);
    r.DrawAnimatedModel(Id() % 5 == 0 ? "spitter" : "infected", clip, clipPhase,
                        s, facing, hit > 0 ? Color(1, .85f, .7f) : Color(1, 1, 1));
    if (hp < maxHp)
    {
        r.Rect(s.x - 15, s.y - 70, 30, 3, Color(.16f, .16f, .15f));
        r.Rect(s.x - 15, s.y - 70, 30 * hp / maxHp, 3, Color(.82f, .34f, .24f));
    }
}
BoltActor::BoltActor(Vec2 p, Vec2 velocity, float life, float damage, ActorId owner, float visualHeight)
    : Actor("Plasma bolt"), velocity(velocity), life(life), damage(damage), owner(owner), visualHeight(visualHeight)
{
    SetPosition(p);
    SetLayer(50);
    SetBounds({-112, -154, 112, 72});
}
void BoltActor::Draw(Renderer& r, const ActorView& view) const
{
    Vec2 p = view.origin + Vec2(0, -visualHeight), trail = Isometric::Project(velocity) * .025f;
    r.Glow(p, 22, Color(.1f, .6f, 1, .75f), 3);
    r.Line(p - trail, p, 5, Color(.3f, 1.5f, 2.4f));
    r.Ellipse(p, 4, 3, Color(1.8f, 2.7f, 3));
}
void BoltActor::EmitLights(std::vector<SceneLight>& lights, const ActorView& view) const
{
    lights.push_back({view.origin + Vec2(0, -visualHeight), Color(.18f, .7f, 1), 110, 2, false});
}
BurstActor::BurstActor(Vec2 p, float seed) : Actor("Plasma burst"), seed(seed)
{
    SetPosition(p);
    SetLayer(50);
    SetBounds({-172, -212, 172, 132});
    SetTickEnabled(true);
}
void BurstActor::Tick(float dt)
{
    age += dt;
    if (age > .65f)
    {
        Destroy();
    }
}
void BurstActor::Draw(Renderer& r, const ActorView& view) const
{
    float life = (std::max)(0.f, 1 - age / .65f);
    Vec2 p = view.origin + Vec2(0, -40);
    r.Glow(p, 24 + age * 120, Color(.2f, .75f, 1, life * .7f), 3);
    for (int i = 0; i < 14; ++i)
    {
        float a = i * 6.2831853f / 14 + seed;
        Vec2 offset(std::cos(a), std::sin(a) * .65f);
        r.Line(p + offset * (age * 125), p + offset * (age * 125 + 9 * life), 2 * life, Color(.3f, 1.4f, 2, life));
    }
    r.Ellipse(p, 8 * life, 6 * life, Color(1.5f, 2.5f, 3, life));
}
void BurstActor::EmitLights(std::vector<SceneLight>& lights, const ActorView& view) const
{
    lights.push_back({view.origin + Vec2(0, -40), Color(.2f, .8f, 1), 170, (std::max)(0.f, 1 - age / .65f) * 4, false});
}

AmbientActor::AmbientActor(Kind kind, int index) : Actor("Atmosphere", ActorSpace::Screen), kind(kind), index(index)
{
    SetLayer(60);
    SetBounds(kind == Kind::Ash ? ClipRect{-1, -2, 3, 1}
                                : (kind == Kind::Fog ? ClipRect{-220, -23, 220, 23} : ClipRect{0, 0, 1280, 800}));
    SetTickEnabled(kind != Kind::EdgeShade);
    Tick(0);
}
void AmbientActor::Tick(float dt)
{
    age += dt;
    if (kind == Kind::Ash)
    {
        SetLocalPosition({std::fmod(index * 97.1f + age * (5 + index % 4), 1320.f) - 20,
                          std::fmod(index * 43.7f + age * (2 + index % 3), 840.f) - 20});
    }
    if (kind == Kind::Fog)
    {
        SetLocalPosition({std::fmod(index * 211.f + age * 7, 1600.f) - 160, 570.f + index % 3 * 30});
    }
}
void AmbientActor::Draw(Renderer& r, const ActorView& view) const
{
    Vec2 s = view.origin;
    if (kind == Kind::Ash)
    {
        r.Line(s, s + Vec2(2, -1), 1, Color(.70f, .71f, .65f, .20f));
    }
    if (kind == Kind::Fog)
    {
        r.Ellipse(s, 220, 23, Color(.48f, .52f, .49f, .012f));
    }
    if (kind == Kind::EdgeShade)
    {
        r.Rect(s.x, s.y + index * 5.f, 1280, 5, Color(0, 0, 0, .23f * (1 - index / 12.f)));
        r.Rect(s.x, s.y + 795 - index * 5.f, 1280, 5, Color(0, 0, 0, .26f * (1 - index / 12.f)));
    }
}
CallbackActor::CallbackActor(std::string name, ActorSpace space, ScenePass pass, ClipRect bounds, DrawFunction draw)
    : Actor(std::move(name), space, pass), draw(std::move(draw))
{
    SetBounds(bounds);
}
void CallbackActor::Draw(Renderer& r, const ActorView& view) const
{
    draw(r, view);
}
