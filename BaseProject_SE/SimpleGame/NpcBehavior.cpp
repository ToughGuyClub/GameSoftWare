#include "stdafx.h"
#include "NpcBehavior.h"
#include "VillageLayout.h"
#include "GuardCombat.h"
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
                {c, NpcActivity::Resting, 8}};
    case NpcRole::Courier:
    {
        std::vector<RoutineStop> route;
        for (int offset = 0; offset < VillageLayout::Count; ++offset)
        {
            route.push_back({VillageLayout::Villages()[(village + offset) % VillageLayout::Count].center,
                             NpcActivity::Delivering, 16 + pause});
        }
        return route;
    }
    }
    return {};
}

NpcBehavior::NpcBehavior(NpcRole role, int village, std::vector<RoutineStop> routine)
    : role(role), village(village), routine(std::move(routine))
{
    acceptedRequests.fill(-1);
}

void NpcBehavior::Decide(Vec2 position, const CharacterAwareness& awareness, float now, bool visitorNeedsCare,
                         bool needsSupplies)
{
    Vec2 refuge = VillageLayout::Villages()[village].center;
    if (role == NpcRole::Courier)
    {
        for (const auto& knownVillage : VillageLayout::Villages())
        {
            if (Length(position - knownVillage.center) < Length(position - refuge))
            {
                refuge = knownVillage.center;
            }
        }
    }
    bool returning = activity == NpcActivity::Retreating && Length(position - refuge) > 1;
    wantsMove = false;
    attackTarget = 0;
    const auto* danger = awareness.Nearest(CharacterKind::Zombie, position, now);
    if (role == NpcRole::Guard)
    {
        if (supportVillage >= 0)
        {
            if (Length(position - VillageLayout::Villages()[supportVillage].center) < 11 && supportStayUntil == 0)
            {
                supportStayUntil = (std::min)(supportUntil, now + 30);
            }
            if (now >= supportUntil || (supportStayUntil > 0 && now >= supportStayUntil))
            {
                supportVillage = -1;
                returningHome = true;
            }
        }
        if (needsSupplies)
        {
            destination = refuge;
            activity = NpcActivity::Resupplying;
            wantsMove = Length(position - destination) > .5f;
            arrived = false;
            return;
        }
        attackTarget = GuardCombat::SelectTarget(awareness, position, now);
        if (attackTarget)
        {
            activity = NpcActivity::Attacking;
            destination = position;
            arrived = false;
            return;
        }
        // 직접 목격한 근거리 적에게 접근한다. 소문 위치에 즉시 사격하지 않는다.
        if (danger && danger->visible && now - danger->observedAt <= .4f &&
            Length(danger->position - position) <= awareness.Profile().sightRadius &&
            (supportVillage >= 0 || returningHome || Length(danger->position - refuge) < 16))
        {
            destination = danger->position;
            activity = NpcActivity::Defending;
            wantsMove = Length(destination - position) > GuardCombat::Range - .5f;
            arrived = false;
            return;
        }
    }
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
    if (role == NpcRole::Guard && supportVillage >= 0)
    {
        Vec2 center = VillageLayout::Villages()[supportVillage].center;
        if (danger && now - danger->observedAt < 15 && Length(danger->position - center) < 16)
        {
            Vec2 direction = danger->position - center;
            destination =
                center + (std::abs(direction.x) > std::abs(direction.y) ? Vec2(direction.x < 0 ? -8.f : 8.f, 0)
                                                                        : Vec2(0, direction.y < 0 ? -8.f : 8.f));
        }
        else
        {
            // 현장에 도착한 뒤 네 입구를 짧게 순찰하고 임무 시간이 끝나면 복귀한다.
            const Vec2 gates[] = {{0, -8}, {8, 0}, {0, 8}, {-8, 0}};
            destination = supportStayUntil > 0 ? center + gates[static_cast<int>(now / 8) % 4] : center;
        }
        activity = NpcActivity::Supporting;
        wantsMove = Length(position - destination) > .3f;
        arrived = false;
        return;
    }
    if (role == NpcRole::Guard && returningHome)
    {
        returningHome = Length(position - refuge) > 3;
        if (returningHome)
        {
            activity = NpcActivity::Returning;
            destination = refuge;
            wantsMove = true;
            arrived = false;
            return;
        }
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
            // 광장에서 플레이어가 서 있어도 연락원과 작업자의 일과가 영구 정지하지 않는다.
            if (now >= nextGreeting)
            {
                greetingUntil = now + 1;
                nextGreeting = now + 12;
            }
            if (now < greetingUntil)
            {
                activity = NpcActivity::Greeting;
                return;
            }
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
    const char* names[] = {"이동", "시찰", "순찰",      "치료", "정비",   "마을 교역", "휴식",     "인사",
                           "경계", "피신", "입구 경계", "사격", "재보급", "마을 지원", "지원 복귀"};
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
    if (activity == NpcActivity::Supporting || activity == NpcActivity::Returning ||
        activity == NpcActivity::Resupplying)
    {
        return 70;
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

bool NpcBehavior::AcceptSupport(int destinationVillage, float issuedAt, float expiresAt, float now)
{
    if (role != NpcRole::Guard || supportVillage >= 0 || returningHome || destinationVillage < 0 ||
        destinationVillage >= VillageLayout::Count || destinationVillage == village || issuedAt > now ||
        expiresAt - now < 30 || acceptedRequests[destinationVillage] >= issuedAt)
    {
        return false;
    }
    acceptedRequests[destinationVillage] = issuedAt;
    supportVillage = destinationVillage;
    supportUntil = (std::min)(expiresAt, now + 150);
    supportStayUntil = 0;
    arrived = false;
    return true;
}

int NpcBehavior::SupportVillage() const
{
    return supportVillage;
}

ActorId NpcBehavior::AttackTarget() const
{
    return attackTarget;
}
