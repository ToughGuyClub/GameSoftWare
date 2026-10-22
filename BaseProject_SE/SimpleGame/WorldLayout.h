#pragma once
#include "Isometric.h"
#include "VillageLayout.h"
#include <array>
#include <vector>

class WorldLayout
{
public:
    static constexpr int Half = 82;
    static constexpr int Side = Half * 2 + 1;
    static constexpr int Count = Side * Side;
    static constexpr int ChunkSize = 8;
    static constexpr int ChunkSide = (Side + ChunkSize - 1) / ChunkSize;
    static constexpr int ChunkCount = ChunkSide * ChunkSide;
    static constexpr uint32_t CacheVersion = 3;
    enum Tile : unsigned char
    {
        Ground,
        Wall,
        Rubble,
        Water,
        Road,
        Building
    };

    void Initialize(bool fresh);
    void Generate(uint32_t newSeed);
    bool Validate() const;
    bool CanStand(Vec2 p, float radius) const;
    bool ClearSight(Vec2 from, Vec2 to) const;
    bool Blocked(int x, int y) const;
    unsigned char At(int x, int y) const;
    void Distances(Vec2 target, std::vector<int>& distances, bool avoidRefuges = false) const;
    static int Index(int x, int y)
    {
        return (y + Half) * Side + x + Half;
    }
    static Vec2 Position(int index)
    {
        return {static_cast<float>(index % Side - Half), static_cast<float>(index / Side - Half)};
    }
    uint32_t Seed() const
    {
        return seed;
    }
    bool LoadedFromCache() const
    {
        return loaded;
    }
    bool CacheSaved() const
    {
        return saved;
    }

private:
    uint32_t seed = 1;
    std::array<unsigned char, Count> tiles{};
    bool loaded = false, saved = false;
    bool Load();
    bool Save() const;
    void ConnectGround();
    void PlaceVillages();
};
