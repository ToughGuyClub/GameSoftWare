// 별도 CPU 테스트. CharacterAwareness.cpp와 연결하며 OpenGL/게임 창을 사용하지 않는다.
#include "CharacterAwareness.h"
#include <iostream>
#include <stdexcept>

namespace
{
    void Require(bool condition, const char* message)
    {
        if (!condition)
        {
            throw std::runtime_error(message);
        }
    }
    bool Open(Vec2, Vec2)
    {
        return true;
    }
    bool Wall(Vec2, Vec2)
    {
        return false;
    }

    void CheckPersonalSight()
    {
        CharacterAwareness a({4, 2, 10, true}), b({1, 2, 10, true}), distant;
        std::vector<ContactBody> bodies = {{1, CharacterKind::Survivor, "A", {0, 0}, &a},
                                           {2, CharacterKind::Player, "B", {3, 0}, &b},
                                           {3, CharacterKind::Zombie, "C", {20, 0}, &distant}};
        ContactSystem system;
        Require(a.Memories().empty() && b.Memories().empty(), "Characters start without global knowledge");
        system.Update(bodies, 0, Open);
        Require(a.Find(2) && a.Find(2)->visible && !b.Find(1), "Sight ranges are per character, not reciprocal");
        Require(!a.Find(3) && !b.Find(3), "Far-away characters are unknown");
        bodies[1].position = {10, 0};
        system.Update(bodies, 1, Open);
        Require(a.Find(2) && !a.Find(2)->visible && a.Find(2)->position.x == 3 && a.Find(2)->observedAt == 0,
                "Losing contact freezes the last sighting, rather than tracking real coordinates");
        Require(a.Find(2)->Confidence(1) < a.Find(2)->Confidence(0), "Confidence ages without contact");
        system.Update(bodies, 10, Open);
        Require(!a.Find(2), "Memory expires from observation time");
        a = CharacterAwareness();
        b = CharacterAwareness();
        bodies[1].position = {1, 0};
        system.Reset();
        system.Update(bodies, 11, Wall);
        Require(!a.Find(2) && !b.Find(1), "A nearby wall blocks recognition");
        a.Observe(1, 99, CharacterKind::Zombie, "Threat", {7, 0}, 11);
        Require(!system.Converse(bodies[0], bodies[1], 11, Wall) && !b.Find(99), "Walls also block conversation");
        bodies[1].position = {10, 0};
        Require(!system.Converse(bodies[0], bodies[1], 11, Open) && !b.Find(99), "No remote rumor delivery");
    }

    void CheckRumorChain()
    {
        CharacterAwareness a({0, 2.2f, 60, true}), b({0, 2.2f, 60, true}), c({0, 2.2f, 60, true});
        std::vector<ContactBody> bodies = {{1, CharacterKind::Survivor, "A", {0, 0}, &a},
                                           {2, CharacterKind::Survivor, "B", {2, 0}, &b},
                                           {3, CharacterKind::Survivor, "C", {4, 0}, &c}};
        a.Observe(1, 99, CharacterKind::Zombie, "Threat", {8, 3}, 0);
        ContactSystem system;
        system.Update(bodies, 1, Open);
        Require(b.Find(99) && !c.Find(99), "Rumors travel at most one link per update");
        Require(b.Find(99)->hops == 1 && b.Find(99)->witness == 1 && b.Find(99)->informant == 1,
                "Rumor retains witness and direct speaker");
        Require(!b.Find(99)->visible && b.Find(99)->position.x == 8 && b.Find(99)->position.y == 3,
                "A rumor is a remembered position, not visual contact");
        system.Update(bodies, 1.2f, Open);
        Require(!c.Find(99), "Conversation cooldown prevents same-frame relay spam");
        system.Update(bodies, 3.1f, Open);
        Require(c.Find(99) && c.Find(99)->hops == 2 && c.Find(99)->informant == 2 && c.Find(99)->informantName == "B",
                "Second-hand rumor records its speaker");
        Require(c.Find(99)->observedAt == 0 && c.Find(99)->expiresAt == 60 &&
                    c.Find(99)->reliability < b.Find(99)->reliability,
                "Retelling never refreshes time or confidence");
        Require(a.Find(99)->hops == 0 && a.Find(99)->reliability == 1, "Echoes cannot reinforce the original witness");
        CharacterAwareness d, e;
        Require(d.Receive(*c.Find(99), 4, 3, "C", 4), "A third hand report is accepted");
        Require(!e.Receive(*d.Find(99), 5, 4, "D", 4), "A fourth hand report is rejected");
        const CharacterMemory oldReport = *b.Find(99);
        b.Observe(2, 99, CharacterKind::Zombie, "Threat", {12, 0}, 5);
        b.BeginObservation(6);
        Require(!b.Receive(oldReport, 2, 3, "C", 6) && b.Find(99)->position.x == 12,
                "Old rumors cannot overwrite newer direct sightings");
        Require(!e.Receive(oldReport, 5, 2, "B", 60), "Expired reports cannot be resurrected");
        Require(!e.Receive(oldReport, 99, 2, "B", 6), "A character does not store reports about itself");
        CharacterAwareness zombie({7, 0, 12, false});
        Require(!zombie.Receive(oldReport, 7, 2, "B", 6), "Non-speaking creatures do not join the rumor network");
        system.Update(bodies, 66, Open);
        Require(!a.Find(99) && !b.Find(99) && !c.Find(99), "Relayed memories expire even while speakers stay together");
    }

    void CheckZombiePrey()
    {
        CharacterAwareness zombie({7, 0, 12, false});
        Vec2 origin{8, 0};
        zombie.Observe(1, 2, CharacterKind::Player, "Player", {12, 0}, 1);
        zombie.Observe(1, 3, CharacterKind::Survivor, "Guard", {9, 0}, 1);
        zombie.Observe(1, 4, CharacterKind::Zombie, "Ally", origin, 1);
        auto prey = zombie.ZombiePrey(origin, 1);
        Require(prey && prey->subject == 3, "A visible nearby guard is prey even when the player is visible");
        zombie.BeginObservation(2);
        zombie.Observe(1, 2, CharacterKind::Player, "Player", {12, 0}, 2);
        prey = zombie.ZombiePrey(origin, 2);
        Require(prey && prey->subject == 2, "A visible player takes priority over a last known position");
        zombie.Observe(1, 2, CharacterKind::Player, "Player", {4, 0}, 3);
        zombie.Observe(1, 3, CharacterKind::Survivor, "Guard", {9, 0}, 3, false);
        Require(!zombie.ZombiePrey(origin, 3), "Protected and defeated targets cannot be selected");
    }

    void CheckLocalDefeatAndLimits()
    {
        CharacterAwareness witness({4, 2, 10, true}), distant({4, 2, 10, true}), blocked({4, 2, 10, true});
        witness.Observe(1, 99, CharacterKind::Zombie, "Threat", {1, 0}, 0);
        distant.Observe(2, 99, CharacterKind::Zombie, "Threat", {1, 0}, 0);
        blocked.Observe(3, 99, CharacterKind::Zombie, "Threat", {1, 0}, 0);
        std::vector<ContactBody> observers = {{1, CharacterKind::Survivor, "Witness", {0, 0}, &witness},
                                              {2, CharacterKind::Survivor, "Distant", {20, 0}, &distant},
                                              {3, CharacterKind::Survivor, "Blocked", {-1, 0}, &blocked}};
        ContactSystem system;
        system.WitnessDefeat({99, CharacterKind::Zombie, "Threat", {1, 0}, nullptr}, observers, 1,
                             [](Vec2 from, Vec2)
                             {
                                 return from.x >= 0;
                             });
        Require(!witness.Find(99)->alive && !witness.Find(99)->visible, "A witnessed defeat updates local memory");
        Require(distant.Find(99)->alive && blocked.Find(99)->alive, "Death is not broadcast to unknowing observers");
        distant.BeginObservation(2);
        Require(distant.Receive(*witness.Find(99), 2, 1, "Witness", 2) && !distant.Find(99)->alive,
                "A defeat can later be learned as news");
        Require(!witness.Nearest(CharacterKind::Zombie, {}, 2), "Defeated characters are not AI targets");
        CharacterAwareness bounded;
        for (ActorId id = 2; id < 102; ++id)
        {
            bounded.Observe(1, id, CharacterKind::Survivor, "Contact", {}, static_cast<float>(id));
        }
        Require(bounded.Memories().size() == 64 && !bounded.Find(2) && bounded.Find(101), "Memory storage is bounded");
    }
}

int main()
{
    try
    {
        CheckPersonalSight();
        CheckZombiePrey();
        CheckRumorChain();
        CheckLocalDefeatAndLimits();
        std::cout << "PASS: local perception, rumor provenance/aging/relay, witnessed defeats, bounded memory\n";
        return 0;
    }
    catch (const std::exception& error)
    {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
