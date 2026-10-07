// 별도 CPU 테스트. 게임/GL 창을 생성하지 않으며 실제 캐시 파일에도 쓰지 않는다.
#include "PlayerProgress.h"
#include "WorldLayout.h"
#include "RuntimeCache.h"
#include <iostream>
#include <limits>
#include <stdexcept>

namespace
{
    std::vector<unsigned char> saved;
    uint32_t savedVersion = 0;
    void Require(bool condition, const char* message)
    {
        if (!condition)
        {
            throw std::runtime_error(message);
        }
    }
}

// 이 테스트 실행 파일에서는 디스크 대신 메모리 저장소를 연결한다.
bool RuntimeCache::Load(const wchar_t*, uint32_t version, std::vector<unsigned char>& bytes)
{
    bytes = saved;
    return !saved.empty() && version == savedVersion;
}

bool RuntimeCache::Save(const wchar_t*, uint32_t version, const std::vector<unsigned char>& bytes)
{
    saved = bytes;
    savedVersion = version;
    return true;
}

void CheckProgress()
{
    PlayerProgress p;
    Require(!p.Allocate(PlayerProgress::Stat::Attack), "Cannot spend points before earning them");
    Require(p.AddExperience(-1) == 0 && p.Experience() == 0, "Negative XP rejected");
    Require(p.AddExperience(59) == 0 && p.Level() == 1, "XP below threshold");
    Require(p.AddExperience(1) == 1 && p.Level() == 2 && p.AvailablePoints() == 3, "Exact level threshold");
    Require(p.Damage() == 10 && p.MaxHealth() == 100 && p.MoveSpeed() == 145, "No automatic stat growth");
    Require(p.AddExperience(110) == 1 && p.Level() == 3 && p.Experience() == 10, "Carry remaining XP");
    Require(p.TotalExperience() == 170 && p.AvailablePoints() == 6, "Cumulative experience and points");
    Require(!p.Allocate(static_cast<PlayerProgress::Stat>(99)), "Invalid stat rejected");
    for (int i = 0; i < 6; ++i)
    {
        Require(p.Allocate(static_cast<PlayerProgress::Stat>(i % 3)), "Spend earned point");
    }
    Require(p.Damage() == 16 && p.MaxHealth() == 140 && p.MoveSpeed() == 159, "Allocated points affect stats");
    Require(p.SpentPoints() == 6 && !p.Allocate(PlayerProgress::Stat::Attack), "No point overspending");
    PlayerProgress cap;
    Require(cap.AddExperience(100000) == 19 && cap.AtLevelCap(), "Multiple levels in one reward and cap");
    Require(cap.AvailablePoints() == 57 && cap.AddExperience(20) == 0, "Level cap cannot farm extra points");
}

void CheckWorld(uint32_t seed)
{
    WorldLayout world, repeat;
    world.Generate(seed);
    repeat.Generate(seed);
    Require(world.Validate(), "Generated map invariant failed");
    Require(world.CanStand({0, 0}, .26f), "Spawn clearance");
    Require(!world.CanStand({static_cast<float>(WorldLayout::Half + 1), 0}, .22f), "World boundary enforced");
    Require(WorldLayout::Count >= 4 * 51 * 51, "Expanded map has at least four times the old area");
    Require(WorldLayout::ChunkSide * WorldLayout::ChunkSize >= WorldLayout::Side, "Terrain chunks cover every tile");
    Require(!world.CanStand({0, 0}, std::numeric_limits<float>::quiet_NaN()), "Invalid radius rejected");
    // 생성을 검증하는 BFS와 별개로, 실제 충돌 함수를 사용하여 경로를 탐색한다.
    std::vector<unsigned char> visited(WorldLayout::Count, 0);
    std::vector<int> queue{WorldLayout::Index(0, 0)};
    visited[queue.front()] = 1;
    const Vec2 steps[] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
    for (size_t head = 0; head < queue.size(); ++head)
    {
        Vec2 p = WorldLayout::Position(queue[head]);
        for (Vec2 step : steps)
        {
            Vec2 target = p + step;
            if (!world.CanStand(target, .26f))
            {
                continue;
            }
            int index = WorldLayout::Index(static_cast<int>(target.x), static_cast<int>(target.y));
            if (visited[index])
            {
                continue;
            }
            bool clear = true;
            for (int sample = 1; sample <= 10; ++sample)
            {
                if (!world.CanStand(p + step * (sample / 10.f), .26f))
                {
                    clear = false;
                    break;
                }
            }
            if (clear)
            {
                visited[index] = 1;
                queue.push_back(index);
            }
        }
    }
    for (int i = 0; i < WorldLayout::Count; ++i)
    {
        Vec2 p = WorldLayout::Position(i);
        int x = static_cast<int>(p.x), y = static_cast<int>(p.y);
        Require(world.At(x, y) == repeat.At(x, y), "Same seed must reproduce same layout");
        if (!world.Blocked(x, y))
        {
            Require(visited[i] != 0, "Walkable tile is unreachable with actor radius");
        }
        else
        {
            Require(!world.CanStand(p, .22f), "Solid tile must collide");
        }
    }
    for (const auto& village : VillageLayout::Villages())
    {
        Require(visited[WorldLayout::Index(static_cast<int>(village.center.x), static_cast<int>(village.center.y))],
                "Every village is reachable from the start");
        for (Vec2 offset : VillageLayout::HouseOffsets())
        {
            Vec2 house = village.center + offset;
            for (int y = -1; y <= 1; ++y)
            {
                for (int x = -1; x <= 1; ++x)
                {
                    Require(world.At(static_cast<int>(house.x) + x, static_cast<int>(house.y) + y) ==
                                WorldLayout::Building,
                            "Connectivity repair must preserve solid building footprints");
                }
            }
            Require(world.CanStand(house + Vec2(0, 2), .3f), "Each building has a reachable front approach");
        }
    }
    std::vector<int> monsterPaths;
    world.Distances({8, 0}, monsterPaths, true);
    Require(monsterPaths[WorldLayout::Index(0, 0)] < 0, "Monster routes do not cross the protected plaza");
    Require(monsterPaths[WorldLayout::Index(-8, 0)] > 16,
            "Monsters can route around a refuge instead of getting stuck");
}

void CheckSight()
{
    RuntimeCache::Writer fixture;
    fixture.Put(static_cast<uint32_t>(WorldLayout::Side));
    fixture.Put(uint32_t{123});
    for (int i = 0; i < WorldLayout::Count; ++i)
    {
        Vec2 p = WorldLayout::Position(i);
        unsigned char tile = WorldLayout::Ground;
        for (const auto& village : VillageLayout::Villages())
        {
            for (Vec2 offset : VillageLayout::HouseOffsets())
            {
                Vec2 delta = p - village.center - offset;
                if (std::abs(delta.x) <= 1 && std::abs(delta.y) <= 1)
                {
                    tile = WorldLayout::Building;
                }
            }
        }
        if ((p.x == 8 && p.y == 0) || (p.x == 9 && p.y == 1))
        {
            tile = WorldLayout::Wall;
        }
        if (p.x == 8 && p.y == -2)
        {
            tile = WorldLayout::Rubble;
        }
        fixture.Put(tile);
    }
    saved = fixture.bytes;
    savedVersion = WorldLayout::CacheVersion;
    WorldLayout world;
    world.Initialize(false);
    Require(world.LoadedFromCache(), "Sight fixture must not regenerate");
    Require(world.ClearSight({0, 0}, {0, 0}), "Coincident open positions are visible");
    Require(world.ClearSight({-4, -4}, {4, 4}), "Open diagonal sight line");
    Require(world.ClearSight({0, 0}, {0, 4}) && world.ClearSight({0, 0}, {4, 0}), "Axis aligned sight lines");
    Require(!world.ClearSight({7, 0}, {10, 0}) && !world.ClearSight({8, -1}, {8, 2}), "Walls block sight");
    Require(!world.ClearSight({7, -2}, {9, -2}), "Solid rubble also blocks sight");
    Require(!world.ClearSight({8, 1}, {9, 0}) && !world.ClearSight({9, 0}, {8, 1}),
            "Sight cannot leak through a shared diagonal corner");
    Require(!world.ClearSight({0, 0}, {8, 0}) &&
                !world.ClearSight({0, 0}, {static_cast<float>(WorldLayout::Half + 1), 0}),
            "Blocked/outside endpoint");
    Require(!world.ClearSight({std::numeric_limits<float>::quiet_NaN(), 0}, {0, 0}), "Invalid coordinate rejected");
    for (int i = -10; i <= 10; ++i)
    {
        Vec2 from{-4.25f, static_cast<float>(i) + .2f};
        Vec2 to{12.1f, static_cast<float>(-i) - .15f};
        Require(world.ClearSight(from, to) == world.ClearSight(to, from), "Occlusion is symmetric");
    }
}

void CheckCacheRecovery()
{
    saved.clear();
    WorldLayout first;
    first.Initialize(false);
    Require(!first.LoadedFromCache() && first.CacheSaved(), "Missing cache creates and saves map");
    WorldLayout second;
    second.Initialize(false);
    Require(second.LoadedFromCache() && second.Seed() == first.Seed(), "Next launch reuses cached seed");
    savedVersion = 1;
    WorldLayout previousVillageSchema;
    previousVillageSchema.Initialize(false);
    Require(!previousVillageSchema.LoadedFromCache() && previousVillageSchema.Validate(),
            "Old map schema must regenerate");
    saved.resize(7);
    WorldLayout truncated;
    truncated.Initialize(false);
    Require(!truncated.LoadedFromCache() && truncated.Validate(), "Truncated cache regenerates map");
    RuntimeCache::Writer disconnected;
    disconnected.Put(static_cast<uint32_t>(WorldLayout::Side));
    disconnected.Put(uint32_t{123});
    for (int i = 0; i < WorldLayout::Count; ++i)
    {
        Vec2 p = WorldLayout::Position(i);
        unsigned char tile =
            (std::abs(p.x) <= 5 && std::abs(p.y) <= 5) || i == 0 ? WorldLayout::Ground : WorldLayout::Wall;
        disconnected.Put(tile);
    }
    saved = disconnected.bytes;
    WorldLayout invalid;
    invalid.Initialize(false);
    Require(!invalid.LoadedFromCache() && invalid.Validate(), "Disconnected cached map must be regenerated");
    savedVersion = 999;
    WorldLayout oldVersion;
    oldVersion.Initialize(false);
    Require(!oldVersion.LoadedFromCache() && oldVersion.Validate(), "Old schema rejected");
}

int main()
{
    try
    {
        CheckProgress();
        for (uint32_t seed = 0; seed < 100; ++seed)
        {
            CheckWorld(seed * 2654435761u);
        }
        CheckWorld(0xffffffffu);
        CheckSight();
        CheckCacheRecovery();
        std::cout
            << "PASS: growth, 101 map seeds, actor clearance, sight occlusion, deterministic generation, cache recovery\n";
        return 0;
    }
    catch (const std::exception& error)
    {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
