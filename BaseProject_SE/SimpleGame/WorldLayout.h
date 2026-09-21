#pragma once
#include "Isometric.h"
#include <array>
#include <vector>

class WorldLayout
{
public:
    static constexpr int Half = 25;
    static constexpr int Side = Half * 2 + 1;
    static constexpr int Count = Side * Side;
    enum Tile : unsigned char
    {
        Ground,
        Wall,
        Rubble,
        Water
    };

    void Initialize(bool fresh);
    void Generate(uint32_t newSeed);
    bool Validate() const;
    bool CanStand(Vec2 p, float radius) const;
    bool Blocked(int x, int y) const;
    unsigned char At(int x, int y) const;
    void Distances(Vec2 target, std::vector<int>& distances) const;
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
};
