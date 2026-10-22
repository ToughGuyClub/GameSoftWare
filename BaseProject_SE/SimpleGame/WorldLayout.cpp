#include "stdafx.h"
#include "WorldLayout.h"
#include "RuntimeCache.h"
#include <algorithm>
#include <chrono>
#include <limits>

namespace
{
    struct Random
    {
        uint32_t state;
        uint32_t Next()
        {
            state = state * 1664525u + 1013904223u;
            return state;
        }
        int Range(int low, int high)
        {
            return low + static_cast<int>((Next() >> 8) % (high - low + 1));
        }
    };
}

void WorldLayout::Initialize(bool fresh)
{
    loaded = !fresh && Load();
    if (loaded)
    {
        saved = true;
        return;
    }
    auto clock = std::chrono::high_resolution_clock::now().time_since_epoch().count();
    Generate(static_cast<uint32_t>(clock) ^ static_cast<uint32_t>(clock >> 32));
    saved = Save();
}

unsigned char WorldLayout::At(int x, int y) const
{
    if (x < -Half || x > Half || y < -Half || y > Half)
    {
        return Wall;
    }
    return tiles[Index(x, y)];
}

bool WorldLayout::Blocked(int x, int y) const
{
    unsigned char tile = At(x, y);
    return tile == Wall || tile == Rubble || tile == Building;
}

bool WorldLayout::CanStand(Vec2 p, float radius) const
{
    if (!std::isfinite(p.x) || !std::isfinite(p.y) || !std::isfinite(radius) || radius <= 0 || radius >= .5f ||
        p.x - radius < -Half - .5f || p.x + radius > Half + .5f || p.y - radius < -Half - .5f ||
        p.y + radius > Half + .5f)
    {
        return false;
    }
    int cx = static_cast<int>(std::floor(p.x + .5f)), cy = static_cast<int>(std::floor(p.y + .5f));
    for (int y = cy - 1; y <= cy + 1; ++y)
    {
        for (int x = cx - 1; x <= cx + 1; ++x)
        {
            if (!Blocked(x, y))
            {
                continue;
            }
            float dx = (std::max)(std::abs(p.x - x) - .5f, 0.0f);
            float dy = (std::max)(std::abs(p.y - y) - .5f, 0.0f);
            if (dx * dx + dy * dy < radius * radius)
            {
                return false;
            }
        }
    }
    return true;
}

bool WorldLayout::ClearSight(Vec2 from, Vec2 to) const
{
    if (!CanStand(from, .01f) || !CanStand(to, .01f))
    {
        return false;
    }
    int x = static_cast<int>(std::floor(from.x + .5f)), y = static_cast<int>(std::floor(from.y + .5f));
    int endX = static_cast<int>(std::floor(to.x + .5f)), endY = static_cast<int>(std::floor(to.y + .5f));
    Vec2 delta = to - from;
    int stepX = delta.x > 0 ? 1 : -1, stepY = delta.y > 0 ? 1 : -1;
    float infinity = (std::numeric_limits<float>::infinity)();
    float advanceX = delta.x == 0 ? infinity : 1.f / std::abs(delta.x);
    float advanceY = delta.y == 0 ? infinity : 1.f / std::abs(delta.y);
    float crossX = delta.x == 0 ? infinity : (x + stepX * .5f - from.x) / delta.x;
    float crossY = delta.y == 0 ? infinity : (y + stepY * .5f - from.y) / delta.y;
    while (x != endX || y != endY)
    {
        if (std::abs(crossX - crossY) < .00001f)
        {
            // 모서리에 맞닿은 두 벽 사이로 시선이 새지 않게 양옆 셀도 검사한다.
            if (Blocked(x + stepX, y) || Blocked(x, y + stepY))
            {
                return false;
            }
            x += stepX;
            y += stepY;
            crossX += advanceX;
            crossY += advanceY;
        }
        else if (crossX < crossY)
        {
            x += stepX;
            crossX += advanceX;
        }
        else
        {
            y += stepY;
            crossY += advanceY;
        }
        if (Blocked(x, y))
        {
            return false;
        }
    }
    return true;
}

void WorldLayout::Distances(Vec2 target, std::vector<int>& distances, bool avoidRefuges) const
{
    distances.assign(Count, -1);
    if (!std::isfinite(target.x) || !std::isfinite(target.y) || (avoidRefuges && VillageLayout::IsRefuge(target)))
    {
        return;
    }
    int x = static_cast<int>(std::floor(target.x + .5f));
    int y = static_cast<int>(std::floor(target.y + .5f));
    if (Blocked(x, y))
    {
        return;
    }
    std::vector<int> queue;
    queue.reserve(Count);
    queue.push_back(Index(x, y));
    distances[queue.front()] = 0;
    const int dx[] = {1, -1, 0, 0}, dy[] = {0, 0, 1, -1};
    for (size_t head = 0; head < queue.size(); ++head)
    {
        int current = queue[head];
        Vec2 p = Position(current);
        for (int i = 0; i < 4; ++i)
        {
            int nx = static_cast<int>(p.x) + dx[i], ny = static_cast<int>(p.y) + dy[i];
            if (Blocked(nx, ny) ||
                (avoidRefuges && VillageLayout::IsRefuge({static_cast<float>(nx), static_cast<float>(ny)})))
            {
                continue;
            }
            int index = Index(nx, ny);
            if (distances[index] >= 0)
            {
                continue;
            }
            distances[index] = distances[current] + 1;
            queue.push_back(index);
        }
    }
}

void WorldLayout::ConnectGround()
{
    std::vector<int> distances;
    Distances({0, 0}, distances);
    for (int index = 0; index < Count; ++index)
    {
        Vec2 p = Position(index);
        int x = static_cast<int>(p.x), y = static_cast<int>(p.y);
        if (Blocked(x, y) || distances[index] >= 0)
        {
            continue;
        }
        // 마을 건물을 훼손하지 않고 고립된 바닥을 가까운 도달 가능 바닥에 연결한다.
        std::vector<int> parents(Count, -1);
        std::vector<int> search{index};
        parents[index] = index;
        int connection = -1;
        const int dx[] = {1, -1, 0, 0}, dy[] = {0, 0, 1, -1};
        for (size_t head = 0; head < search.size() && connection < 0; ++head)
        {
            int current = search[head];
            Vec2 cell = Position(current);
            for (int direction = 0; direction < 4; ++direction)
            {
                int nx = static_cast<int>(cell.x) + dx[direction];
                int ny = static_cast<int>(cell.y) + dy[direction];
                if (nx < -Half || nx > Half || ny < -Half || ny > Half || At(nx, ny) == Building)
                {
                    continue;
                }
                int next = Index(nx, ny);
                if (parents[next] >= 0)
                {
                    continue;
                }
                parents[next] = current;
                search.push_back(next);
                if (distances[next] >= 0)
                {
                    connection = next;
                    break;
                }
            }
        }
        if (connection < 0)
        {
            continue;
        }
        while (connection != index)
        {
            if (tiles[connection] == Wall || tiles[connection] == Rubble)
            {
                tiles[connection] = Ground;
            }
            connection = parents[connection];
        }
        Distances({0, 0}, distances);
    }
}

void WorldLayout::Generate(uint32_t newSeed)
{
    seed = newSeed;
    loaded = saved = false;
    tiles.fill(Ground);
    Random random{seed};
    for (int building = 0; building < 680; ++building)
    {
        int x = random.Range(-Half + 2, Half - 6), y = random.Range(-Half + 2, Half - 6);
        int w = random.Range(2, 5), h = random.Range(2, 5);
        int door = random.Range(0, w);
        for (int dy = 0; dy <= h; ++dy)
        {
            for (int dx = 0; dx <= w; ++dx)
            {
                if (dx != 0 && dx != w && dy != 0 && dy != h)
                {
                    continue;
                }
                if (dy == h && dx == door)
                {
                    continue;
                }
                int px = x + dx, py = y + dy;
                if (VillageLayout::VillageAt({static_cast<float>(px), static_cast<float>(py)}) >= 0)
                {
                    continue;
                }
                if (random.Range(0, 4) != 0)
                {
                    tiles[Index(px, py)] = random.Range(0, 5) == 0 ? Rubble : Wall;
                }
            }
        }
    }
    // 물웅덩이는 얕은 물이다. 이동을 막지 않아 통로의 연결성을 바꾸지 않는다.
    for (int pool = 0; pool < 180; ++pool)
    {
        int x = random.Range(-Half + 2, Half - 2), y = random.Range(-Half + 2, Half - 2);
        for (int dy = -1; dy <= 1; ++dy)
        {
            for (int dx = -1; dx <= 1; ++dx)
            {
                if (VillageLayout::VillageAt({static_cast<float>(x + dx), static_cast<float>(y + dy)}) >= 0)
                {
                    continue;
                }
                if (!Blocked(x + dx, y + dy))
                {
                    tiles[Index(x + dx, y + dy)] = Water;
                }
            }
        }
    }
    // 지나치게 조밀한 시드에서도 바닥을 최소 2/3 확보한다.
    int walls = 0;
    for (unsigned char& tile : tiles)
    {
        if (tile == Wall || tile == Rubble)
        {
            if (++walls > Count / 3)
            {
                tile = Ground;
            }
        }
    }
    PlaceVillages();
    ConnectGround();
}

void WorldLayout::PlaceVillages()
{
    // 각 마을을 중앙 거점에 잇는 3타일 폭의 도로를 먼저 낸다.
    auto road = [this](int x, int y)
    {
        for (int dy = -1; dy <= 1; ++dy)
        {
            for (int dx = -1; dx <= 1; ++dx)
            {
                if (std::abs(x + dx) <= Half && std::abs(y + dy) <= Half)
                {
                    tiles[Index(x + dx, y + dy)] = Road;
                }
            }
        }
    };
    for (const auto& village : VillageLayout::Villages())
    {
        int x = static_cast<int>(village.center.x), y = static_cast<int>(village.center.y);
        while (x != 0)
        {
            road(x, y);
            x += x < 0 ? 1 : -1;
        }
        while (y != 0)
        {
            road(x, y);
            y += y < 0 ? 1 : -1;
        }
        road(0, 0);
    }
    for (const auto& village : VillageLayout::Villages())
    {
        int cx = static_cast<int>(village.center.x), cy = static_cast<int>(village.center.y);
        for (int y = -VillageLayout::Extent; y <= VillageLayout::Extent; ++y)
        {
            for (int x = -VillageLayout::Extent; x <= VillageLayout::Extent; ++x)
            {
                tiles[Index(cx + x, cy + y)] = std::abs(x) <= 1 || std::abs(y) <= 1 ? Road : Ground;
            }
        }
        for (Vec2 offset : VillageLayout::HouseOffsets())
        {
            for (int y = -1; y <= 1; ++y)
            {
                for (int x = -1; x <= 1; ++x)
                {
                    tiles[Index(cx + static_cast<int>(offset.x) + x, cy + static_cast<int>(offset.y) + y)] = Building;
                }
            }
        }
    }
}

bool WorldLayout::Validate() const
{
    for (unsigned char tile : tiles)
    {
        if (tile > Building)
        {
            return false;
        }
    }
    for (const auto& village : VillageLayout::Villages())
    {
        for (Vec2 offset : VillageLayout::HouseOffsets())
        {
            for (int dy = -1; dy <= 1; ++dy)
            {
                for (int dx = -1; dx <= 1; ++dx)
                {
                    if (At(static_cast<int>(village.center.x + offset.x) + dx,
                           static_cast<int>(village.center.y + offset.y) + dy) != Building)
                    {
                        return false;
                    }
                }
            }
        }
        for (int y = -3; y <= 3; ++y)
        {
            for (int x = -3; x <= 3; ++x)
            {
                if (Blocked(static_cast<int>(village.center.x) + x, static_cast<int>(village.center.y) + y))
                {
                    return false;
                }
            }
        }
    }
    std::vector<int> distances;
    Distances({0, 0}, distances);
    int walkable = 0;
    for (int i = 0; i < Count; ++i)
    {
        Vec2 p = Position(i);
        if (!Blocked(static_cast<int>(p.x), static_cast<int>(p.y)))
        {
            if (distances[i] < 0)
            {
                return false;
            }
            ++walkable;
        }
    }
    return walkable >= Count / 2;
}

bool WorldLayout::Load()
{
    std::vector<unsigned char> bytes;
    if (!RuntimeCache::Load(L"level-one-world.bin", CacheVersion, bytes))
    {
        return false;
    }
    RuntimeCache::Reader reader(bytes);
    uint32_t side = 0;
    if (!reader.Get(side) || side != Side || !reader.Get(seed))
    {
        return false;
    }
    for (unsigned char& tile : tiles)
    {
        if (!reader.Get(tile))
        {
            return false;
        }
    }
    return reader.Done() && Validate();
}

bool WorldLayout::Save() const
{
    if (!Validate())
    {
        return false;
    }
    RuntimeCache::Writer writer;
    writer.Put(static_cast<uint32_t>(Side));
    writer.Put(seed);
    for (unsigned char tile : tiles)
    {
        writer.Put(tile);
    }
    return RuntimeCache::Save(L"level-one-world.bin", CacheVersion, writer.bytes);
}
