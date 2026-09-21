#include "stdafx.h"
#include "Renderer.h"
#include "RuntimeCache.h"
#include <algorithm>

const std::vector<Renderer::Vertex>& Renderer::PrismModel(float w, float d, float h, Color color, int material)
{
    ModelKey key{{w, d, h, color.r, color.g, color.b, color.a, static_cast<float>(material)}};
    auto found = models.find(key);
    if (found != models.end())
    {
        return found->second;
    }
    std::vector<Vertex> mesh;
    mesh.reserve(24);
    auto quad = [&](Vec2 a, Vec2 b, Vec2 c, Vec2 dd, Color tint, int surface, float u, float v)
    {
        Vec2 positions[] = {a, b, c, a, c, dd};
        Vec2 coords[] = {{0, 0}, {u, 0}, {u, v}, {0, 0}, {u, v}, {0, v}};
        for (int i = 0; i < 6; ++i)
        {
            mesh.push_back({positions[i].x, positions[i].y, coords[i].x, coords[i].y, tint.r, tint.g, tint.b, tint.a,
                            static_cast<float>(surface)});
        }
    };
    Vec2 a = Isometric::Project({-w / 2, -d / 2}), b = Isometric::Project({w / 2, -d / 2});
    Vec2 c = Isometric::Project({w / 2, d / 2}), dd = Isometric::Project({-w / 2, d / 2});
    Vec2 lift(0, -h);
    quad(dd, c, c + lift, dd + lift, color.Shade(.72f), material, w, h / 50);
    quad(c, b, b + lift, c + lift, color.Shade(.90f), material, d, h / 50);
    quad(a + lift, b + lift, c + lift, dd + lift, color, material, w, d);
    Vec2 edge = c - dd;
    float length = (std::max)(Length(edge), .001f);
    Vec2 normal(-edge.y / length * .5f, edge.x / length * .5f);
    quad(dd + lift + normal, c + lift + normal, c + lift - normal, dd + lift - normal, color.Shade(1.2f), 0, 0, 0);
    // 맵에서 사용하는 모델 종류는 수십 개다. 무제한 증가를 막는다.
    if (models.size() >= 1024)
    {
        models.clear();
    }
    modelsDirty = true;
    return models.emplace(key, std::move(mesh)).first->second;
}

void Renderer::PreparePrism(float w, float d, float h, Color color, int material)
{
    PrismModel(w, d, h, color, material);
}

void Renderer::CachedPrism(Vec2 origin, float w, float d, float h, Color color, int material)
{
    Texture(0, 0);
    const auto& mesh = PrismModel(w, d, h, color, material);
    for (Vertex vertex : mesh)
    {
        vertex.x += origin.x;
        vertex.y += origin.y;
        vertices.push_back(vertex);
    }
}

void Renderer::LoadModels()
{
    models.clear();
    loadedModelCount = 0;
    modelsDirty = false;
    std::vector<unsigned char> data;
    if (!RuntimeCache::Load(L"prism-models.bin", 1, data))
    {
        return;
    }
    RuntimeCache::Reader reader(data);
    uint32_t count = 0;
    if (!reader.Get(count) || count > 1024)
    {
        return;
    }
    std::map<ModelKey, std::vector<Vertex>> loaded;
    for (uint32_t i = 0; i < count; ++i)
    {
        ModelKey key{};
        for (float& field : key)
        {
            if (!reader.Get(field) || !std::isfinite(field) || field < 0 || field > 200)
            {
                return;
            }
        }
        if (key[0] <= 0 || key[1] <= 0 || key[0] > 8 || key[1] > 8 || key[6] > 1 || key[7] > 3)
        {
            return;
        }
        std::vector<Vertex> mesh(24);
        for (Vertex& vertex : mesh)
        {
            if (!reader.Get(vertex))
            {
                return;
            }
            const float fields[] = {vertex.x, vertex.y, vertex.u, vertex.v,       vertex.r,
                                    vertex.g, vertex.b, vertex.a, vertex.material};
            for (float value : fields)
            {
                if (!std::isfinite(value) || std::abs(value) > 1000)
                {
                    return;
                }
            }
            if (vertex.a < 0 || vertex.a > 1 || vertex.material < 0 || vertex.material > 3)
            {
                return;
            }
        }
        if (!loaded.emplace(key, std::move(mesh)).second)
        {
            return;
        }
    }
    if (!reader.Done())
    {
        return;
    }
    models = std::move(loaded);
    loadedModelCount = models.size();
}

bool Renderer::SaveModels()
{
    if (!modelsDirty)
    {
        return true;
    }
    RuntimeCache::Writer writer;
    writer.Put(static_cast<uint32_t>(models.size()));
    for (const auto& entry : models)
    {
        for (float field : entry.first)
        {
            writer.Put(field);
        }
        for (const Vertex& vertex : entry.second)
        {
            writer.Put(vertex);
        }
    }
    if (!RuntimeCache::Save(L"prism-models.bin", 1, writer.bytes))
    {
        return false;
    }
    modelsDirty = false;
    return true;
}

void Renderer::Flame(Vec2 base, float width, float height, float phase)
{
    // 모양/움직임/연기는 fragment 셰이더가 계산한다. CPU는 고정 사각형만 보낸다.
    Texture(0, 0);
    Vec2 top(base.x - width * .5f, base.y - height);
    Vec2 points[] = {top, top + Vec2(width, 0),      top + Vec2(width, height),
                     top, top + Vec2(width, height), top + Vec2(0, height)};
    Vec2 uv[] = {{0, 0}, {1, 0}, {1, 1}, {0, 0}, {1, 1}, {0, 1}};
    for (int i = 0; i < 6; ++i)
    {
        // tint.a는 불꽃 인스턴스의 시간 오프셋이며 셰이더에서 알파로 덮어쓴다.
        vertices.push_back({points[i].x, points[i].y, uv[i].x, uv[i].y, 1, 1, 1, phase, 5});
    }
}
