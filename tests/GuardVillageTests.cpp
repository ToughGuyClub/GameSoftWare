// CPU 테스트: CharacterAwareness.cpp, NpcBehavior.cpp, VillageInteraction.cpp를 연결한다.
#include "GuardCombat.h"
#include "VillageInteraction.h"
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

    void CheckFiringKnowledge()
    {
        CharacterAwareness guard({8, 2.2f, 90, true}), witness;
        witness.Observe(2, 90, CharacterKind::Zombie, "Rumor", {1, 0}, 10);
        guard.Receive(*witness.Find(90), 1, 2, "Witness", 10);
        Require(GuardCombat::SelectTarget(guard, {}, 10) == 0, "A rumor never permits firing");
        guard.Observe(1, 91, CharacterKind::Zombie, "Visible", {5, 0}, 10);
        guard.Observe(1, 92, CharacterKind::Zombie, "Too far", {7, 0}, 10);
        Require(GuardCombat::SelectTarget(guard, {}, 10.1f) == 91,
                "Prefer a visible in-range enemy over a closer rumor");
        Require(GuardCombat::SelectTarget(guard, {}, 11) == 0, "A stale visibility flag never permits firing");
        guard.BeginObservation(10.2f);
        Require(GuardCombat::SelectTarget(guard, {}, 10.2f) == 0, "Losing line of sight stops firing");
        guard.Observe(1, 91, CharacterKind::Zombie, "Dead", {5, 0}, 11, false);
        Require(GuardCombat::SelectTarget(guard, {}, 11) == 0, "A dead target is not selected");
    }

    void CheckGuardDuty()
    {
        CharacterAwareness memory({8, 2.2f, 90, true});
        NpcBehavior guard(NpcRole::Guard, 0, MakeVillageRoutine(NpcRole::Guard, 0));
        memory.Observe(1, 90, CharacterKind::Zombie, "Enemy", {12, 0}, 1);
        guard.Decide({9, 0}, memory, 1.1f);
        Require(guard.Activity() == NpcActivity::Attacking && guard.AttackTarget() == 90 && !guard.WantsMove(),
                "The guard stops and fires when an enemy is visible in range");
        guard.Decide({9, 0}, memory, 1.1f, false, true);
        Require(guard.Activity() == NpcActivity::Resupplying && guard.AttackTarget() == 0 &&
                    Length(guard.Destination()) < .01f,
                "Low ammunition sends the guard to the home supply meeting point");
        CharacterAwareness empty;
        Require(!guard.AcceptSupport(0, 2, 182, 2), "Own village requests are not foreign missions");
        Require(!guard.AcceptSupport(1, 0, 20, 2), "Do not depart on nearly expired requests");
        Require(guard.AcceptSupport(1, 2, 182, 2), "A fresh received request can start a mission");
        guard.Decide({}, empty, 3);
        Require(guard.Activity() == NpcActivity::Supporting && guard.SupportVillage() == 1,
                "The guard actually travels to the requested village");
        Vec2 remote = VillageLayout::Villages()[1].center;
        guard.Decide(remote, empty, 40);
        guard.Decide(remote, empty, 71);
        Require(guard.Activity() == NpcActivity::Returning && guard.SupportVillage() == -1,
                "After local support time the guard returns home");
        guard.Decide({}, empty, 72);
        Require(!guard.AcceptSupport(1, 2, 182, 72), "Repeated gossip cannot restart the same mission");
    }

    void CheckCourierLeavesPlayer()
    {
        NpcBehavior courier(NpcRole::Courier, 0, MakeVillageRoutine(NpcRole::Courier, 0));
        CharacterAwareness knowledge;
        bool departed = false;
        for (int second = 0; second <= 30; ++second)
        {
            knowledge.Observe(1, 2, CharacterKind::Player, "Stationary visitor", {}, static_cast<float>(second));
            courier.Decide({}, knowledge, static_cast<float>(second));
            departed = departed || courier.WantsMove();
        }
        Require(departed, "A stationary player at the plaza cannot trap couriers in endless greetings");
    }

    void CheckSupplyConservation()
    {
        VillageInteraction a(NpcRole::Administrator, 0), b(NpcRole::Administrator, 1);
        VillageInteraction courier(NpcRole::Courier, 0), guard(NpcRole::Guard, 0), engineer(NpcRole::Engineer, 0);
        Require(a.Meet(courier) && a.Stock() == 15 && courier.Cargo() == 3, "Loading deducts actual village stock");
        for (int i = 0; i < 10; ++i)
        {
            a.Meet(courier);
        }
        Require(a.Stock() == 15 && courier.Deliveries() == 0, "Repeated meetings at the origin do not duplicate cargo");
        b.Meet(courier);
        Require(courier.Deliveries() == 1 && b.ReceivedSupplies() == 3 && courier.CargoOrigin() == 1,
                "A foreign meeting delivers goods and loads the next shipment");
        Require(a.Stock() + b.Stock() + courier.Cargo() == 36, "Trade conserves supplies");
        VillageInteraction depleted(NpcRole::Administrator, 2), localGuard(NpcRole::Guard, 2);
        for (int refill = 0; refill < 18; ++refill)
        {
            for (int round = 0; round < 14; ++round)
            {
                localGuard.ConsumeRound();
            }
            depleted.Meet(localGuard);
        }
        depleted.Meet(courier);
        Require(depleted.Stock() == 3 && courier.Cargo() == 0,
                "A depleted village keeps the delivery instead of immediately exporting it again");
        for (int i = 0; i < 14; ++i)
        {
            Require(guard.ConsumeRound(), "Loaded ammunition can be fired");
        }
        a.Meet(guard);
        Require(guard.Ammo() == 18 && a.Stock() == 14, "A resupply consumes one real stock unit");
        engineer.Work(20, false);
        Require(engineer.Cargo() == 0, "Idle engineers do not produce supplies");
        engineer.Work(20, true);
        engineer.Meet(a);
        Require(engineer.Cargo() == 0 && a.Stock() == 15, "Working engineers deliver repaired supplies on contact");
        for (int i = 0; i < 18; ++i)
        {
            guard.ConsumeRound();
        }
        Require(!guard.ConsumeRound() && guard.Ammo() == 0, "Ammunition never becomes negative");
    }

    void CheckRequestsAndPhysicalContacts()
    {
        CharacterAwareness sourceMemory, listenerMemory;
        VillageInteraction source(NpcRole::Guard, 0), courier(NpcRole::Courier, 0), listener(NpcRole::Guard, 1);
        source.ObserveThreats(1, sourceMemory, 10);
        Require(!source.KnownRequests()[0].Valid(10), "No omniscient threat requests");
        sourceMemory.Observe(1, 90, CharacterKind::Zombie, "A", {12, 0}, 10);
        sourceMemory.Observe(1, 91, CharacterKind::Zombie, "B", {13, 0}, 10);
        source.ObserveThreats(1, sourceMemory, 10);
        courier.Receive(source.KnownRequests(), 1, 11);
        listener.Receive(courier.KnownRequests(), 2, 12);
        auto request = listener.KnownRequests()[0];
        Require(request.Valid(12) && request.issuedAt == 10 && request.expiresAt == 190 && request.hops == 2,
                "Delivery preserves the original request time and expiry");
        listener.Receive(courier.KnownRequests(), 2, 100);
        Require(listener.KnownRequests()[0].issuedAt == 10 && !listener.KnownRequests()[0].Valid(190),
                "Repeated delivery never refreshes a request");
        source.ObserveThreats(1, sourceMemory, 100);
        Require(source.KnownRequests()[0].issuedAt == 10, "Old sightings do not renew a request");

        ContactSystem contacts;
        std::vector<ContactBody> bodies = {{1, CharacterKind::Survivor, "A", {}, &sourceMemory},
                                           {2, CharacterKind::Survivor, "B", {20, 0}, &listenerMemory}};
        int meetings = 0;
        auto record = [&](ActorId, ActorId)
        {
            ++meetings;
        };
        auto open = [](Vec2, Vec2)
        {
            return true;
        };
        auto wall = [](Vec2, Vec2)
        {
            return false;
        };
        contacts.Update(bodies, 200, open, record);
        bodies[1].position = {1, 0};
        contacts.Update(bodies, 201, wall, record);
        Require(meetings == 0, "Distance and walls prevent both gossip and supply meetings");
        contacts.Update(bodies, 202, open, record);
        contacts.Update(bodies, 202.2f, open, record);
        Require(meetings == 1, "A physical conversation triggers one exchange with a cooldown");
    }
}

int main()
{
    try
    {
        CheckFiringKnowledge();
        CheckGuardDuty();
        CheckCourierLeavesPlayer();
        CheckSupplyConservation();
        VillageInteraction administrator(NpcRole::Administrator, 0);
        for (int i = 0; i < 50; ++i)
        {
            administrator.ReceivePlayerSupplies();
        }
        Require(administrator.Stock() == 36 && administrator.ReceivedSupplies() == 18,
                "Player donations respect the same warehouse capacity as NPC trade");
        VillageInteraction engineer(NpcRole::Engineer, 0);
        engineer.Work(20, true);
        engineer.Meet(administrator);
        Require(engineer.Cargo() == 1 && administrator.Stock() == 36,
                "A full warehouse cannot create negative transfers");
        CheckRequestsAndPhysicalContacts();
        std::cout << "PASS: guard knowledge, ammunition, support missions, physical trade and request expiry\n";
        return 0;
    }
    catch (const std::exception& error)
    {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
