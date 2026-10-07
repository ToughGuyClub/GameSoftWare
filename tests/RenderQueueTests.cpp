// 별도 CPU 테스트. RenderQueue.h만 사용하며 OpenGL이나 게임 창이 필요하지 않다.
#include "RenderQueue.h"
#include <cstring>
#include <iostream>
#include <stdexcept>

namespace
{
    const ClipRect Screen{0, 0, 1280, 800};
    void Require(bool condition, const char* message)
    {
        if (!condition)
        {
            throw std::runtime_error(message);
        }
    }
    void Triangle(RenderQueue& queue, float tag, std::uint32_t texture, int mode, ClipRect clip = Screen,
                  Vec2 offset = {})
    {
        const RenderVertex vertices[] = {
            {tag, 0, 0, 0, 1, 1, 1, .5f, 0}, {tag + 1, 0, 1, 0, 1, 1, 1, .5f, 0}, {tag, 1, 0, 1, 1, 1, 1, .5f, 0}};
        queue.Append(vertices, 3, texture, mode, clip, offset);
    }
    void CheckMixedGeometryOrder()
    {
        RenderQueue queue;
        // 서로 겹칠 수 있는 단색 → 캐릭터 → 단색 → 글자 → 캐릭터를 입력 순서대로 유지한다.
        Triangle(queue, 10, 0, 0);
        Triangle(queue, 20, 41, 2);
        Triangle(queue, 30, 0, 0);
        Triangle(queue, 40, 77, 1);
        Triangle(queue, 50, 41, 2);
        Require(queue.Batches().size() == 1, "Texture/solid/font switches should share one draw");
        const auto& batch = queue.Batches()[0];
        Require(batch.firstVertex == 0 && batch.vertexCount == 15, "One contiguous vertex range");
        Require(batch.textureCount == 2 && batch.textures[0] == 41 && batch.textures[1] == 77, "Stable texture slots");
        const int slots[] = {-1, 0, -1, 1, 0};
        const int modes[] = {0, 2, 0, 1, 2};
        for (size_t i = 0; i < 5; ++i)
        {
            for (size_t j = 0; j < 3; ++j)
            {
                const auto& vertex = queue.Vertices()[i * 3 + j];
                Require(vertex.textureSlot == slots[i] && vertex.textureMode == modes[i],
                        "Sampler metadata stays with its triangle");
                Require(vertex.geometry.a == .5f, "Transparency preserved");
            }
            Require(queue.Vertices()[i * 3].geometry.x == (i + 1) * 10, "Painter order preserved");
        }
        Triangle(queue, 60, 41, 1);
        Require(queue.Batches().size() == 1 && queue.Batches()[0].textureCount == 2,
                "Same image can use a different sampling mode without splitting");
        Require(queue.Vertices()[15].textureMode == 1, "New mode captured per vertex");
    }
    void CheckTextureCapacity()
    {
        RenderQueue queue;
        for (std::uint32_t texture = 1; texture <= 8; ++texture)
        {
            Triangle(queue, 0, texture, 2);
        }
        Triangle(queue, 0, 1, 2);
        Triangle(queue, 0, 0, 0);
        Require(queue.Batches().size() == 1, "Existing texture and untextured geometry fit a full batch");
        Triangle(queue, 0, 9, 2);
        Require(queue.Batches().size() == 2, "Ninth unique texture starts a new batch");
        Require(queue.Batches()[0].vertexCount == 30 && queue.Batches()[1].firstVertex == 30,
                "Split keeps contiguous ordered ranges");
        Require(queue.Batches()[1].textures[0] == 9 && queue.Vertices()[30].textureSlot == 0,
                "Texture indices restart in new batch");
        Triangle(queue, 0, 1, 2);
        Require(queue.Batches()[1].textures[1] == 1, "Texture mapping belongs to each batch");
        Require(queue.Batches()[1].textures[2] == 0, "Unused sampler bindings are cleared");
    }
    void CheckClipBoundaries()
    {
        RenderQueue queue;
        const ClipRect map{1023, 477, 1241, 695};
        Triangle(queue, 1, 0, 0);
        Triangle(queue, 2, 0, 0, map);
        Triangle(queue, 3, 17, 1, map);
        Triangle(queue, 4, 0, 0);
        Require(queue.Batches().size() == 3, "Clip changes split without moving later geometry ahead");
        Require(queue.Batches()[1].clip.left == map.left && queue.Batches()[1].clip.bottom == map.bottom,
                "Exact scissor captured");
        Require(queue.Batches()[1].vertexCount == 6 && queue.Batches()[2].firstVertex == 9,
                "Text shares the clipped batch");
        Triangle(queue, 5, 0, 0, {-20, -20, 1400, 900});
        Require(queue.Batches().size() == 3, "Equivalent full-screen clips merge");
        Triangle(queue, 6, 0, 0, {1400, 0, 1500, 100});
        Triangle(queue, 7, 0, 0, {0, 0, 0, 0});
        queue.Append(nullptr, 0, 0, 0, Screen, {});
        Require(queue.Vertices().size() == 15 && queue.Batches().size() == 3, "Empty commands emit no draws");
    }
    void CheckOffsetsAndLifetime()
    {
        RenderQueue queue;
        RenderVertex mesh[] = {
            {0, 0, 0, 0, 1, 1, 1, .4f, 3}, {1, 0, 1, 0, 1, 1, 1, .4f, 3}, {0, 1, 0, 1, 1, 1, 1, .4f, 3}};
        RenderVertex original[3];
        std::memcpy(original, mesh, sizeof(mesh));
        queue.Append(mesh, 3, 0, 0, Screen, {12, 34});
        queue.Append(mesh, 3, 0, 0, Screen, {-8, -4});
        Require(std::memcmp(original, mesh, sizeof(mesh)) == 0, "Model cache vertices remain local and unchanged");
        Require(queue.Batches().size() == 1, "Draw offsets do not split batches");
        Require(queue.Vertices()[0].geometry.x == 12 && queue.Vertices()[0].geometry.y == 34, "First offset captured");
        Require(queue.Vertices()[3].geometry.x == -8 && queue.Vertices()[3].geometry.y == -4,
                "Second offset independent");
        Require(queue.Vertices()[0].geometry.material == 3, "Material preserved");
        mesh[0].x = 999;
        Require(queue.Vertices()[0].geometry.x == 12, "Queue owns geometry until submission");
        queue.Clear();
        Require(queue.Batches().empty() && queue.Vertices().empty(), "Pass boundary clears all commands");
        Triangle(queue, 1, 99, 2);
        Require(queue.Batches()[0].firstVertex == 0 && queue.Batches()[0].textureCount == 1,
                "Next pass starts with fresh ranges and slots");
    }
    void CheckManyAlternatingCommands()
    {
        RenderQueue queue;
        for (int i = 0; i < 300; ++i)
        {
            int mode = i % 3;
            Triangle(queue, static_cast<float>(i), mode ? 40 + mode : 0, mode);
        }
        Require(queue.Batches().size() == 1 && queue.Vertices().size() == 900,
                "300 adjacent mixed commands coalesce to one batch");
        for (size_t i = 0; i < 300; ++i)
        {
            Require(queue.Vertices()[i * 3].geometry.x == i, "Stress case retains every command in order");
        }
    }
    void CheckInvalidInput()
    {
        RenderQueue queue;
        const RenderVertex triangle[3]{};
        bool invalidTriangle = false, missingTexture = false, overflow = false;
        try
        {
            queue.Append(triangle, 2, 0, 0, Screen, {});
        }
        catch (const std::invalid_argument&)
        {
            invalidTriangle = true;
        }
        try
        {
            queue.Append(triangle, 3, 0, 2, Screen, {});
        }
        catch (const std::invalid_argument&)
        {
            missingTexture = true;
        }
        try
        {
            queue.Append(triangle, static_cast<size_t>((std::numeric_limits<int>::max)()) + 2, 0, 0, Screen, {});
        }
        catch (const std::length_error&)
        {
            overflow = true;
        }
        Require(invalidTriangle && missingTexture && overflow,
                "Invalid ranges and textures rejected before allocation");
        Require(queue.Batches().empty() && queue.Vertices().empty(), "Rejected commands leave the queue unchanged");
    }
}

int main()
{
    try
    {
        CheckMixedGeometryOrder();
        CheckTextureCapacity();
        CheckClipBoundaries();
        CheckOffsetsAndLifetime();
        CheckManyAlternatingCommands();
        CheckInvalidInput();
        std::cout << "Render queue checks passed\n";
        return 0;
    }
    catch (const std::exception& error)
    {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
