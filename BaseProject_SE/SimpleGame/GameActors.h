#pragma once
#include "Actor.h"
#include "CharacterAwareness.h"
#include "NpcBehavior.h"
#include "VillageInteraction.h"
#include <functional>

class TileActor : public Actor
{
public:
    TileActor(Vec2 position, bool water, bool road = false);
    void Draw(Renderer& r, const ActorView& view) const override;

private:
    bool water;
    float variation;
    Color color;
};

class PropActor : public Actor
{
public:
    enum class Kind
    {
        Rubble,
        Pillar,
        Survivor,
        Medicine,
        Cell,
        Fire,
        Building,
        Workbench,
        Relay,
        Barrel,
        Lantern
    };
    PropActor(Kind kind, Vec2 p, float w, float d, float h, Color color, bool solid);
    void Draw(Renderer& r, const ActorView& view) const override;
    void DrawShadow(Renderer& r, const ActorView& view) const override;
    void EmitLights(std::vector<SceneLight>& lights, const ActorView& view) const override;
    Kind kind;
    float w, d, h;
    Color color;
    bool solid;
};

// 경로 지형은 공유하지만 목적지는 각 캐릭터가 기억을 바탕으로 결정한다.
struct CharacterNavigation
{
    int targetCell = -1;
    bool avoidsRefuges = false;
    std::vector<int> distances;
};

class NpcActor : public PropActor
{
public:
    NpcActor(Vec2 position, std::string displayName, NpcRole role, int village, std::vector<RoutineStop> routine,
             Color color);
    void Draw(Renderer& r, const ActorView& view) const override;
    CharacterAwareness awareness;
    CharacterNavigation navigation;
    NpcBehavior behavior;
    VillageInteraction interaction;
    std::string displayName;
    Vec2 facing{0, 1};
    static constexpr int MaxHealth = 60;
    float hp = MaxHealth;
    float hurt = 0, counterattack = 0;
    float stride = 0;
    float shotCooldown = 0, muzzleFlash = 0;
    int defeatedMonsters = 0;
    std::string lastExchange;
    bool moving = false;
};

class PlayerActor : public Actor
{
public:
    PlayerActor();
    void Draw(Renderer& r, const ActorView& view) const override;
    void EmitLights(std::vector<SceneLight>& lights, const ActorView& view) const override;
    CharacterAwareness awareness{{8, 2.2f, 90, true}};
    Vec2 facing{0, 1};
    float stride = 0, recoil = 0, hurt = 0;
    bool moving = false;
};

class ZombieActor : public Actor
{
public:
    ZombieActor(Vec2 position, float phase, float hp);
    void Draw(Renderer& r, const ActorView& view) const override;
    CharacterAwareness awareness{{7, 0, 12, false}};
    CharacterNavigation navigation;
    float phase = 0, cooldown = 0, hit = 0, hp = 30, maxHp = 30;
    Vec2 facing{0, 1};
    Vec2 home, wanderTarget;
    float wanderTime = 0;
    float lastPlayerHit = -1000;
    int wanderStep = 0;
    bool moving = false;
};

class BoltActor : public Actor
{
public:
    BoltActor(Vec2 position, Vec2 velocity, float life, float damage, ActorId owner = 0, float visualHeight = 42);
    void Draw(Renderer& r, const ActorView& view) const override;
    void EmitLights(std::vector<SceneLight>& lights, const ActorView& view) const override;
    Vec2 velocity;
    float life, damage;
    ActorId owner;
    float visualHeight;
};

class BurstActor : public Actor
{
public:
    BurstActor(Vec2 position, float seed);
    void Tick(float dt) override;
    void Draw(Renderer& r, const ActorView& view) const override;
    void EmitLights(std::vector<SceneLight>& lights, const ActorView& view) const override;
    float age = 0, seed;
};

class AmbientActor : public Actor
{
public:
    enum class Kind
    {
        Ash,
        Fog,
        EdgeShade
    };
    AmbientActor(Kind kind, int index);
    void Tick(float dt) override;
    void Draw(Renderer& r, const ActorView& view) const override;

private:
    Kind kind;
    int index;
    float age = 0;
};

// HUD처럼 여러 그리기 명령으로 구성된 화면 요소도 하나의 액터 수명에 속한다.
class CallbackActor : public Actor
{
public:
    using DrawFunction = std::function<void(Renderer&, const ActorView&)>;
    CallbackActor(std::string name, ActorSpace space, ScenePass pass, ClipRect bounds, DrawFunction draw);
    void Draw(Renderer& r, const ActorView& view) const override;

private:
    DrawFunction draw;
};
