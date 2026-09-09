#include "stdafx.h"
#include "TutorialLevel.h"
#include <algorithm>
#include <cctype>
#include <cstdio>

namespace
{
    const Color ink(0.035f,0.05f,0.065f), pale(0.86f,0.86f,0.79f);
    const Color amber(0.95f,0.61f,0.26f), cyan(0.36f,0.80f,0.79f);
    const Vec2 medic(-1.5f,0.5f), medicine(-7,-4), cell(6,-7), relay(8,3);
    float Noise(int x, int y)
    {
        uint32_t h = static_cast<uint32_t>(x) * 374761393u + static_cast<uint32_t>(y) * 668265263u;
        h = (h ^ (h >> 13)) * 1274126177u;
        return (h & 65535u) / 65535.0f;
    }
}

TutorialLevel::TutorialLevel() { BuildWorld(); }

void TutorialLevel::BuildWorld()
{
    objects.clear();
    auto add = [&](Kind k, Vec2 p, float w, float d, float h, Color c, bool solid)
    {
        objects.push_back({ k,p,w,d,h,c,solid,static_cast<uint32_t>(objects.size()+1) });
    };
    // Ruined footprints surround an open courtyard. Short wall segments sort independently.
    for (Vec2 anchor : { Vec2(-9,-7),Vec2(-4,-10),Vec2(3,-10),Vec2(8,-6),
                         Vec2(-10,1),Vec2(-7,7),Vec2(1,9),Vec2(9,8) })
    {
        for (int i=0;i<4;++i)
        {
            float n = Noise(static_cast<int>(anchor.x)+i,static_cast<int>(anchor.y));
            add(Kind::Pillar,anchor+Vec2(i*0.8f,0),0.68f,0.42f,42+n*64,
                Color(0.27f+n*.06f,0.29f+n*.04f,0.29f+n*.04f),true);
        }
        for (int i=1;i<4;++i)
            add(Kind::Pillar,anchor+Vec2(0,i*.8f),.42f,.68f,30+Noise(i,static_cast<int>(anchor.x))*64,
                Color(.26f,.28f,.28f),true);
        for (int i=0;i<5;++i)
            add(Kind::Rubble,anchor+Vec2(.6f+Noise(i,7)*2, .7f+Noise(i,17)*1.6f),
                .35f,.35f,8+Noise(i,27)*12,Color(.30f,.29f,.26f),true);
    }
    add(Kind::Survivor,medic,.4f,.4f,34,Color(.47f,.48f,.37f),true);
    add(Kind::Survivor,{-3,2},.4f,.4f,30,Color(.50f,.35f,.27f),true);
    add(Kind::Survivor,{-1,2.8f},.4f,.4f,30,Color(.35f,.42f,.45f),true);
    add(Kind::Fire,{-2,1.7f},.45f,.45f,12,amber,true);
    add(Kind::Medicine,medicine,.65f,.5f,19,Color(.45f,.48f,.36f),true);
    add(Kind::Cell,cell,.6f,.5f,22,Color(.28f,.43f,.46f),true);
    add(Kind::Relay,relay,.8f,.6f,43,Color(.26f,.36f,.38f),true);
}

Vec2 TutorialLevel::Screen(Vec2 p, float z) const
{
    return Isometric::Project(p-camera,z)+Vec2(640,425);
}

bool TutorialLevel::CanStand(Vec2 p) const
{
    const float radius=.22f;
    if (p.x < -11.5f || p.x > 11.5f || p.y < -11.5f || p.y > 11.5f) return false;
    for (const Object& o:objects)
    {
        if (!o.solid || (o.kind==Kind::Medicine && hasMedicine) || (o.kind==Kind::Cell && hasCell)) continue;
        float dx=(std::max)(std::abs(p.x-o.pos.x)-o.w*.5f,0.0f);
        float dy=(std::max)(std::abs(p.y-o.pos.y)-o.d*.5f,0.0f);
        if (dx*dx+dy*dy < radius*radius) return false;
    }
    return true;
}

void TutorialLevel::ClearInput() { keys.fill(false); moving=false; }

void TutorialLevel::KeyDown(unsigned char key)
{
    const unsigned char k=static_cast<unsigned char>(std::tolower(key));
    if (keys[k]) return;
    keys[k]=true;
    if (k==27) { paused=!paused; ClearInput(); return; }
    if (paused) return;
    if (k=='h') { help=!help; return; }
    if (quest==Quest::Complete && dialogue.empty())
    {
        if (k=='r') *this=TutorialLevel();
        return;
    }
    if (k=='e' || k==13)
    {
        if (!dialogue.empty())
        {
            if (++dialogueLine >= static_cast<int>(dialogue.size())) dialogue.clear();
        }
        else if (k=='e') Interact();
    }
}

void TutorialLevel::KeyUp(unsigned char key)
{
    keys[static_cast<unsigned char>(std::tolower(key))]=false;
}

void TutorialLevel::Update(float dt)
{
    if (paused) return;
    worldTime+=dt;
    if (quest!=Quest::Complete) elapsed+=dt;
    moving=false;
    if (dialogue.empty() && quest!=Quest::Complete)
    {
        Vec2 direction(static_cast<float>(keys['d'])-keys['a'],static_cast<float>(keys['s'])-keys['w']);
        if (Length(direction)>.01f)
        {
            direction=direction*(1.0f/Length(direction));
            facing=direction;
            // Uniform screen-space speed; project the desired screen displacement back to the ground.
            Vec2 delta=Isometric::UnprojectGround(direction*(112.0f*dt));
            Vec2 before=player;
            Vec2 next=player+Vec2(delta.x,0);
            if (CanStand(next)) player=next;
            next=player+Vec2(0,delta.y);
            if (CanStand(next)) player=next;
            moving=Length(player-before)>.0001f;
            if (moving) stride+=dt*10;
        }
    }
    camera=camera+(player-camera)*(1-std::exp(-6.0f*dt));
    selected=-1;
    float best=1.55f;
    for (int i=0;i<static_cast<int>(objects.size());++i)
    {
        const Object& o=objects[i];
        if (o.kind==Kind::Rubble || o.kind==Kind::Pillar || o.kind==Kind::Fire) continue;
        if ((o.kind==Kind::Medicine && hasMedicine) || (o.kind==Kind::Cell && hasCell)) continue;
        float distance=Length(o.pos-player);
        if (distance<best) { best=distance; selected=i; }
    }
}

void TutorialLevel::Say(const std::string& who,std::initializer_list<std::string> lines)
{
    speaker=who; dialogue=lines; dialogueLine=0; ClearInput();
}

void TutorialLevel::Interact()
{
    if (selected<0) return;
    const Object& o=objects[selected];
    if (o.kind==Kind::Survivor)
    {
        if (Length(o.pos-medic)>.1f)
        {
            Say("SURVIVOR",{"We followed the fire here. The rest of the village is gone.",
                "Mara is beside the courtyard. She is keeping us alive."}); return;
        }
        switch (quest)
        {
        case Quest::Meet:
            quest=Quest::Medicine;
            Say("MARA / FIELD MEDIC",{"An Astartes... We thought no one heard our signal.",
                "The wounded cannot move. Recover the medical crate in the western ruins.",
                "Follow the amber marker. Walk close, then press E to collect it."}); break;
        case Quest::Medicine:
            Say("MARA / FIELD MEDIC",{"The medical crate is still in the western ruins. Please bring it back."}); break;
        case Quest::Cell:
            Say("MARA / FIELD MEDIC",{"Keep the supplies safe. Bring them back once the signal is restored.",
                "Find the power cell at the old workshop. Our relay needs power."}); break;
        case Quest::Relay:
            Say("MARA / FIELD MEDIC",{"Fit that cell into the eastern relay. Let them know we are still here."}); break;
        case Quest::Report:
            quest=Quest::Complete;
            Say("MARA / FIELD MEDIC",{"Supplies received. A rescue convoy answered. You gave us another dawn.",
                "The road beyond the ruins is yours, brother. We will remember."}); break;
        default: break;
        }
    }
    else if (o.kind==Kind::Medicine)
    {
        if (quest!=Quest::Medicine) { Say("SEALED MEDICAL CRATE",{"Speak to the survivors before taking their supplies."}); return; }
        hasMedicine=true; quest=Quest::Cell;
        Say("SUPPLIES SECURED",{"Medical supplies recovered. Keep them for your return to camp.",
            "Next: recover the power cell at the old workshop to restore communications."});
    }
    else if (o.kind==Kind::Cell)
    {
        if (quest!=Quest::Cell) { Say("WORKSHOP CELL",{"A working power cell. First, help Mara recover the medical supplies."}); return; }
        hasCell=true; quest=Quest::Relay;
        Say("POWER CELL SECURED",{"One charge remains. Enough to send a distress signal.",
            "Reach the eastern relay and press E to install the cell."});
    }
    else if (o.kind==Kind::Relay)
    {
        if (quest==Quest::Relay)
        {
            relayOnline=true; quest=Quest::Report;
            Say("RELAY / SIGNAL RESTORED",{"... Refuge Seven, your signal is received. Rescue convoy inbound.",
                "Return to Mara in the courtyard. Tell the survivors help is coming."});
        }
        else Say("RELAY",{relayOnline ? "Signal stable. Return to Mara." : "No power. A replacement cell is required."});
    }
}

Vec2 TutorialLevel::Target() const
{
    if (quest==Quest::Medicine) return medicine;
    if (quest==Quest::Cell) return cell;
    if (quest==Quest::Relay) return relay;
    return medic;
}

std::string TutorialLevel::Objective() const
{
    switch (quest)
    {
    case Quest::Meet:return "Find Mara beside the courtyard fire";
    case Quest::Medicine:return "Recover the medical crate / western ruins";
    case Quest::Cell:return "Recover a power cell / old workshop";
    case Quest::Relay:return "Restore the distress relay / east quarter";
    case Quest::Report:return "Return to Mara / deliver the good news";
    default:return "Refuge Seven has been heard";
    }
}

void TutorialLevel::Prism(TutorialRenderer& r,Vec2 p,float w,float d,float h,Color c)
{
    Vec2 a=Screen(p+Vec2(-w/2,-d/2)),b=Screen(p+Vec2(w/2,-d/2));
    Vec2 cc=Screen(p+Vec2(w/2,d/2)),dd=Screen(p+Vec2(-w/2,d/2));
    Vec2 lift(0,-h);
    r.Quad(dd,cc,cc+lift,dd+lift,c.Shade(.61f));
    r.Quad(cc,b,b+lift,cc+lift,c.Shade(.79f));
    r.Quad(a+lift,b+lift,cc+lift,dd+lift,c);
    r.Line(dd+lift,cc+lift,1,c.Shade(1.2f));
}

void TutorialLevel::DrawPerson(TutorialRenderer& r,Vec2 p,bool marine,float phase,Color c)
{
    Vec2 s=Screen(p);
    r.Ellipse(s+Vec2(4,2),marine?20.0f:12.0f,7,Color(0,0,0,.30f));
    float step=marine && moving?std::sin(phase)*3:0;
    float bob=marine && moving?std::abs(std::sin(phase))*1.5f:0;
    if (marine)
    {
        r.Rect(s.x-17,s.y-43-bob,34,26,Color(.10f,.17f,.22f));
        r.Rect(s.x-13,s.y-22,10,18+step,c.Shade(.65f));
        r.Rect(s.x+3,s.y-22,10,18-step,c.Shade(.8f));
        r.Rect(s.x-16,s.y-6+step,15,6,Color(.10f,.13f,.15f));
        r.Rect(s.x+2,s.y-6-step,15,6,Color(.10f,.13f,.15f));
        r.Rect(s.x-14,s.y-44-bob,28,25,c);
        r.Rect(s.x-24,s.y-44-bob,13,16,c.Shade(1.2f));
        r.Rect(s.x+11,s.y-44-bob,13,16,c.Shade(.8f));
        r.Rect(s.x-24,s.y-44-bob,13,3,amber.Shade(.7f));
        r.Rect(s.x+11,s.y-44-bob,13,3,amber.Shade(.7f));
        r.Rect(s.x-9,s.y-56-bob,18,17,c.Shade(1.2f));
        Vec2 visor(s.x+facing.x*3,s.y-48-bob);
        r.Rect(visor.x-7,visor.y,14,3,Color(.95f,.30f,.18f));
        r.Line({s.x-8,s.y-32-bob},{s.x+8,s.y-32-bob},3,amber.Shade(.8f));
        Vec2 gun=s+Vec2(facing.x*17,-25+facing.y*7-bob);
        r.Line(gun,gun+Vec2(facing.x*19,facing.y*10),8,Color(.075f,.09f,.10f));
    }
    else
    {
        r.Rect(s.x-7,s.y-14,5,13,Color(.16f,.18f,.17f));
        r.Rect(s.x+2,s.y-14,5,13,Color(.16f,.18f,.17f));
        r.Quad(s+Vec2(-7,-30),s+Vec2(7,-30),s+Vec2(10,-9),s+Vec2(-10,-9),c);
        r.Rect(s.x-6,s.y-40,12,12,Color(.65f,.53f,.40f));
        r.Rect(s.x-7,s.y-41,14,5,c.Shade(.7f));
        r.Rect(s.x-2,s.y-27,4,10,amber.Shade(.65f));
    }
}

void TutorialLevel::DrawObject(TutorialRenderer& r,const Object& o)
{
    Vec2 s=Screen(o.pos);
    if (s.x < -150 || s.x > 1430 || s.y < -100 || s.y > 1000) return;
    if ((o.kind==Kind::Medicine && hasMedicine) || (o.kind==Kind::Cell && hasCell)) return;
    if (o.kind==Kind::Survivor) { DrawPerson(r,o.pos,false,0,o.color); return; }
    if (o.kind==Kind::Fire)
    {
        Prism(r,o.pos,.55f,.55f,9,Color(.16f,.15f,.13f));
        float flicker=std::sin(worldTime*9)*3;
        r.Triangle(s+Vec2(-10,-7),s+Vec2(2,-36-flicker),s+Vec2(12,-8),Color(.91f,.35f,.10f,.85f));
        r.Triangle(s+Vec2(-5,-9),s+Vec2(1,-26+flicker),s+Vec2(7,-9),Color(1,.77f,.30f));
        for (int i=0;i<7;++i)
        {
            float age=std::fmod(worldTime*.28f+i*.14f,1.0f);
            r.Ellipse(s+Vec2(age*28,-30-age*110),5+age*15,8+age*13,Color(.30f,.32f,.31f,(1-age)*.12f));
        }
        return;
    }
    // Contact shadows are drawn before the corresponding obstacle.
    r.Ellipse(s+Vec2(o.h*.2f,4),o.w*32+o.h*.18f,o.d*15+5,Color(0,0,0,.20f));
    Prism(r,o.pos,o.w,o.d,o.h,o.color);
    if (o.kind==Kind::Pillar)
    {
        r.Line(s+Vec2(0,-o.h),s+Vec2(0,-o.h+13),2,ink);
        r.Line(s+Vec2(0,-o.h+13),s+Vec2(6,-o.h+22),2,ink);
        if (o.h>75) r.Rect(s.x-4,s.y-o.h-15,2,17,Color(.22f,.17f,.13f));
    }
    if (o.kind==Kind::Medicine)
    {
        r.Rect(s.x-7,s.y-17,14,4,pale);r.Rect(s.x-2,s.y-22,4,14,pale);
    }
    if (o.kind==Kind::Cell) r.Rect(s.x-8,s.y-20,16,6,cyan);
    if (o.kind==Kind::Relay)
    {
        r.Rect(s.x-10,s.y-37,20,12,relayOnline?cyan:amber.Shade(.5f));
        r.Line(s+Vec2(5,-43),s+Vec2(5,-120),3,Color(.48f,.50f,.46f));
        r.Line(s+Vec2(-15,-102),s+Vec2(25,-102),2,Color(.48f,.50f,.46f));
        r.Ellipse(s+Vec2(5,-121),4,4,relayOnline?cyan:amber);
        if (relayOnline) for(int i=0;i<3;++i)
        {
            float a=std::fmod(worldTime*.5f+i*.33f,1.0f);
            r.Ellipse(s+Vec2(5,-121),8+a*22,3+a*8,Color(.4f,.9f,.9f,(1-a)*.12f));
        }
    }
}

void TutorialLevel::Draw(TutorialRenderer& r)
{
    r.Begin();
    r.Rect(0,0,1280,800,Color(.065f,.085f,.095f));
    // Tile paint varies deterministically. This tutorial intentionally has a finite boundary.
    for(int sum=-24;sum<=24;++sum) for(int x=-12;x<=12;++x)
    {
        int y=sum-x;if(y < -12 || y > 12)continue;
        Vec2 p(static_cast<float>(x),static_cast<float>(y)), s=Screen(p);
        if(s.x < -80 || s.x > 1360 || s.y < -40 || s.y > 850)continue;
        float n=Noise(x,y);
        bool path=std::abs(x-y)<2 || std::abs(x+y)<2;
        Color c=path?Color(.24f+n*.035f,.25f+n*.035f,.23f+n*.035f):Color(.17f+n*.05f,.20f+n*.04f,.20f+n*.04f);
        r.Quad(Screen(p+Vec2(-.49f,-.49f)),Screen(p+Vec2(.49f,-.49f)),
            Screen(p+Vec2(.49f,.49f)),Screen(p+Vec2(-.49f,.49f)),c);
        if(n>.65f)r.Line(s+Vec2(-8,-3),s+Vec2(12,4),1,c.Shade(.62f));
        if(n<.15f)r.Ellipse(s+Vec2(7,2),7,2,Color(.10f,.12f,.12f,.4f));
    }
    Vec2 fire=Screen({-2,1.7f});
    for(int i=7;i>0;--i)r.Ellipse(fire,static_cast<float>(i*18),i*8.0f,Color(.95f,.43f,.12f,.025f));
    if(quest!=Quest::Complete)
    {
        Vec2 t=Screen(Target());
        float pulse=1+std::sin(worldTime*3)*.10f;
        r.Ellipse(t,26*pulse,12*pulse,Color(.95f,.64f,.28f,.18f));
    }
    struct Entry { RenderSortKey key; int index; };
    std::vector<Entry> queue;
    for(int i=0;i<static_cast<int>(objects.size());++i)
        queue.push_back({{1,objects[i].pos.x+objects[i].pos.y,0,objects[i].id},i});
    queue.push_back({{1,player.x+player.y,0,100000},-1});
    std::sort(queue.begin(),queue.end(),[](const Entry& a,const Entry& b){return a.key<b.key;});
    for(const Entry& e:queue)
        if(e.index<0)DrawPerson(r,player,true,stride,Color(.20f,.34f,.43f));
        else DrawObject(r,objects[e.index]);
    // Airborne ash, drifting fog, and edge shade establish the abandoned settlement mood.
    for(int i=0;i<54;++i)
    {
        float x=std::fmod(i*97.1f+worldTime*(5+i%4),1320.0f)-20;
        float y=std::fmod(i*43.7f+worldTime*(2+i%3),840.0f)-20;
        r.Line({x,y},{x+2,y-1},1,Color(.70f,.71f,.65f,.20f));
    }
    for(int i=0;i<8;++i)
    {
        float x=std::fmod(i*211.0f+worldTime*7,1600.0f)-160;
        r.Ellipse({x,570.0f+i%3*30},220,23,Color(.48f,.52f,.49f,.012f));
    }
    for(int i=0;i<12;++i)
    {
        r.Rect(0,i*5.0f,1280,5,Color(0,0,0,.23f*(1-i/12.0f)));
        r.Rect(0,795-i*5.0f,1280,5,Color(0,0,0,.26f*(1-i/12.0f)));
    }
    DrawHud(r);
    r.Flush();
}

void TutorialLevel::DrawHud(TutorialRenderer& r)
{
    r.Rect(28,25,338,100,Color(.025f,.04f,.055f,.92f));
    r.Rect(28,25,3,100,amber);
    r.Text(47,49,"ASHES / REFUGE SEVEN",pale,true);
    r.Text(47,72,"A distress signal in the ruins",Color(.57f,.64f,.63f));
    r.Text(47,105,"TUTORIAL     /     TARGET  02:00 - 04:00",amber);
    r.Rect(866,25,386,102,Color(.025f,.04f,.055f,.92f));
    r.Text(885,48,quest==Quest::Complete?"MISSION COMPLETE":"A VOICE IN THE ASH",amber,true);
    r.Text(885,72,Objective(),pale);
    int step=static_cast<int>(quest);
    for(int i=0;i<5;++i)r.Rect(886+i*68.0f,92,58,4,i<step?cyan:Color(.22f,.27f,.28f));
    char timer[64];int seconds=static_cast<int>(elapsed);
    std::snprintf(timer,sizeof(timer),"%02d:%02d  /  FIELD TIME",seconds/60,seconds%60);
    r.Text(1080,117,timer,Color(.55f,.61f,.60f));
    if(quest!=Quest::Complete)
    {
        Vec2 target=Screen(Target());
        Vec2 marker((std::max)(45.0f,(std::min)(1235.0f,target.x)),
                    (std::max)(170.0f,(std::min)(650.0f,target.y-60)));
        r.Quad(marker+Vec2(0,-7),marker+Vec2(7,0),marker+Vec2(0,7),marker+Vec2(-7,0),amber);
        r.Line(marker+Vec2(0,12),marker+Vec2(0,22),1,amber);
        if(selected>=0 && dialogue.empty() && !paused)
        {
            Vec2 p=Screen(objects[selected].pos);
            float x=(std::max)(10.0f,(std::min)(1110.0f,p.x-55));
            float y=(std::max)(145.0f,(std::min)(670.0f,p.y-86));
            r.Rect(x,y,132,26,Color(.035f,.05f,.06f,.95f));
            r.Text(x+10,y+18,"[ E ]  INTERACT",amber);
        }
    }
    r.Rect(28,735,1224,40,Color(.025f,.04f,.055f,.94f));
    r.Text(46,760,"W A S D   MOVE     /     E   INTERACT     /     ENTER   NEXT     /     H   HELP     /     ESC   PAUSE",pale);
    r.Text(985,760,relayOnline?"COMMS  ONLINE":"COMMS  OFFLINE",relayOnline?cyan:amber);
    if(help && dialogue.empty() && !paused)
    {
        r.Rect(380,142,520,130,Color(.025f,.04f,.055f,.97f));
        r.Text(403,169,"FIELD GUIDE",amber,true);
        r.Text(403,195,"WASD follows screen directions. Diagonal speed is normalized.",pale);
        r.Text(403,217,"Follow the amber diamond. Press E near a person or device.",pale);
        r.Text(403,239,"Read with E / Enter. There is no combat or time-limit failure.",pale);
        r.Text(403,259,"H closes this guide. Window close exits the game.",pale);
    }
    if(!dialogue.empty())
    {
        r.Rect(210,594,860,126,Color(.025f,.04f,.055f,.98f));
        r.Rect(210,594,3,126,amber);
        r.Text(234,622,speaker,amber,true);
        r.Text(234,652,dialogue[dialogueLine],pale,true);
        r.Text(234,695,"E / ENTER    CONTINUE",Color(.57f,.65f,.64f));
    }
    if(quest==Quest::Complete && dialogue.empty())
    {
        r.Rect(340,270,600,260,Color(.025f,.04f,.055f,.97f));
        r.Rect(340,270,600,3,cyan);
        r.Text(382,315,"DISTRESS SIGNAL RECEIVED",cyan,true);
        r.Text(382,355,"The wounded have supplies. A rescue convoy is on its way.",pale);
        r.Text(382,383,"You restored a voice to Refuge Seven.",pale);
        r.Text(382,423,timer,amber);
        r.Text(382,463,"Tutorial complete / movement, interaction, recovery, relay",pale);
        r.Text(382,502,"R  RESTART     |     Close the window to exit",pale);
    }
    if(paused)
    {
        r.Rect(0,0,1280,800,Color(0,0,0,.65f));
        r.Text(568,377,"PAUSED",amber,true);
        r.Text(497,412,"ESC to resume / Close window to exit",pale);
    }
}
