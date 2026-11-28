#pragma once
#include "ExpeditionProgress.h"
#include "PlayerProgress.h"
#include "WorldLayout.h"
#include <set>

// 캐릭터/의뢰/고정 보급품을 맵 시드에 묶어 보존한다. NPC와 몬스터 시뮬레이션은 새로 시작한다.
struct ExpeditionSave
{
    uint32_t seed = 0;
    PlayerProgress growth;
    ExpeditionProgress expedition;
    Vec2 position;
    float health = 100, worldTime = 0, travelled = 0;
    int kills = 0, pickups = 0;
    std::set<int> collected;

    std::vector<unsigned char> Encode() const
    {
        RuntimeCache::Writer writer;
        writer.Put(seed);
        writer.Put(growth.TotalExperience());
        for (int i = 0; i < 3; ++i)
        {
            writer.Put(growth.Rank(static_cast<PlayerProgress::Stat>(i)));
        }
        expedition.Write(writer);
        writer.Put(position.x);
        writer.Put(position.y);
        writer.Put(health);
        writer.Put(worldTime);
        writer.Put(travelled);
        writer.Put(kills);
        writer.Put(pickups);
        writer.Put(static_cast<int>(collected.size()));
        for (int key : collected)
        {
            writer.Put(key);
        }
        return writer.bytes;
    }
    bool Decode(const std::vector<unsigned char>& bytes, uint32_t expectedSeed)
    {
        RuntimeCache::Reader reader(bytes);
        ExpeditionSave restored;
        int total = 0, attack = 0, vitality = 0, mobility = 0, count = 0;
        if (!reader.Get(restored.seed) || restored.seed != expectedSeed || !reader.Get(total) ||
            !reader.Get(attack) || !reader.Get(vitality) || !reader.Get(mobility) ||
            !restored.growth.Restore(total, attack, vitality, mobility) || !restored.expedition.Read(reader) ||
            !reader.Get(restored.position.x) || !reader.Get(restored.position.y) || !reader.Get(restored.health) ||
            !reader.Get(restored.worldTime) || !reader.Get(restored.travelled) || !reader.Get(restored.kills) ||
            !reader.Get(restored.pickups) || !reader.Get(count))
        {
            return false;
        }
        if (!std::isfinite(restored.position.x) || !std::isfinite(restored.position.y) ||
            std::abs(restored.position.x) > WorldLayout::Half || std::abs(restored.position.y) > WorldLayout::Half ||
            !std::isfinite(restored.health) || restored.health < 0 || restored.health > restored.growth.MaxHealth() ||
            !std::isfinite(restored.worldTime) || restored.worldTime < 0 || restored.worldTime > 100000000 ||
            !std::isfinite(restored.travelled) || restored.travelled < 0 || restored.travelled > 1e12f ||
            restored.kills < 0 || restored.kills > 100000000 || restored.pickups < 0 || restored.pickups > 100000000 ||
            count < 0 || count > WorldLayout::Count * 2)
        {
            return false;
        }
        for (int i = 0; i < count; ++i)
        {
            int key = 0;
            if (!reader.Get(key) || key < 0 || key >= WorldLayout::Count * 2 || !restored.collected.insert(key).second)
            {
                return false;
            }
        }
        if (!reader.Done())
        {
            return false;
        }
        *this = restored;
        return true;
    }
};
