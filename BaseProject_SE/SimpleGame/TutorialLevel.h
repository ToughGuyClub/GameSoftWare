#pragma once
#include "Renderer.h"
#include <array>
#include <initializer_list>

class TutorialLevel
{
public:
    TutorialLevel();
    void Update(float dt);
    void Draw(Renderer& r);
    void KeyDown(unsigned char key);
    void KeyUp(unsigned char key);
    void MouseMove(Vec2 point);
    void MouseButton(bool down);
    void ClearInput();
private:
    enum class Quest{Meet,Medicine,Cell,Relay,Report,Complete};
    enum class Kind{Rubble,Pillar,Survivor,Medicine,Cell,Relay,Fire};
    struct Object{Kind kind;Vec2 pos;float w,d,h;Color color;bool solid;uint32_t id;};
    struct Zombie{Vec2 pos;float phase=0;float cooldown=0;float hit=0;int hp=2;};
    struct Bolt{Vec2 pos;Vec2 velocity;float life;};
    struct Burst{Vec2 pos;float age;float seed;};
    std::vector<Object> objects;
    std::vector<Zombie> zombies;
    std::vector<Bolt> bolts;
    std::vector<Burst> bursts;
    std::array<bool,256> keys{};
    Vec2 player{1.5f,3.5f},camera{1.5f,3.5f},facing{0,1},mouse{640,300};
    Quest quest=Quest::Meet;
    float elapsed=0,worldTime=0,stride=0,shotCooldown=0,hurtTime=0,health=100;
    int kills=0;
    bool moving=false,paused=false,help=false,showMap=true,trigger=false,mouseAim=false;
    bool hasMedicine=false,hasCell=false,relayOnline=false;
    std::vector<std::string> dialogue;
    std::string speaker;
    int dialogueLine=0,selected=-1;
    static constexpr float MapLimit=26.0f;
    void BuildWorld();
    bool CanStand(Vec2 p,float radius=.22f) const;
    void Interact();
    void Say(const std::string& who,std::initializer_list<std::string> lines);
    void UpdateCombat(float dt);
    void Shoot();
    Vec2 Target() const;
    std::string Objective() const;
    Vec2 Screen(Vec2 world,float z=0) const;
    void Prism(Renderer& r,Vec2 p,float w,float d,float h,Color c,int material=1);
    void DrawObject(Renderer& r,const Object& o);
    void DrawPerson(Renderer& r,Vec2 p,bool marine,float phase,Color c);
    void DrawZombie(Renderer& r,const Zombie& zombie);
    void DrawShadows(Renderer& r);
    void DrawHud(Renderer& r);
    void DrawMinimap(Renderer& r);
};
