#include "stdafx.h"
#include "WorldLayout.h"
#include "RuntimeCache.h"
#include <algorithm>
#include <chrono>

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
    return tile == Wall || tile == Rubble;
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

void WorldLayout::Distances(Vec2 target, std::vector<int>& distances) const
{
    distances.assign(Count, -1);
    if (!std::isfinite(target.x) || !std::isfinite(target.y))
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
            if (Blocked(nx, ny))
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
        // 고립된 바닥에서 시작 광장까지 한 타일 폭의 통로를 뚫는다.
        while (x != 0)
        {
            tiles[Index(x, y)] = Ground;
            x += x < 0 ? 1 : -1;
        }
        while (y != 0)
        {
            tiles[Index(x, y)] = Ground;
            y += y < 0 ? 1 : -1;
        }
        tiles[Index(0, 0)] = Ground;
        Distances({0, 0}, distances);
    }
}

void WorldLayout::Generate(uint32_t newSeed)
{
    seed = newSeed;
    loaded = saved = false;
    tiles.fill(Ground);
    Random random{seed};
    for (int building = 0; building < 66; ++building)
    {
        int x = random.Range(-23, 19), y = random.Range(-23, 19);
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
                if (std::abs(px) <= 5 && std::abs(py) <= 5)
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
    for (int pool = 0; pool < 18; ++pool)
    {
        int x = random.Range(-23, 23), y = random.Range(-23, 23);
        for (int dy = -1; dy <= 1; ++dy)
        {
            for (int dx = -1; dx <= 1; ++dx)
            {
                if (std::abs(x + dx) <= 5 && std::abs(y + dy) <= 5)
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
    ConnectGround();
}

bool WorldLayout::Validate() const
{
    for (unsigned char tile : tiles)
    {
        if (tile > Water)
        {
            return false;
        }
    }
    for (int y = -5; y <= 5; ++y)
    {
        for (int x = -5; x <= 5; ++x)
        {
            if (At(x, y) != Ground)
            {
                return false;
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
    if (!RuntimeCache::Load(L"level-one-world.bin", 1, bytes))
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
    return RuntimeCache::Save(L"level-one-world.bin", 1, writer.bytes);
}
