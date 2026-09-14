#include "stdafx.h"
#include "TutorialLevel.h"
#include <algorithm>
#include <cctype>
#include <cstdio>

namespace
{
    const Color ink(0.035f,0.05f,0.065f), pale(0.86f,0.86f,0.79f);
    const Color amber(0.95f,0.61f,0.26f), cyan(0.36f,0.80f,0.79f);
    const Vec2 medic(-1.5f,0.5f), medicine(-12,-8), cell(11,-14), relay(15,6);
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
    objects.clear(); zombies.clear(); bolts.clear(); bursts.clear();
    auto add = [&](Kind k, Vec2 p, float w, float d, float h, Color c, bool solid)
    {
        objects.push_back({ k,p,w,d,h,c,solid,static_cast<uint32_t>(objects.size()+1) });
    };
    // Ruined footprints surround an open courtyard. Short wall segments sort independently.
    std::vector<Vec2> ruins={ {-9,-7},{-4,-10},{3,-10},{8,-6},{-10,1},{-7,7},{1,9},{9,8} };
    for(int x=-23;x<=21;x+=8) for(int y=-23;y<=21;y+=8)
        if(std::abs(x)>11 || std::abs(y)>11) ruins.push_back({static_cast<float>(x),static_cast<float>(y)});
    for (Vec2 anchor : ruins)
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
    add(Kind::Survivor,{-4,-1.5f},.4f,.4f,30,Color(.40f,.40f,.32f),true);
    add(Kind::Survivor,{1,-1.2f},.4f,.4f,30,Color(.31f,.44f,.42f),true);
    add(Kind::Survivor,{-3.5f,4.5f},.4f,.4f,30,Color(.52f,.39f,.30f),true);
    add(Kind::Fire,{-2,1.7f},.45f,.45f,12,amber,true);
    add(Kind::Medicine,medicine,.65f,.5f,19,Color(.45f,.48f,.36f),true);
    add(Kind::Cell,cell,.6f,.5f,22,Color(.28f,.43f,.46f),true);
    add(Kind::Relay,relay,.8f,.6f,43,Color(.26f,.36f,.38f),true);
    add(Kind::Fire,{-14,-6},.5f,.5f,12,amber,true);
    add(Kind::Fire,{12,-11},.5f,.5f,12,amber,true);
    add(Kind::Fire,{13,8},.5f,.5f,12,amber,true);
    for(int i=0;i<32;++i)
    {
        Vec2 p(-23+Noise(i,301)*46,-23+Noise(i,302)*46);
        if(Length(p-medic)>7 && CanStand(p,.4f))
            zombies.push_back({p,Noise(i,9)*6,0,0,2});
    }
    for(Vec2 p:{medicine+Vec2(2,1),cell+Vec2(-2,1),relay+Vec2(2,-2)})
        if(CanStand(p,.4f))zombies.push_back({p,0,0,0,2});
}

Vec2 TutorialLevel::Screen(Vec2 p, float z) const
{
    return Isometric::Project(p-camera,z)+Vec2(640,425);
}

bool TutorialLevel::CanStand(Vec2 p,float radius) const
{
    if (p.x < -MapLimit+.5f || p.x > MapLimit-.5f || p.y < -MapLimit+.5f || p.y > MapLimit-.5f) return false;
    for (const Object& o:objects)
    {
        if (!o.solid || (o.kind==Kind::Medicine && hasMedicine) || (o.kind==Kind::Cell && hasCell)) continue;
        float dx=(std::max)(std::abs(p.x-o.pos.x)-o.w*.5f,0.0f);
        float dy=(std::max)(std::abs(p.y-o.pos.y)-o.d*.5f,0.0f);
        if (dx*dx+dy*dy < radius*radius) return false;
    }
    return true;
}

void TutorialLevel::ClearInput() { keys.fill(false); moving=false; trigger=false; }

void TutorialLevel::KeyDown(unsigned char key)
{
    const unsigned char k=static_cast<unsigned char>(std::tolower(key));
    if (keys[k]) return;
    keys[k]=true;
    if (k==27) { paused=!paused; ClearInput(); return; }
    if (paused) return;
    if (k=='h') { help=!help; return; }
    if (k=='m') { showMap=!showMap; return; }
    if ((quest==Quest::Complete && dialogue.empty()) || health<=0)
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
    if (paused || health<=0 || help) return;
    worldTime+=dt;
    if (quest!=Quest::Complete) elapsed+=dt;
    moving=false;
    if (dialogue.empty() && quest!=Quest::Complete)
    {
        Vec2 direction(static_cast<float>(keys['d'])-keys['a'],static_cast<float>(keys['s'])-keys['w']);
        if (Length(direction)>.01f)
        {
            direction=direction*(1.0f/Length(direction));
            if(!mouseAim)facing=direction;
            // Uniform screen-space speed; project the desired screen displacement back to the ground.
            Vec2 delta=Isometric::UnprojectGround(direction*(145.0f*dt));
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
    if(mouseAim && Length(mouse-Screen(player,45))>5)
        facing=(mouse-Screen(player,45))*(1.f/Length(mouse-Screen(player,45)));
    if(dialogue.empty() && quest!=Quest::Complete)UpdateCombat(dt);
    for(Burst& b:bursts)b.age+=dt;
    bursts.erase(std::remove_if(bursts.begin(),bursts.end(),[](const Burst& b){return b.age>.65f;}),bursts.end());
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
    if(selected<0)return;
    const Object& o=objects[selected];
    if(o.kind==Kind::Survivor)
    {
        if(Length(o.pos-medic)>.1f)
        {
            switch(o.id%5)
            {
            case 0:Say("생존자 · 정찰병",{"폐허 밖에 감염자들이 돌아다녀요. 가까이 오기 전에 쏴야 해요.","마우스로 조준하고 왼쪽 버튼이나 Space로 에너지탄을 발사하세요."});break;
            case 1:Say("생존자 · 기술자",{"파란 전력 셀만 찾으면 동쪽 통신기를 살릴 수 있어요.","미니맵의 주황색 점이 현재 목적지예요. M으로 지도를 접을 수 있어요."});break;
            case 2:Say("생존자 · 아이의 보호자",{"아이들은 아직 저 모닥불이 꺼질까 봐 무서워해요.","부디 구조 신호가 닿게 해 주세요."});break;
            case 3:Say("생존자 · 부상병",{"서쪽 의약품 상자에 붕대가 남아 있을 거예요.","다치면 이 광장으로 돌아오세요. 모닥불 근처에서는 회복할 수 있어요."});break;
            default:Say("생존자 · 피난민",{"우린 불빛을 따라 여기까지 왔어요. 나머지 마을은 전부 무너졌어요.","광장에 있는 마라가 우리를 돌보고 있어요."});break;
            }
            return;
        }
        switch(quest)
        {
        case Quest::Meet:
            quest=Quest::Medicine;
            Say("마라 · 야전 의무관",{"드디어 누군가 왔군요. 여기는 제7 피난처예요.","서쪽 폐허의 의약품을 확보해 주세요. 외곽에는 좀비들이 있어요.","주황색 표식을 따라가서 E로 조사하세요. 마우스 조준, 왼쪽 클릭 또는 Space로 공격할 수 있어요."});break;
        case Quest::Medicine:Say("마라 · 야전 의무관",{"서쪽 폐허에 의약품 상자가 남아 있어요. 표식을 따라가 보세요."});break;
        case Quest::Cell:Say("마라 · 야전 의무관",{"의약품을 잘 보관해 주세요. 북쪽 작업장에서 전력 셀을 구해야 해요.","통신기를 복구한 뒤 보급품과 함께 돌아와 주세요."});break;
        case Quest::Relay:Say("마라 · 야전 의무관",{"동쪽 통신기에 전력 셀을 연결해 주세요. 아직 살아 있다고 알려야 해요."});break;
        case Quest::Report:
            quest=Quest::Complete;
            Say("마라 · 야전 의무관",{"의약품을 받았어요. 구조대에서도 응답이 왔어요.","당신이 이 마을에 다시 아침을 가져다주었어요. 고마워요."});break;
        default:break;
        }
    }
    else if(o.kind==Kind::Medicine)
    {
        if(quest!=Quest::Medicine){Say("봉인된 의약품",{"먼저 광장의 생존자들에게 필요한 물품을 확인하세요."});return;}
        hasMedicine=true;quest=Quest::Cell;
        Say("의약품 확보",{"의약품을 확보했습니다. 광장으로 돌아갈 때 전달할 수 있습니다.","다음 목표: 북쪽 작업장에서 통신기를 가동할 전력 셀을 회수하세요."});
    }
    else if(o.kind==Kind::Cell)
    {
        if(quest!=Quest::Cell){Say("작업장 전력 셀",{"아직 사용할 곳이 정해지지 않았습니다. 마라의 의약품 요청부터 해결하세요."});return;}
        hasCell=true;quest=Quest::Relay;
        Say("전력 셀 확보",{"남은 전력은 한 번의 구조 신호를 보내기에 충분합니다.","동쪽 통신기에 접근해 E로 전력 셀을 설치하세요."});
    }
    else if(o.kind==Kind::Relay)
    {
        if(quest==Quest::Relay)
        {
            relayOnline=true;quest=Quest::Report;
            Say("통신기 · 신호 복구",{"…제7 피난처, 신호 수신 완료. 구조대가 출발했습니다.","광장의 마라에게 돌아가 의약품을 전달하고 소식을 알리세요."});
        }
        else Say("통신기",{relayOnline?"신호가 안정적입니다. 마라에게 돌아가세요.":"전력이 없습니다. 작업장의 전력 셀이 필요합니다."});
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
    switch(quest)
    {
    case Quest::Meet:return "광장 모닥불 옆의 마라와 대화";
    case Quest::Medicine:return "서쪽 폐허에서 의약품 확보";
    case Quest::Cell:return "북쪽 작업장에서 전력 셀 회수";
    case Quest::Relay:return "동쪽 통신기에 전력 셀 설치";
    case Quest::Report:return "마라에게 돌아가 보급품 전달";
    default:return "제7 피난처의 구조 신호가 닿았습니다";
    }
}

void TutorialLevel::Prism(Renderer& r,Vec2 p,float w,float d,float h,Color c,int material)
{
    Vec2 a=Screen(p+Vec2(-w/2,-d/2)),b=Screen(p+Vec2(w/2,-d/2));
    Vec2 cc=Screen(p+Vec2(w/2,d/2)),dd=Screen(p+Vec2(-w/2,d/2));
    Vec2 lift(0,-h);
    r.MaterialQuad(dd,cc,cc+lift,dd+lift,c.Shade(.72f),material,w,h/50);
    r.MaterialQuad(cc,b,b+lift,cc+lift,c.Shade(.90f),material,d,h/50);
    r.MaterialQuad(a+lift,b+lift,cc+lift,dd+lift,c,material,w,d);
    r.Line(dd+lift,cc+lift,1,c.Shade(1.2f));
}

void TutorialLevel::DrawPerson(Renderer& r,Vec2 p,bool marine,float phase,Color c)
{
    Vec2 s=Screen(p);
    r.Ellipse(s+Vec2(4,2),marine?20.0f:12.0f,7,Color(0,0,0,.30f));
    float step=marine && moving?std::sin(phase)*3:0;
    float bob=marine && moving?std::abs(std::sin(phase))*1.5f:0;
    if (marine)
    {
        float angle=std::atan2(facing.y,facing.x);
        int octant=(static_cast<int>(std::round(angle/0.78539816f))+8)%8;
        const int rows[8]={6,7,0,1,2,3,4,5};
        int frame=moving?static_cast<int>(phase*1.2f)%4:1;
        r.Sprite(s,rows[octant],frame,shotCooldown>.15f?-2.f:0.f,
            hurtTime>.5f?Color(1,.55f,.55f):Color());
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

void TutorialLevel::DrawObject(Renderer& r,const Object& o)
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
    Prism(r,o.pos,o.w,o.d,o.h,o.color,(o.kind==Kind::Pillar||o.kind==Kind::Rubble)?1:2);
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

void TutorialLevel::Draw(Renderer& r)
{
    r.Begin(worldTime);
    for(const Object& o:objects)if(o.kind==Kind::Fire)
        r.Light(Screen(o.pos,12),Color(1,.47f,.16f),230,2.3f+std::sin(worldTime*9)*.15f);
    r.Light(Screen(player,48),Color(.28f,.67f,1),170,.55f);
    if(relayOnline)r.Light(Screen(relay,40),cyan,230,2);
    for(const Bolt& b:bolts)r.Light(Screen(b.pos,42),Color(.18f,.7f,1),110,2);
    for(const Burst& b:bursts)r.Light(Screen(b.pos,40),Color(.2f,.8f,1),170,(1-b.age/.65f)*4);
    r.Rect(0,0,1280,800,Color(.065f,.085f,.095f));
    // Tile paint varies deterministically. This tutorial intentionally has a finite boundary.
    for(int sum=-52;sum<=52;++sum) for(int x=-26;x<=26;++x)
    {
        int y=sum-x;if(y < -26 || y > 26)continue;
        Vec2 p(static_cast<float>(x),static_cast<float>(y)), s=Screen(p);
        if(s.x < -80 || s.x > 1360 || s.y < -40 || s.y > 850)continue;
        float n=Noise(x,y);
        bool path=std::abs(x-y)<2 || std::abs(x+y)<2;
        Color c=path?Color(.24f+n*.035f,.25f+n*.035f,.23f+n*.035f):Color(.17f+n*.05f,.20f+n*.04f,.20f+n*.04f);
        r.MaterialQuad(Screen(p+Vec2(-.49f,-.49f)),Screen(p+Vec2(.49f,-.49f)),
            Screen(p+Vec2(.49f,.49f)),Screen(p+Vec2(-.49f,.49f)),c,3,1,1);
        if(n>.65f)r.Line(s+Vec2(-8,-3),s+Vec2(12,4),1,c.Shade(.62f));
        if(n<.15f)r.Ellipse(s+Vec2(7,2),7,2,Color(.10f,.12f,.12f,.4f));
    }
    DrawShadows(r);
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
    for(int i=0;i<static_cast<int>(zombies.size());++i)if(zombies[i].hp>0)
        queue.push_back({{1,zombies[i].pos.x+zombies[i].pos.y,0,static_cast<uint32_t>(200000+i)},-2-i});
    std::sort(queue.begin(),queue.end(),[](const Entry& a,const Entry& b){return a.key<b.key;});
    for(const Entry& e:queue)
        if(e.index<=-2)DrawZombie(r,zombies[-e.index-2]);
        else if(e.index==-1)DrawPerson(r,player,true,stride,Color(.20f,.34f,.43f));
        else DrawObject(r,objects[e.index]);
    for(const Bolt& b:bolts)
    {
        Vec2 p=Screen(b.pos,42),trail=Isometric::Project(b.velocity)*.025f;
        r.Glow(p,22,Color(.1f,.6f,1,.75f),3);
        r.Line(p-trail,p,5,Color(.3f,1.5f,2.4f));
        r.Ellipse(p,4,3,Color(1.8f,2.7f,3));
    }
    for(const Burst& b:bursts)
    {
        Vec2 p=Screen(b.pos,40);float life=1-b.age/.65f;
        r.Glow(p,24+b.age*120,Color(.2f,.75f,1,life*.7f),3);
        for(int i=0;i<14;++i)
        {
            float a=i*6.2831853f/14+b.seed;
            Vec2 offset(std::cos(a),std::sin(a)*.65f);
            r.Line(p+offset*(b.age*125),p+offset*(b.age*125+9*life),2*life,Color(.3f,1.4f,2,life));
        }
        r.Ellipse(p,8*life,6*life,Color(1.5f,2.5f,3,life));
    }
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
    r.EndWorld();
    DrawHud(r);
    r.Flush();
}

void TutorialLevel::DrawHud(Renderer& r)
{
    r.Rect(25,24,310,116,Color(.025f,.04f,.055f,.93f));
    r.Rect(25,24,3,116,amber);
    r.Text(44,53,"잿더미 속의 목소리",pale,true);
    r.Text(44,79,"제7 피난처 · 폐허 마을",Color(.65f,.72f,.72f));
    r.Text(44,107,"생명력",pale);
    r.Rect(104,96,202,11,Color(.18f,.22f,.24f));
    r.Rect(105,97,200*(health/100.f),9,hurtTime>0?Color(.9f,.27f,.22f):Color(.36f,.75f,.7f));
    r.Text(44,129,"처치 "+std::to_string(kills)+"    피난처 생존자 6명",amber);
    r.Rect(836,24,418,116,Color(.025f,.04f,.055f,.94f));
    r.Text(855,51,quest==Quest::Complete?"임무 완료":"구조 신호를 보내라",amber,true);
    r.Text(855,78,Objective(),pale);
    int step=static_cast<int>(quest);
    for(int i=0;i<5;++i)r.Rect(855+i*74.f,93,64,4,i<step?cyan:Color(.22f,.27f,.28f));
    int seconds=static_cast<int>(elapsed);
    r.Text(855,124,"경과 "+std::to_string(seconds/60)+"분 "+std::to_string(seconds%60)+"초  ·  5분 이내 목표",Color(.65f,.72f,.72f));
    if(quest!=Quest::Complete && health>0)
    {
        Vec2 target=Screen(Target());
        Vec2 marker((std::max)(45.f,(std::min)(1235.f,target.x)),(std::max)(170.f,(std::min)(630.f,target.y-70)));
        r.Quad(marker+Vec2(0,-7),marker+Vec2(7,0),marker+Vec2(0,7),marker+Vec2(-7,0),amber);
        if(selected>=0 && dialogue.empty() && !paused)
        {
            Vec2 p=Screen(objects[selected].pos);
            float x=(std::max)(10.f,(std::min)(1070.f,p.x-70));float y=(std::max)(145.f,(std::min)(630.f,p.y-105));
            r.Rect(x,y,154,30,Color(.035f,.05f,.06f,.97f));r.Text(x+12,y+22,"E  대화 / 조사",amber);
        }
        if(mouseAim && !paused && dialogue.empty())
        {
            r.Line(mouse+Vec2(-9,0),mouse+Vec2(-3,0),1,cyan);r.Line(mouse+Vec2(3,0),mouse+Vec2(9,0),1,cyan);
            r.Line(mouse+Vec2(0,-9),mouse+Vec2(0,-3),1,cyan);r.Line(mouse+Vec2(0,3),mouse+Vec2(0,9),1,cyan);
        }
    }
    if(showMap)DrawMinimap(r);
    r.Rect(25,746,1229,34,Color(.025f,.04f,.055f,.96f));
    r.Text(43,769,"WASD 이동  ·  마우스 조준  ·  클릭 / Space 발사  ·  E 조사  ·  Enter 다음  ·  M 지도  ·  H 도움말  ·  Esc 일시정지",pale);
    r.Text(1060,732,relayOnline?"통신 연결됨":"통신 끊김",relayOnline?cyan:amber);
    if(help && dialogue.empty() && !paused)
    {
        r.Rect(340,160,600,210,Color(.025f,.04f,.055f,.98f));
        r.Text(365,192,"현장 안내",amber,true);
        r.WrappedText(365,225,548,"WASD는 화면 방향으로 이동합니다. 마우스로 조준하고 왼쪽 클릭 또는 Space를 누르면 하늘색 플라즈마탄을 발사합니다.",pale);
        r.WrappedText(365,282,548,"주황색 마름모는 현재 목표입니다. E로 대화하거나 조사하고 Enter로 대사를 넘기세요. 광장에서는 체력이 회복됩니다.",pale);
        r.Text(365,346,"M: 미니맵 표시   H: 안내 닫기   창 닫기: 종료",pale);
    }
    if(!dialogue.empty())
    {
        r.Rect(184,574,912,154,Color(.025f,.04f,.055f,.98f));r.Rect(184,574,3,154,amber);
        r.Text(208,605,speaker,amber,true);
        r.WrappedText(208,639,856,dialogue[dialogueLine],pale,true);
        r.Text(208,710,"E / Enter  다음",Color(.63f,.72f,.71f));
    }
    if(quest==Quest::Complete && dialogue.empty())
    {
        r.Rect(324,257,632,276,Color(.025f,.04f,.055f,.98f));r.Rect(324,257,632,3,cyan);
        r.Text(355,302,"구조 신호 수신 완료",cyan,true);
        r.Text(355,343,"부상자에게 의약품을 전달했습니다. 구조대가 오고 있습니다.",pale);
        r.Text(355,377,"당신은 제7 피난처에 다시 목소리를 찾아 주었습니다.",pale);
        r.Text(355,418,"소요 "+std::to_string(seconds/60)+"분 "+std::to_string(seconds%60)+"초  ·  좀비 "+std::to_string(kills)+"마리 처치",amber);
        r.Text(355,492,"R  다시 시작    /    창 닫기  종료",pale);
    }
    if(health<=0)
    {
        r.Rect(0,0,1280,800,Color(.12f,0,0,.65f));r.Text(499,366,"전투 불능",Color(1,.5f,.4f),true);
        r.Text(441,410,"R로 다시 시작하세요. 광장에서는 회복할 수 있습니다.",pale);
    }
    if(paused)
    {
        r.Rect(0,0,1280,800,Color(0,0,0,.65f));r.Text(574,377,"일시정지",amber,true);
        r.Text(486,412,"Esc로 계속하기 / 창 닫기로 종료",pale);
    }
}

void TutorialLevel::DrawMinimap(Renderer& r)
{
    const Vec2 origin(1023,469);const float scale=3.9f;
    r.Rect(1010,441,244,274,Color(.02f,.035f,.05f,.96f));
    r.Text(1024,463,"주변 지도",pale);
    r.Rect(1023,477,218,218,Color(.095f,.13f,.145f));
    auto point=[&](Vec2 p){return Vec2(origin.x+109+(p.x-p.y)*scale*.5f,origin.y+117+(p.x+p.y)*scale*.5f);};
    for(const Object& o:objects)
    {
        Vec2 p=point(o.pos);
        if(o.kind==Kind::Pillar)r.Rect(p.x-2,p.y-1,4,3,Color(.39f,.43f,.43f));
        if(o.kind==Kind::Survivor)r.Ellipse(p,2.5f,2.5f,Color(.45f,.95f,.65f));
    }
    for(const Zombie& z:zombies)if(z.hp>0)r.Ellipse(point(z.pos),2,2,Color(.95f,.35f,.28f));
    Vec2 t=point(Target());r.Quad(t+Vec2(0,-4),t+Vec2(4,0),t+Vec2(0,4),t+Vec2(-4,0),amber);
    r.Ellipse(point(player),4,4,cyan);
    // Camera footprint uses the same inverse projection as input, so it moves with the camera.
    Vec2 corners[4];Vec2 screenCorners[]={{0,0},{1280,0},{1280,800},{0,800}};
    for(int i=0;i<4;++i)corners[i]=point(camera+Isometric::UnprojectGround(screenCorners[i]-Vec2(640,425)));
    for(int i=0;i<4;++i)
    {
        Vec2 a=corners[i],b=corners[(i+1)%4];
        a.x=(std::max)(1024.f,(std::min)(1240.f,a.x));a.y=(std::max)(478.f,(std::min)(694.f,a.y));
        b.x=(std::max)(1024.f,(std::min)(1240.f,b.x));b.y=(std::max)(478.f,(std::min)(694.f,b.y));
        r.Line(a,b,1,Color(.6f,.75f,.8f,.5f));
    }
    r.Text(1025,708,"청록: 나  주황: 목표  빨강: 적",Color(.7f,.76f,.74f));
}

void TutorialLevel::MouseMove(Vec2 p){mouse=p;mouseAim=true;}
void TutorialLevel::MouseButton(bool down)
{
    if(paused||health<=0||!dialogue.empty()||help){trigger=false;return;}
    if(down && (mouse.y>735 || (showMap&&mouse.x>1005&&mouse.y>438))){trigger=false;return;}
    trigger=down;
}
void TutorialLevel::Shoot()
{
    if(shotCooldown>0)return;
    Vec2 worldDirection=Isometric::UnprojectGround(facing);
    Vec2 start=player+Isometric::UnprojectGround(facing*17.f);
    if(!CanStand(start,.08f))return;
    bolts.push_back({start,worldDirection*570.f,1.45f});shotCooldown=.23f;
}
void TutorialLevel::UpdateCombat(float dt)
{
    shotCooldown=(std::max)(0.f,shotCooldown-dt);hurtTime=(std::max)(0.f,hurtTime-dt);
    if(trigger||keys[' '])Shoot();
    if(Length(player-medic)<4.5f)health=(std::min)(100.f,health+dt*12);
    for(Zombie& z:zombies)
    {
        if(z.hp<=0)continue;
        z.cooldown=(std::max)(0.f,z.cooldown-dt);z.hit=(std::max)(0.f,z.hit-dt);
        Vec2 delta=player-z.pos;float distance=Length(delta);
        if(distance<11 && Length(player-medic)>4.5f)
        {
            if(distance>.65f)
            {
                Vec2 desired=Isometric::Project(delta);desired=desired*(1.f/(std::max)(Length(desired),.001f));
                // Try tangential steering when a short wall segment blocks the direct route.
                for(float turn:{0.f,.75f,-.75f,1.5f,-1.5f})
                {
                    Vec2 direction(desired.x*std::cos(turn)-desired.y*std::sin(turn),desired.x*std::sin(turn)+desired.y*std::cos(turn));
                    Vec2 next=z.pos+Isometric::UnprojectGround(direction*(42.f*dt));
                    if(!CanStand(next,.26f)||Length(next-medic)<4.5f)continue;
                    bool crowded=false;
                    for(const Zombie& other:zombies)
                        if(&other!=&z && other.hp>0 && Length(next-other.pos)<.44f){crowded=true;break;}
                    if(!crowded){z.pos=next;z.phase+=dt*5;break;}
                }
            }
            else if(z.cooldown<=0 && hurtTime<=0)
            {
                health=(std::max)(0.f,health-12);hurtTime=.75f;z.cooldown=1;
            }
        }
    }
    for(Bolt& bolt:bolts)
    {
        bolt.life-=dt;if(bolt.life<=0)continue;
        Vec2 delta=bolt.velocity*dt;
        int steps=(std::max)(1,static_cast<int>(std::ceil(Length(delta)/.10f)));
        for(int step=0;step<steps;++step)
        {
            Vec2 next=bolt.pos+delta*(1.f/steps);
            if(!CanStand(next,.07f))
            {
                bursts.push_back({bolt.pos,0,worldTime});bolt.life=0;break;
            }
            bolt.pos=next;bool hit=false;
            for(Zombie& z:zombies)if(z.hp>0 && Length(z.pos-bolt.pos)<.48f)
            {
                --z.hp;z.hit=.2f;if(z.hp==0)++kills;
                bursts.push_back({z.pos,0,worldTime});bolt.life=0;hit=true;break;
            }
            if(hit)break;
        }
    }
    bolts.erase(std::remove_if(bolts.begin(),bolts.end(),[](const Bolt& b){return b.life<=0;}),bolts.end());
}

void TutorialLevel::DrawZombie(Renderer& r,const Zombie& z)
{
    Vec2 s=Screen(z.pos);if(s.x< -100||s.x>1380||s.y< -100||s.y>900)return;
    r.Ellipse(s+Vec2(3,2),17,7,Color(0,0,0,.3f));
    Vec2 direction=Isometric::Project(player-z.pos);
    int row=std::abs(direction.x)>std::abs(direction.y)?(direction.x<0?1:3):(direction.y<0?2:0);
    r.ZombieSprite(s,row,static_cast<int>(z.phase*1.6f)%4,z.hit>0?Color(1.6f,1.6f,1.5f):Color());
    if(z.hp==1){r.Rect(s.x-15,s.y-70,30,3,Color(.16f,.16f,.15f));r.Rect(s.x-15,s.y-70,15,3,Color(.82f,.34f,.24f));}
}

void TutorialLevel::DrawShadows(Renderer& r)
{
    for(const Object& o:objects)
    {
        if(o.kind==Kind::Fire || (o.kind==Kind::Medicine&&hasMedicine) || (o.kind==Kind::Cell&&hasCell))continue;
        Vec2 p=Screen(o.pos);if(p.x< -200||p.x>1480||p.y< -150||p.y>1000)continue;
        // Ground-projected directional shadow plus a soft penumbra and contact darkening.
        float half=(o.w+o.d)*17;
        Vec2 extension(o.h*.8f,o.h*.33f);
        for(int pass=5;pass>=0;--pass)
        {
            float spread=pass*1.8f;
            r.Quad(p+Vec2(-half-spread,0),p+Vec2(half+spread,4),
                p+extension+Vec2(half+spread,8+spread),p+extension+Vec2(-half-spread,3+spread),Color(.012f,.018f,.026f,.033f));
        }
        r.Ellipse(p,(o.w+o.d)*20,7+o.d*9,Color(.015f,.018f,.022f,.20f));
        for(const Object& light:objects)if(light.kind==Kind::Fire)
        {
            Vec2 direction=p-Screen(light.pos);float distance=Length(direction);
            if(distance>8 && distance<190)
            {
                Vec2 offset=direction*(o.h*.6f/distance);
                r.Quad(p+Vec2(-half,0),p+Vec2(half,3),p+offset+Vec2(half+5,8),p+offset+Vec2(-half-5,5),Color(.02f,.014f,.01f,(1-distance/190)*.14f));
            }
        }
    }
}
