#include "stdafx.h"
#include "TutorialLevel.h"

void TutorialLevel::BuildVillages()
{
    for (int i = 0; i < VillageLayout::Count; ++i)
    {
        const auto& village = VillageLayout::Villages()[i];
        Vec2 c = village.center;
        auto add = [&](Kind kind, Vec2 p, float w, float d, float h, Color color)
        {
            objects.push_back(&scene.Create<PropActor>(ChunkAt(p), kind, p, w, d, h, color, kind == Kind::Building));
        };
        int building = 0;
        for (Vec2 offset : VillageLayout::HouseOffsets())
        {
            add(Kind::Building, c + offset, 3, 3, 66.f + building++ * 5, Color(.29f + i * .02f, .33f, .35f - i * .02f));
        }
        add(Kind::Fire, c + Vec2(-2, 2), .55f, .55f, 9, Color(.16f, .15f, .13f));
        add(Kind::Workbench, c + Vec2(6.35f, -4.25f), .7f, .6f, 20, Color(.25f, .32f, .33f));
        add(Kind::Workbench, c + Vec2(6.35f, 7.75f), .7f, .6f, 20, Color(.25f, .32f, .33f));
        add(Kind::Relay, c + Vec2(3, -2), .6f, .6f, 38, Color(.24f, .3f, .32f));
        add(Kind::Medicine, c + Vec2(-5, 8), .65f, .5f, 19, Color(.45f, .48f, .36f));
        add(Kind::Medicine, c + Vec2(2, 1), .65f, .5f, 19, Color(.45f, .48f, .36f));
        add(Kind::Cell, c + Vec2(2, -1), .5f, .5f, 15, Color(.25f, .48f, .60f));
        auto& sign = scene.Create<CallbackActor>(
            ChunkAt(c), "Village sign", ActorSpace::World, ScenePass::World, ClipRect{-120, -32, 120, 5},
            [i](Renderer& r, const ActorView& view)
            {
                r.Rect(view.origin.x - 90, view.origin.y - 30, 180, 28, Color(.025f, .045f, .05f, .88f));
                r.Text(view.origin.x - 80, view.origin.y - 9, VillageLayout::Villages()[i].name, Color(.8f, .75f, .5f));
            });
        sign.SetPosition(c + Vec2(0, -3));
        sign.SetLayer(45);
    }
}

void TutorialLevel::SpawnResidents()
{
    const char* names[VillageLayout::Count][VillageLayout::ResidentsPerVillage] = {
        {"알파", "R-12", "M-04", "T-07", "V-11"},
        {"베타", "R-22", "M-14", "T-17", "V-21"},
        {"감마", "R-32", "M-24", "T-27", "V-31"},
        {"델타", "R-42", "M-34", "T-37", "V-41"}};
    const Color colors[] = {Color(.55f, .36f, .28f), Color(.32f, .42f, .48f), Color(.55f, .62f, .54f),
                            Color(.48f, .4f, .22f), Color(.29f, .47f, .43f)};
    villageAdministrators.fill(0);
    for (int village = 0; village < VillageLayout::Count; ++village)
    {
        for (int index = 0; index < VillageLayout::ResidentsPerVillage; ++index)
        {
            NpcRole role = static_cast<NpcRole>(index);
            auto routine = MakeVillageRoutine(role, village);
            Vec2 position = routine.front().position;
            auto& npc = scene.Create<NpcActor>(dynamicRoot, position, names[village][index], role, village,
                                               std::move(routine), colors[index]);
            npcs.push_back(&npc);
            objects.push_back(&npc);
            if (role == NpcRole::Administrator)
            {
                villageAdministrators[village] = npc.Id();
            }
        }
    }
}
