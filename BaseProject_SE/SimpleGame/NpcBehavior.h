#pragma once
#include "CharacterAwareness.h"
#include "VillageLayout.h"

enum class NpcRole
{
    Administrator,
    Guard,
    Medic,
    Engineer,
    Courier
};

enum class NpcActivity
{
    Moving,
    Inspecting,
    Patrolling,
    Treating,
    Repairing,
    Delivering,
    Resting,
    Greeting,
    Cautious,
    Retreating,
    Defending,
    Attacking,
    Resupplying,
    Supporting,
    Returning
};

struct RoutineStop
{
    Vec2 position;
    NpcActivity activity;
    float duration;
};

std::vector<RoutineStop> MakeVillageRoutine(NpcRole role, int village);

// 월드의 실시간 캐릭터 목록을 받지 않는다. 자신의 관측과 사전 지정된 생활 동선만 사용한다.
class NpcBehavior
{
public:
    NpcBehavior(NpcRole role, int village, std::vector<RoutineStop> routine);
    void Decide(Vec2 position, const CharacterAwareness& awareness, float now, bool visitorNeedsCare = false,
                bool needsSupplies = false);
    bool AcceptSupport(int destinationVillage, float issuedAt, float expiresAt, float now);
    int SupportVillage() const;
    ActorId AttackTarget() const;
    const char* RoleName() const;
    const char* ActivityName() const;
    NpcRole Role() const;
    int Village() const;
    Vec2 Destination() const;
    bool WantsMove() const;
    float MoveSpeed() const;
    NpcActivity Activity() const;
    const std::vector<RoutineStop>& Routine() const;

private:
    NpcRole role;
    int village;
    std::vector<RoutineStop> routine;
    size_t stop = 0;
    float waitUntil = 0;
    float greetingUntil = 0, nextGreeting = 0;
    bool arrived = false, wantsMove = false;
    Vec2 destination;
    NpcActivity activity = NpcActivity::Moving;
    ActorId attackTarget = 0;
    int supportVillage = -1;
    float supportUntil = 0, supportStayUntil = 0;
    bool returningHome = false;
    std::array<float, VillageLayout::Count> acceptedRequests{};
};
