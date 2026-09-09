#pragma once
#include "TutorialRenderer.h"
#include <array>
#include <initializer_list>

class TutorialLevel
{
public:
    TutorialLevel();
    void Update(float dt);
    void Draw(TutorialRenderer& r);
    void KeyDown(unsigned char key);
    void KeyUp(unsigned char key);
    void ClearInput();
private:
    enum class Quest { Meet, Medicine, Cell, Relay, Report, Complete };
    enum class Kind { Rubble, Pillar, Survivor, Medicine, Cell, Relay, Fire };
    struct Object
    {
        Kind kind;
        Vec2 pos;
        float w, d, h;
        Color color;
        bool solid;
        uint32_t id;
    };
    std::vector<Object> objects;
    std::array<bool, 256> keys{};
    Vec2 player{ 1.5f, 3.5f }, camera{ 1.5f, 3.5f }, facing{ 0, 1 };
    Quest quest = Quest::Meet;
    float elapsed = 0, worldTime = 0, stride = 0;
    bool moving = false, paused = false, help = false;
    bool hasMedicine = false, hasCell = false, relayOnline = false;
    std::vector<std::string> dialogue;
    std::string speaker;
    int dialogueLine = 0;
    int selected = -1;
    void BuildWorld();
    bool CanStand(Vec2 p) const;
    void Interact();
    void Say(const std::string& who, std::initializer_list<std::string> lines);
    Vec2 Target() const;
    std::string Objective() const;
    Vec2 Screen(Vec2 world, float z = 0) const;
    void Prism(TutorialRenderer& r, Vec2 p, float w, float d, float h, Color c);
    void DrawObject(TutorialRenderer& r, const Object& o);
    void DrawPerson(TutorialRenderer& r, Vec2 p, bool marine, float phase, Color c);
    void DrawHud(TutorialRenderer& r);
};
