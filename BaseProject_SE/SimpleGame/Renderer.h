#pragma once
#include "SceneTypes.h"
#include "RenderQueue.h"
#include "Dependencies/glew.h"
#include <string>
#include <vector>
#include <memory>
#include <array>
#include <map>
#include <cstdint>

// Single rendering entry point: HDR world -> bloom -> tone mapping -> Korean HUD.
class Renderer
{
public:
    struct DrawStatistics
    {
        std::uint64_t world = 0, ui = 0, postProcess = 0;
    };
    Renderer();
    ~Renderer();
    Renderer(const Renderer&) = delete;
    Renderer& operator=(const Renderer&) = delete;
    bool Initialize();
    void Shutdown();
    void Resize(int width, int height);
    Vec2 MouseToScreen(int x, int y) const;
    void Begin(float time = 0);
    void EndWorld();
    void Flush();
    std::uint64_t DrawCallCount() const
    {
        return drawCallCount;
    }
    const DrawStatistics& DrawStats() const
    {
        return drawStatistics;
    }
    void SetClip(ClipRect rectangle);
    void ResetClip();
    void SetDrawOffset(Vec2 offset);
    void Light(Vec2 position, Color color, float radius, float strength);
    void Triangle(Vec2 a, Vec2 b, Vec2 c, Color color);
    void Quad(Vec2 a, Vec2 b, Vec2 c, Vec2 d, Color color);
    void MaterialQuad(Vec2 a, Vec2 b, Vec2 c, Vec2 d, Color color, int material, float u, float v, float offsetU = 0,
                      float offsetV = 0);
    void Rect(float x, float y, float w, float h, Color color);
    void Ellipse(Vec2 p, float rx, float ry, Color color);
    void Line(Vec2 a, Vec2 b, float width, Color color);
    void Glow(Vec2 p, float radius, Color color, float intensity = 1);
    void Flame(Vec2 base, float width, float height, float phase);
    void PreparePrism(float w, float d, float h, Color color, int material);
    void CachedPrism(Vec2 origin, float w, float d, float h, Color color, int material);
    bool PreloadModel(const char* name);
    void DrawModel(const char* name, Vec2 origin, Vec2 facing, Color tint);
    void DrawAnimatedModel(const char* name, const char* clip, float phase, Vec2 origin, Vec2 facing, Color tint);
    bool SaveModels();
    size_t LoadedModelCount() const
    {
        return assetModels.size();
    }
    void Sprite(Vec2 feet, int direction, int frame, float recoil = 0, Color tint = Color());
    void ZombieSprite(Vec2 feet, int direction, int frame, Color tint = Color());
    void Text(float x, float y, const std::string& text, Color color, bool large = false);
    void WrappedText(float x, float y, float width, const std::string& text, Color color, bool large = false);
    bool SpriteReady() const
    {
        return spriteTexture != 0;
    }

private:
    struct FontState;
    using Vertex = RenderVertex;
    struct Lamp
    {
        float x, y, radius, power;
        Color color;
    };
    std::unique_ptr<FontState> font;
    std::vector<Vertex> vertices;
    RenderQueue renderQueue;
    std::vector<Lamp> lamps;
    using ModelKey = std::array<float, 8>;
    std::map<ModelKey, std::vector<Vertex>> models;
    struct Model3D
    {
        struct Face
        {
            std::array<int, 3> indices;
            Color color;
        };
        struct ProjectedFace
        {
            Vec2 points[3];
            float depth, shade;
            Color color;
        };
        std::vector<std::array<float, 3>> positions;
        std::vector<Face> faces;
        mutable std::array<std::vector<ProjectedFace>, 8> directionalProjection;
        mutable std::array<std::vector<Vertex>, 8> directionalVertices;
    };
    std::map<std::string, Model3D> assetModels;
    size_t loadedModelCount = 0;
    bool modelsDirty = false;
    GLuint program = 0, postProgram = 0, buffer = 0, vao = 0;
    struct Uniforms
    {
        GLint world = -1, time = -1, lightCount = -1, lightPos = -1, lightColor = -1;
    } uniforms;
    struct PostUniforms
    {
        GLint source = -1, bloom = -1, mode = -1, direction = -1, time = -1;
    } postUniforms;
    GLuint sceneFbo = 0, sceneTexture = 0, bloomFbo[2]{}, bloomTexture[2]{};
    GLuint spriteTexture = 0, zombieTexture = 0, currentTexture = 0;
    int textureMode = 0;
    std::uint64_t drawCallCount = 0;
    DrawStatistics drawStatistics;
    bool world = true;
    bool clipActive = false;
    ClipRect currentClip;
    Vec2 drawOffset;
    float time = 0;
    int viewportX = 0, viewportY = 0, viewportW = 1280, viewportH = 800, windowH = 800;
    void Texture(GLuint texture, int mode);
    void QueuePendingVertices();
    void ApplyClip(ClipRect rectangle);
    void DrawArrays(GLenum mode, GLint first, GLsizei count, bool postProcess = false);
    void TexturedQuad(Vec2 p, Vec2 size, float u0, float v0, float u1, float v1, Color color);
    bool MakeTarget(GLuint& fbo, GLuint& tex, int w, int h);
    void PostPass(GLuint target, int w, int h, int mode, GLuint input, GLuint bloom, float dx, float dy);
    const std::vector<Vertex>& PrismModel(float w, float d, float h, Color color, int material);
    const Model3D& LoadModel(const char* name);
    void LoadModels();
};
