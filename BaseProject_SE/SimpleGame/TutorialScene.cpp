#include "stdafx.h"
#include "TutorialLevel.h"

void TutorialLevel::Reset(bool freshMap)
{
    objects.clear();
    zombies.clear();
    bolts.clear();
    bursts.clear();
    scene.Clear();
    growth = PlayerProgress();
    camera = {};
    facing = {0, 1};
    mouse = {640, 300};
    elapsed = worldTime = stride = shotCooldown = hurtTime = 0;
    health = 100;
    travelled = respawnTime = navigationTime = 0;
    kills = pickups = nextSpawn = 0;
    wave = 1;
    moving = paused = help = trigger = mouseAim = statsOpen = trainingComplete = modelsPrepared = confirmNewMap = false;
    showMap = modelCacheSaved = true;
    dialogue.clear();
    speaker.clear();
    dialogueLine = 0;
    selected = -1;
    keys.fill(false);
    layout.Initialize(freshMap);
    BuildScene();
    BuildWorld();
    notice = "제1구역 · WASD로 이동하고 가까운 보급품을 E로 획득하세요.";
    noticeTime = 8;
}

Actor* TutorialLevel::ChunkAt(Vec2 p) const
{
    int x = (std::max)(0, (std::min)(6, (static_cast<int>(std::floor(p.x + .5f)) + WorldLayout::Half) / 8));
    int y = (std::max)(0, (std::min)(6, (static_cast<int>(std::floor(p.y + .5f)) + WorldLayout::Half) / 8));
    return chunks[y * 7 + x];
}

void TutorialLevel::BuildScene()
{
    staticRoot = &scene.Create<Actor>(nullptr, "Static world");
    dynamicRoot = &scene.Create<Actor>(nullptr, "Dynamic world");
    atmosphereRoot = &scene.Create<Actor>(nullptr, "Atmosphere", ActorSpace::Screen, ScenePass::World);
    interfaceRoot = &scene.Create<Actor>(nullptr, "Interface", ActorSpace::Screen, ScenePass::Interface);
    for (size_t i = 0; i < chunks.size(); ++i)
    {
        chunks[i] = &scene.Create<Actor>(staticRoot, "Terrain chunk " + std::to_string(i));
    }
    playerActor = &scene.Create<PlayerActor>(dynamicRoot);
    auto& background = scene.Create<CallbackActor>(
        atmosphereRoot, "Background", ActorSpace::Screen, ScenePass::World, ClipRect{0, 0, 1280, 800},
        [](Renderer& r, const ActorView& view)
        {
            r.Rect(view.origin.x, view.origin.y, 1280, 800, Color(.065f, .085f, .095f));
        });
    background.SetLayer(0);
    targetActor = &scene.Create<CallbackActor>(
        dynamicRoot, "Objective marker", ActorSpace::World, ScenePass::World, ClipRect{-30, -15, 30, 15},
        [](Renderer& r, const ActorView& view)
        {
            float pulse = 1 + std::sin(view.time * 3) * .1f;
            r.Ellipse(view.origin, 26 * pulse, 12 * pulse, Color(.95f, .64f, .28f, .18f));
        });
    targetActor->SetLayer(30);
    auto& hearth = scene.Create<CallbackActor>(
        staticRoot, "Hearth glow", ActorSpace::World, ScenePass::World, ClipRect{-128, -57, 128, 57},
        [](Renderer& r, const ActorView& view)
        {
            for (int i = 7; i > 0; --i)
            {
                r.Ellipse(view.origin, static_cast<float>(i * 18), i * 8.f, Color(.95f, .43f, .12f, .025f));
            }
        });
    hearth.SetPosition({-2, 1.7f});
    hearth.SetLayer(30);
    for (int i = 0; i < 54; ++i)
    {
        scene.Create<AmbientActor>(atmosphereRoot, AmbientActor::Kind::Ash, i);
    }
    for (int i = 0; i < 8; ++i)
    {
        scene.Create<AmbientActor>(atmosphereRoot, AmbientActor::Kind::Fog, i);
    }
    for (int i = 0; i < 12; ++i)
    {
        scene.Create<AmbientActor>(atmosphereRoot, AmbientActor::Kind::EdgeShade, i);
    }

    auto hud = [this](Renderer& r, const ActorView& view)
    {
        r.SetDrawOffset(view.origin);
        DrawHud(r);
        r.SetDrawOffset({});
    };
    auto& hudActor = scene.Create<CallbackActor>(interfaceRoot, "HUD", ActorSpace::Screen, ScenePass::Interface,
                                                 ClipRect{0, 0, 1280, 800}, hud);
    hudActor.SetLayer(80);
    minimapActor = &scene.Create<Actor>(interfaceRoot, "Minimap", ActorSpace::Screen, ScenePass::Interface);
    minimapActor->SetClip({1010, 441, 1254, 715});
    auto& frame = scene.Create<CallbackActor>(minimapActor, "Minimap frame", ActorSpace::Screen, ScenePass::Interface,
                                              ClipRect{1010, 441, 1254, 715},
                                              [this](Renderer& r, const ActorView& view)
                                              {
                                                  r.SetDrawOffset(view.origin);
                                                  DrawMinimap(r);
                                                  r.SetDrawOffset({});
                                              });
    frame.SetLayer(85);
    auto& contents = scene.Create<CallbackActor>(minimapActor, "Minimap contents", ActorSpace::Screen,
                                                 ScenePass::Interface, ClipRect{1023, 477, 1241, 695},
                                                 [this](Renderer& r, const ActorView& view)
                                                 {
                                                     r.SetDrawOffset(view.origin);
                                                     DrawMinimapContents(r);
                                                     r.SetDrawOffset({});
                                                 });
    contents.SetClip({1023, 477, 1241, 695});
    contents.SetLayer(86);
    auto& overlays = scene.Create<CallbackActor>(interfaceRoot, "Dialogs and panels", ActorSpace::Screen,
                                                 ScenePass::Interface, ClipRect{0, 0, 1280, 800},
                                                 [this](Renderer& r, const ActorView& view)
                                                 {
                                                     r.SetDrawOffset(view.origin);
                                                     DrawOverlays(r);
                                                     r.SetDrawOffset({});
                                                 });
    overlays.SetLayer(100);
    auto& frameTiming = scene.Create<CallbackActor>(
        interfaceRoot, "Frame timing", ActorSpace::Screen, ScenePass::Interface, ClipRect{0, 0, 340, 38},
        [this](Renderer& r, const ActorView& view)
        {
            r.Rect(view.origin.x, view.origin.y, 340, 38, Color(.025f, .04f, .055f, .96f));
            r.Text(view.origin.x + 14, view.origin.y + 26, frameTimingText, Color(.36f, .80f, .79f));
        });
    frameTiming.SetPosition({470, 20});
    // 모달 패널보다 위에 표시하여 일시정지/사망 화면에서도 확인할 수 있다.
    frameTiming.SetLayer(110);
}

void TutorialLevel::SpawnBurst(Vec2 position)
{
    bursts.push_back(&scene.Create<BurstActor>(dynamicRoot, position, worldTime));
}
