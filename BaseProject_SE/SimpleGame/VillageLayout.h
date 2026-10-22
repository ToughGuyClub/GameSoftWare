#pragma once
#include "Isometric.h"
#include <array>

struct VillageDefinition
{
    const char* name;
    Vec2 center;
};

namespace VillageLayout
{
    constexpr int Count = 5;
    constexpr int ResidentsPerVillage = 20;
    constexpr int Extent = 10;
    constexpr float RefugeRadius = 4.5f;

    inline const std::array<VillageDefinition, Count>& Villages()
    {
        static const std::array<VillageDefinition, Count> villages = {{{"중앙 재가동촌", {0, 0}},
                                                                       {"서부 회수촌", {-55, 0}},
                                                                       {"동부 중계촌", {55, 0}},
                                                                       {"남부 정비촌", {0, 55}},
                                                                       {"북부 관측촌", {0, -55}}}};
        return villages;
    }

    inline const std::array<Vec2, 4>& HouseOffsets()
    {
        static const std::array<Vec2, 4> offsets = {{{-6, -6}, {6, -6}, {-6, 6}, {6, 6}}};
        return offsets;
    }

    inline int VillageAt(Vec2 position, float extent = static_cast<float>(Extent))
    {
        for (int i = 0; i < Count; ++i)
        {
            Vec2 offset = position - Villages()[i].center;
            if (std::abs(offset.x) <= extent && std::abs(offset.y) <= extent)
            {
                return i;
            }
        }
        return -1;
    }

    inline bool IsRefuge(Vec2 position)
    {
        for (const auto& village : Villages())
        {
            if (Length(position - village.center) < RefugeRadius)
            {
                return true;
            }
        }
        return false;
    }
}
