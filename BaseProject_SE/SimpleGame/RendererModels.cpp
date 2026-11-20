#include "stdafx.h"
#include "Renderer.h"
#include "RuntimeCache.h"
#include <algorithm>
#include <cstdio>
#include <cstring>
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

const Renderer::Model3D& Renderer::LoadModel(const char* name)
{
    auto found = assetModels.find(name);
    if (found == assetModels.end())
    {
        Model3D model;
        wchar_t module[32768]{};
        GetModuleFileNameW(nullptr, module, 32768);
        std::wstring path(module);
        path = path.substr(0, path.find_last_of(L"\\/")) + L"\\Assets\\Models\\";
        for (const char* character = name; *character; ++character)
        {
            path += static_cast<wchar_t>(*character);
        }
        path += L".obj";
        FILE* file = nullptr;
        _wfopen_s(&file, path.c_str(), L"rb");
        if (!file)
        {
            std::string fallback = std::string("Assets/Models/") + name + ".obj";
            fopen_s(&file, fallback.c_str(), "rb");
        }
        if (file)
        {
            char line[256]{};
            while (fgets(line, sizeof(line), file))
            {
                float x = 0, y = 0, z = 0;
                int a = 0, b = 0, c = 0;
                float red = 1, green = 1, blue = 1;
                if (sscanf_s(line, "v %f %f %f", &x, &y, &z) == 3 && model.positions.size() < 4096)
                {
                    model.positions.push_back({x, y, z});
                }
                else if (sscanf_s(line, "f %d %d %d %f %f %f", &a, &b, &c, &red, &green, &blue) >= 3 &&
                         model.faces.size() < 4096 && a > 0 &&
                         b > 0 && c > 0 && static_cast<size_t>((std::max)({a, b, c})) <= model.positions.size())
                {
                    model.faces.push_back({{a - 1, b - 1, c - 1}, Color(red, green, blue)});
                }
            }
            fclose(file);
        }
        found = assetModels.emplace(name, std::move(model)).first;
    }
    return found->second;
}

bool Renderer::PreloadModel(const char* name)
{
    return !LoadModel(name).faces.empty();
}

void Renderer::DrawModel(const char* name, Vec2 origin, Vec2 facing, Color tint)
{
    const Model3D& model = LoadModel(name);
    if (model.faces.empty())
    {
        CachedPrism(origin + Vec2(0, -25), .45f, .45f, 44, tint, 2);
        return;
    }
    // Eight headings bound the projection/sort cache while matching the quarter-view artwork.
    constexpr float Pi = 3.14159265358979323846f;
    Vec2 worldFacing = Isometric::UnprojectGround(facing);
    if (Length(worldFacing) < .0001f)
    {
        worldFacing = {0, -1};
    }
    int direction = static_cast<int>(std::round(std::atan2(worldFacing.y, worldFacing.x) * 4 / Pi));
    direction = (direction % 8 + 8) % 8;
    float angle = direction * Pi / 4;
    // Ashfall's local forward is -Y.
    const float cs = -std::sin(angle), sn = std::cos(angle);
    auto& faces = model.directionalProjection[direction];
    if (faces.empty())
    {
        faces.reserve(model.faces.size());
        for (const auto& indices : model.faces)
        {
            Model3D::ProjectedFace face{};
            float depth = 0;
            for (int i = 0; i < 3; ++i)
            {
                const auto& vertex = model.positions[indices.indices[i]];
                float x = vertex[0] * cs - vertex[1] * sn;
                float y = vertex[0] * sn + vertex[1] * cs;
                face.points[i] = Isometric::Project({x, y}, vertex[2] * 40);
                depth += x + y + vertex[2] * .4f;
            }
            face.depth = depth / 3;
            face.color = indices.color;
            face.shade = .72f + .2f * ((face.points[1].x - face.points[0].x) *
                                               (face.points[2].y - face.points[0].y) -
                                           (face.points[1].y - face.points[0].y) *
                                               (face.points[2].x - face.points[0].x) >
                                       0);
            faces.push_back(face);
        }
        std::sort(faces.begin(), faces.end(),
                  [](const Model3D::ProjectedFace& a, const Model3D::ProjectedFace& b) { return a.depth < b.depth; });
    }
    auto& mesh = model.directionalVertices[direction];
    if (mesh.empty())
    {
        mesh.reserve(faces.size() * 3);
        for (const auto& face : faces)
        {
            for (Vec2 point : face.points)
            {
                mesh.push_back({point.x, point.y, 0, 0, face.color.r * face.shade,
                                face.color.g * face.shade, face.color.b * face.shade, 1, 0});
            }
        }
    }
    Texture(0, 0);
    vertices.reserve(vertices.size() + mesh.size());
    for (const Vertex& source : mesh)
    {
        vertices.push_back({source.x + origin.x, source.y + origin.y, 0, 0, source.r * tint.r,
                            source.g * tint.g, source.b * tint.b, tint.a, 0});
    }
}

void Renderer::DrawAnimatedModel(const char* name, const char* clip, float phase, Vec2 origin, Vec2 facing, Color tint)
{
    int count = std::strcmp(clip, "idle") == 0 ? 6 : std::strcmp(clip, "walk") == 0 ? 12 :
                std::strcmp(clip, "run") == 0 ? 10 : std::strcmp(clip, "attack") == 0 ? 8 : 4;
    int frame = (std::min)(count - 1, (std::max)(0, static_cast<int>(phase * count)));
    std::string frameName = std::string(name) + "_" + clip + "_" + std::to_string(frame);
    DrawModel(frameName.c_str(), origin, facing, tint);
}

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
