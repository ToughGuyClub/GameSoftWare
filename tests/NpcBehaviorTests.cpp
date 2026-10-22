// 별도 CPU 테스트: NpcBehavior.cpp, CharacterAwareness.cpp, WorldLayout.cpp와 연결한다.
#include "NpcBehavior.h"
#include "WorldLayout.h"
#include "RuntimeCache.h"
#include <algorithm>
#include <iostream>
#include <stdexcept>

bool RuntimeCache::Load(const wchar_t*, uint32_t, std::vector<unsigned char>&)
{
    return false;
}
bool RuntimeCache::Save(const wchar_t*, uint32_t, const std::vector<unsigned char>&)
{
    return true;
}

namespace
{
    void Require(bool value, const char* message)
    {
        if (!value)
        {
            throw std::runtime_error(message);
        }
    }

    void CheckRoutesAndWaiting()
    {
        WorldLayout world;
        world.Generate(8123);
        std::vector<int> paths;
        world.Distances({}, paths);
        int residents = 0, administrators = 0, couriers = 0;
        for (int village = 0; village < VillageLayout::Count; ++village)
        {
            for (int index = 0; index < VillageLayout::ResidentsPerVillage; ++index)
            {
                NpcRole role = index == 0 ? NpcRole::Administrator : static_cast<NpcRole>(1 + (index - 1) % 4);
                auto routine = MakeVillageRoutine(role, village);
                const int cohort = index == 0 ? 0 : (index - 1) / 4;
                std::rotate(routine.begin(), routine.begin() + cohort % routine.size(), routine.end());
                ++residents;
                administrators += role == NpcRole::Administrator;
                couriers += role == NpcRole::Courier;
                Require(routine.size() >= 3, "Every resident has a multi-stop routine");
                for (const auto& stop : routine)
                {
                    Require(world.CanStand(stop.position, .3f),
                            "A routine must never target a building or blocked tile");
                    Require(paths[WorldLayout::Index(static_cast<int>(stop.position.x),
                                                     static_cast<int>(stop.position.y))] >= 0,
                            "Every scheduled activity and courier destination is reachable");
                }
                if (role == NpcRole::Courier)
                {
                    Require(VillageLayout::VillageAt(routine[0].position) !=
                                VillageLayout::VillageAt(routine[1].position),
                            "Couriers actually move between villages");
                    bool visits[VillageLayout::Count]{};
                    for (const auto& stop : routine)
                    {
                        int destination = VillageLayout::VillageAt(stop.position);
                        if (destination >= 0)
                        {
                            visits[destination] = true;
                        }
                    }
                    for (bool visited : visits)
                    {
                        Require(visited, "Every courier has an actual stop in all five villages");
                    }
                }
                NpcBehavior behavior(role, village, routine);
                CharacterAwareness memory;
                behavior.Decide(routine[0].position, memory, 0);
                Require(!behavior.WantsMove() && behavior.Activity() == routine[0].activity,
                        "A task holds at its workplace");
                behavior.Decide(routine[0].position, memory, 1);
                Require(!behavior.WantsMove(), "Waiting time prevents constant restless movement");
                behavior.Decide(routine[0].position, memory, routine[0].duration + .1f);
                behavior.Decide(routine[0].position, memory, routine[0].duration + .2f);
                Require(behavior.WantsMove() && Length(behavior.Destination() - routine[1].position) < .01f,
                        "The resident resumes the next activity after the scheduled dwell");
            }
        }
        Require(residents == 100 && administrators == 5 && couriers == 20,
                "Five villages have twenty residents and one leader each");
    }

    void CheckLocalReactions()
    {
        int village = 3;
        Vec2 center = VillageLayout::Villages()[village].center;
        CharacterAwareness knowledge;
        knowledge.Observe(1, 90, CharacterKind::Zombie, "Threat", center + Vec2(12, 0), 0);
        NpcBehavior guard(NpcRole::Guard, village, MakeVillageRoutine(NpcRole::Guard, village));
        guard.Decide(center + Vec2(9, 0), knowledge, 1);
        Require(guard.Activity() == NpcActivity::Defending && Length(guard.Destination() - center - Vec2(8, 0)) < .01f,
                "A guard reacts at the entrance of its own village");
        NpcBehavior engineer(NpcRole::Engineer, village, MakeVillageRoutine(NpcRole::Engineer, village));
        engineer.Decide(center + Vec2(8, 0), knowledge, 1);
        Require(engineer.Activity() == NpcActivity::Retreating && Length(engineer.Destination() - center) < .01f,
                "A civilian flees to the local refuge, not world origin");
        CharacterAwareness uninformed;
        NpcBehavior otherGuard(NpcRole::Guard, village, MakeVillageRoutine(NpcRole::Guard, village));
        otherGuard.Decide(center + Vec2(9, 0), uninformed, 1);
        Require(otherGuard.Activity() != NpcActivity::Defending, "Unknown threats do not trigger a global alarm");
        knowledge.BeginObservation(91);
        guard.Decide(center + Vec2(9, 0), knowledge, 91);
        Require(guard.Activity() != NpcActivity::Defending, "Expired sightings do not lock the guard in alert forever");
        NpcBehavior medic(NpcRole::Medic, village, MakeVillageRoutine(NpcRole::Medic, village));
        medic.Decide(center, uninformed, 0, true);
        Require(medic.Activity() != NpcActivity::Treating, "No remote patient detection from health alone");
        uninformed.Observe(1, 2, CharacterKind::Player, "Patient", center + Vec2(0, 2), 1);
        medic.Decide(center, uninformed, 1, true);
        Require(medic.Activity() == NpcActivity::Treating && medic.WantsMove(),
                "A visible injured visitor receives aid");
        uninformed.BeginObservation(2);
        medic.Decide(center, uninformed, 2, true);
        Require(medic.Activity() != NpcActivity::Treating, "A stale rumor does not reveal a patient's current health");
    }
}

int main()
{
    try
    {
        CheckRoutesAndWaiting();
        CheckLocalReactions();
        std::cout << "PASS: resident routines, reachable workplaces, local guards/refuges, perceived patient care\n";
        return 0;
    }
    catch (const std::exception& error)
    {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
