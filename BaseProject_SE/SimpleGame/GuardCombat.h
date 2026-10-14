#pragma once
#include "CharacterAwareness.h"

namespace GuardCombat
{
    constexpr float Range = 6.5f;
    constexpr float ShotInterval = .7f;
    constexpr float Damage = 14;

    // 사격 후보는 현재 직접 보이는 개인 기억에서만 고른다. 소문으로는 발사하지 않는다.
    inline ActorId SelectTarget(const CharacterAwareness& awareness, Vec2 position, float now)
    {
        ActorId target = 0;
        float best = Range;
        for (const auto& memory : awareness.Memories())
        {
            float distance = Length(memory.position - position);
            if (memory.kind == CharacterKind::Zombie && memory.alive && memory.visible &&
                memory.Confidence(now) >= .15f && now >= memory.observedAt && now - memory.observedAt <= .4f &&
                distance <= best)
            {
                best = distance;
                target = memory.subject;
            }
        }
        return target;
    }
}
