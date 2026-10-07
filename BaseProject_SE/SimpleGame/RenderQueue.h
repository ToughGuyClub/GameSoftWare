#pragma once
#include "SceneTypes.h"
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <type_traits>

// 모델 캐시에 저장하는 기존 9-float 정점 형식은 유지한다.
struct RenderVertex
{
    float x, y, u, v, r, g, b, a, material;
};
static_assert(sizeof(RenderVertex) == sizeof(float) * 9, "Model cache vertex layout changed");
static_assert(std::is_standard_layout<RenderVertex>::value, "Vertex must have a standard layout");

class RenderQueue
{
public:
    static constexpr size_t TextureSlots = 8;
    struct Vertex
    {
        RenderVertex geometry;
        float textureSlot, textureMode;
    };
    struct Batch
    {
        ClipRect clip;
        std::array<std::uint32_t, TextureSlots> textures{};
        size_t textureCount = 0;
        size_t firstVertex = 0, vertexCount = 0;
    };

    void Reserve(size_t vertexCount, size_t batchCount)
    {
        vertices.reserve(vertexCount);
        batches.reserve(batchCount);
    }
    void Clear()
    {
        vertices.clear();
        batches.clear();
    }
    const std::vector<Vertex>& Vertices() const
    {
        return vertices;
    }
    const std::vector<Batch>& Batches() const
    {
        return batches;
    }
    // 입력 순서를 바꾸지 않고 인접한 명령만 병합한다. 알파 블렌딩 순서도 보존된다.
    void Append(const RenderVertex* source, size_t count, std::uint32_t texture, int textureMode, ClipRect clip,
                Vec2 offset)
    {
        clip = clip.Intersect({0, 0, 1280, 800});
        if (!count || clip.Empty())
        {
            return;
        }
        if (!source || count % 3 != 0)
        {
            throw std::invalid_argument("Render queue accepts complete triangles");
        }
        if (count > static_cast<size_t>((std::numeric_limits<int>::max)()) - vertices.size())
        {
            throw std::length_error("Render queue exceeds OpenGL vertex range");
        }
        if (textureMode != 0 && !texture)
        {
            throw std::invalid_argument("Textured vertices require a texture");
        }
        if (batches.empty() || !SameClip(batches.back().clip, clip))
        {
            NewBatch(clip);
        }
        int slot = -1;
        if (textureMode != 0)
        {
            slot = FindTexture(batches.back(), texture);
            if (slot < 0 && batches.back().textureCount == TextureSlots)
            {
                NewBatch(clip);
            }
            if (slot < 0)
            {
                Batch& batch = batches.back();
                slot = static_cast<int>(batch.textureCount);
                batch.textures[batch.textureCount++] = texture;
            }
        }
        for (size_t i = 0; i < count; ++i)
        {
            RenderVertex vertex = source[i];
            vertex.x += offset.x;
            vertex.y += offset.y;
            vertices.push_back({vertex, static_cast<float>(slot), static_cast<float>(textureMode)});
        }
        batches.back().vertexCount += count;
    }

private:
    static bool SameClip(const ClipRect& a, const ClipRect& b)
    {
        return a.left == b.left && a.top == b.top && a.right == b.right && a.bottom == b.bottom;
    }
    static int FindTexture(const Batch& batch, std::uint32_t texture)
    {
        for (size_t i = 0; i < batch.textureCount; ++i)
        {
            if (batch.textures[i] == texture)
            {
                return static_cast<int>(i);
            }
        }
        return -1;
    }
    void NewBatch(ClipRect clip)
    {
        Batch batch;
        batch.clip = clip;
        batch.firstVertex = vertices.size();
        batches.push_back(batch);
    }
    std::vector<Vertex> vertices;
    std::vector<Batch> batches;
};
