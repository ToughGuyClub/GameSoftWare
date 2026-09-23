#pragma once
#include "Actor.h"
#include <functional>

class TileActor : public Actor
{
public:
    TileActor(Vec2 position, bool water);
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
        Fire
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

class PlayerActor : public Actor
{
public:
    PlayerActor();
    void Draw(Renderer& r, const ActorView& view) const override;
    void EmitLights(std::vector<SceneLight>& lights, const ActorView& view) const override;
    Vec2 facing{0, 1};
    float stride = 0, recoil = 0, hurt = 0;
    bool moving = false;
};

class ZombieActor : public Actor
{
public:
    ZombieActor(Vec2 position, float phase, float hp);
    void Draw(Renderer& r, const ActorView& view) const override;
    float phase = 0, cooldown = 0, hit = 0, hp = 30, maxHp = 30;
    Vec2 facing{0, 1};
};

class BoltActor : public Actor
{
public:
    BoltActor(Vec2 position, Vec2 velocity, float life, float damage);
    void Draw(Renderer& r, const ActorView& view) const override;
    void EmitLights(std::vector<SceneLight>& lights, const ActorView& view) const override;
    Vec2 velocity;
    float life, damage;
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
