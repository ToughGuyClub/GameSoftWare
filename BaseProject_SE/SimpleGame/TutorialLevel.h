#pragma once
#include "Renderer.h"
#include "PlayerProgress.h"
#include "WorldLayout.h"
#include <array>
#include <initializer_list>

class TutorialLevel
{
public:
    explicit TutorialLevel(bool freshMap = false);
    void Prepare(Renderer& r);
    void Update(float dt);
    void Draw(Renderer& r);
    void KeyDown(unsigned char key);
    void KeyUp(unsigned char key);
    void MouseMove(Vec2 point);
    void MouseButton(bool down);
    void ClearInput();

private:
    enum class Kind
    {
        Rubble,
        Pillar,
        Survivor,
        Medicine,
        Cell,
        Fire
    };
    struct Object
    {
        Kind kind;
        Vec2 pos;
        float w, d, h;
        Color color;
        bool solid;
        uint32_t id;
        bool collected = false;
    };
    struct Zombie
    {
        Vec2 pos;
        float phase = 0, cooldown = 0, hit = 0;
        float hp = 30, maxHp = 30;
    };
    struct Bolt
    {
        Vec2 pos, velocity;
        float life, damage;
    };
    struct Burst
    {
        Vec2 pos;
        float age, seed;
    };
    WorldLayout layout;
    PlayerProgress growth;
    std::vector<Object> objects;
    std::vector<Zombie> zombies;
    std::vector<Bolt> bolts;
    std::vector<Burst> bursts;
    std::vector<Vec2> spawnPoints;
    std::vector<int> distances;
    std::array<bool, 256> keys{};
    Vec2 player{0, 0}, camera{0, 0}, facing{0, 1}, mouse{640, 300};
    float elapsed = 0, worldTime = 0, stride = 0, shotCooldown = 0, hurtTime = 0, health = 100;
    float travelled = 0, respawnTime = 0, navigationTime = 0, noticeTime = 0;
    int kills = 0, pickups = 0, wave = 1, nextSpawn = 0;
    bool moving = false, paused = false, help = false, showMap = true, trigger = false, mouseAim = false;
    bool statsOpen = false, trainingComplete = false, modelsPrepared = false, modelCacheSaved = true;
    bool confirmNewMap = false;
    std::string notice;
    std::vector<std::string> dialogue;
    std::string speaker;
    int dialogueLine = 0, selected = -1;
    static constexpr float MapLimit = 25.5f;
    void BuildWorld();
    void SpawnWave();
    void SelectInteraction();
    void AddExperience(int amount);
    void Allocate(PlayerProgress::Stat stat);
    void CheckTraining();
    bool CanStand(Vec2 p, float radius = .22f) const;
    void Interact();
    void Say(const std::string& who, std::initializer_list<std::string> lines);
    void UpdateCombat(float dt);
    void Shoot();
    Vec2 Target() const;
    std::string Objective() const;
    Vec2 Screen(Vec2 world, float z = 0) const;
    void Prism(Renderer& r, Vec2 p, float w, float d, float h, Color c, int material = 1);
    void DrawObject(Renderer& r, const Object& o);
    void DrawPerson(Renderer& r, Vec2 p, bool marine, float phase, Color c);
    void DrawZombie(Renderer& r, const Zombie& zombie);
    void DrawShadows(Renderer& r);
    void DrawHud(Renderer& r);
    void DrawStats(Renderer& r);
    void DrawMinimap(Renderer& r);
};
