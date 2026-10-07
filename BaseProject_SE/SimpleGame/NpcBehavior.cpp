#include "stdafx.h"
#include "NpcBehavior.h"
#include "VillageLayout.h"
#include <utility>

std::vector<RoutineStop> MakeVillageRoutine(NpcRole role, int village)
{
    Vec2 c = VillageLayout::Villages()[village].center;
    float pause = static_cast<float>(village);
    switch (role)
    {
    case NpcRole::Administrator:
        return {{c + Vec2(-2, 0), NpcActivity::Inspecting, 8 + pause},
                {c + Vec2(-6, -4), NpcActivity::Inspecting, 6},
                {c + Vec2(2, 0), NpcActivity::Inspecting, 8},
                {c + Vec2(0, 2), NpcActivity::Resting, 5}};
    case NpcRole::Guard:
        return {{c + Vec2(0, -9), NpcActivity::Patrolling, 2 + pause},
                {c + Vec2(9, 0), NpcActivity::Patrolling, 3},
                {c + Vec2(0, 9), NpcActivity::Patrolling, 2},
                {c + Vec2(-9, 0), NpcActivity::Patrolling, 3}};
    case NpcRole::Medic:
        return {{c + Vec2(-6, 8), NpcActivity::Treating, 10 + pause},
                {c + Vec2(-2, 1), NpcActivity::Treating, 6},
                {c + Vec2(2, 2), NpcActivity::Resting, 4}};
    case NpcRole::Engineer:
        return {{c + Vec2(6, -4), NpcActivity::Repairing, 12 + pause},
                {c + Vec2(2, -2), NpcActivity::Repairing, 8},
                {c + Vec2(6, 8), NpcActivity::Repairing, 10},
                {c + Vec2(-1, 1), NpcActivity::Resting, 5}};
    case NpcRole::Courier:
    {
        Vec2 other = VillageLayout::Villages()[(village + 1) % VillageLayout::Count].center;
        return {{c + Vec2(-2, 1), NpcActivity::Delivering, 6 + pause},
                {other + Vec2(-2, 1), NpcActivity::Delivering, 8},
                {other + Vec2(2, 2), NpcActivity::Resting, 4}};
    }
    }
    return {};
}

NpcBehavior::NpcBehavior(NpcRole role, int village, std::vector<RoutineStop> routine)
    : role(role), village(village), routine(std::move(routine))
{
}

void NpcBehavior::Decide(Vec2 position, const CharacterAwareness& awareness, float now, bool visitorNeedsCare)
{
    Vec2 refuge = VillageLayout::Villages()[village].center;
    if (role == NpcRole::Courier)
    {
        Vec2 destinationVillage = VillageLayout::Villages()[(village + 1) % VillageLayout::Count].center;
        if (Length(position - destinationVillage) < Length(position - refuge))
        {
            refuge = destinationVillage;
        }
    }
    bool returning = activity == NpcActivity::Retreating && Length(position - refuge) > 1;
    wantsMove = false;
    const auto* danger = awareness.Nearest(CharacterKind::Zombie, position, now);
    if (danger && role == NpcRole::Guard && now - danger->observedAt < 10 && Length(danger->position - refuge) < 14)
    {
        Vec2 direction = danger->position - refuge;
        destination = refuge + (std::abs(direction.x) > std::abs(direction.y) ? Vec2(direction.x < 0 ? -8.f : 8.f, 0)
                                                                              : Vec2(0, direction.y < 0 ? -8.f : 8.f));
        activity = NpcActivity::Defending;
        wantsMove = Length(destination - position) > .3f;
        arrived = false;
        return;
    }
    if (danger && role != NpcRole::Guard && (Length(danger->position - position) < 4.5f || returning))
    {
        activity = NpcActivity::Retreating;
        destination = refuge;
        wantsMove = Length(position - refuge) > 1;
        arrived = false;
        return;
    }
    if (danger && role != NpcRole::Guard && Length(danger->position - position) < 6)
    {
        activity = NpcActivity::Cautious;
        return;
    }
    const auto* visitor = awareness.Nearest(CharacterKind::Player, position, now);
    if (visitor && visitor->visible)
    {
        float distance = Length(visitor->position - position);
        if (role == NpcRole::Medic && visitorNeedsCare && distance < 5)
        {
            activity = NpcActivity::Treating;
            destination = visitor->position;
            wantsMove = distance > 1.25f;
            arrived = false;
            return;
        }
        if (distance < 1.6f && activity != NpcActivity::Defending)
        {
            activity = NpcActivity::Greeting;
            return;
        }
    }
    if (routine.empty())
    {
        activity = NpcActivity::Resting;
        return;
    }
    const RoutineStop& next = routine[stop];
    destination = next.position;
    if (Length(destination - position) > .25f)
    {
        arrived = false;
        wantsMove = true;
        activity = role == NpcRole::Guard           ? NpcActivity::Patrolling
                   : role == NpcRole::Courier       ? NpcActivity::Delivering
                   : role == NpcRole::Administrator ? NpcActivity::Inspecting
                                                    : NpcActivity::Moving;
        return;
    }
    activity = next.activity;
    if (!arrived)
    {
        arrived = true;
        waitUntil = now + next.duration;
    }
    if (now >= waitUntil)
    {
        stop = (stop + 1) % routine.size();
        arrived = false;
    }
}

const char* NpcBehavior::RoleName() const
{
    const char* names[] = {"최고관리자", "경비병", "의무병", "정비공", "연락원"};
    return names[static_cast<int>(role)];
}

const char* NpcBehavior::ActivityName() const
{
    const char* names[] = {"이동", "시찰", "순찰", "치료", "정비",     "소식 운반",
                           "휴식", "인사", "경계", "피신", "입구 경계"};
    return names[static_cast<int>(activity)];
}

NpcRole NpcBehavior::Role() const
{
    return role;
}
int NpcBehavior::Village() const
{
    return village;
}
Vec2 NpcBehavior::Destination() const
{
    return destination;
}
bool NpcBehavior::WantsMove() const
{
    return wantsMove;
}
float NpcBehavior::MoveSpeed() const
{
    if (activity == NpcActivity::Retreating)
    {
        return 78;
    }
    return (role == NpcRole::Courier ? 58.f : role == NpcRole::Guard ? 46.f : 32.f) + village * 2;
}
NpcActivity NpcBehavior::Activity() const
{
    return activity;
}
const std::vector<RoutineStop>& NpcBehavior::Routine() const
{
    return routine;
}
