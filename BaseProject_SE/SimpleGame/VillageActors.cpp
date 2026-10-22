#include "stdafx.h"
#include "TutorialLevel.h"
#include <algorithm>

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
        add(Kind::Barrel, c + Vec2(-7, -3), .64f, .64f, 28, Color(1, 1, 1));
        add(Kind::Barrel, c + Vec2(7, 3), .64f, .64f, 28, Color(1, 1, 1));
        add(Kind::Lantern, c + Vec2(-3, -2), .24f, .24f, 15, Color(1, 1, 1));
        add(Kind::Lantern, c + Vec2(3, 2), .24f, .24f, 15, Color(1, 1, 1));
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
    const char* leaders[VillageLayout::Count] = {"알파", "베타", "감마", "델타", "엡실론"};
    const char* roleCodes[] = {"A", "R", "M", "T", "V"};
    const Color colors[] = {Color(.55f, .36f, .28f), Color(.32f, .42f, .48f), Color(.55f, .62f, .54f),
                            Color(.48f, .4f, .22f), Color(.29f, .47f, .43f)};
    villageAdministrators.fill(0);
    for (int village = 0; village < VillageLayout::Count; ++village)
    {
        for (int index = 0; index < VillageLayout::ResidentsPerVillage; ++index)
        {
            NpcRole role = index == 0 ? NpcRole::Administrator : static_cast<NpcRole>(1 + (index - 1) % 4);
            auto routine = MakeVillageRoutine(role, village);
            const int cohort = index == 0 ? 0 : (index - 1) / 4;
            std::rotate(routine.begin(), routine.begin() + cohort % routine.size(), routine.end());
            Vec2 position = routine.front().position + (cohort >= 4 ? Vec2(.4f, .2f) : Vec2());
            std::string name = index == 0 ? leaders[village]
                                          : std::string(roleCodes[static_cast<int>(role)]) + "-" +
                                                std::to_string(village * VillageLayout::ResidentsPerVillage + index);
            auto& npc = scene.Create<NpcActor>(dynamicRoot, position, name, role, village, std::move(routine),
                                               colors[static_cast<int>(role)]);
            npcs.push_back(&npc);
            objects.push_back(&npc);
            if (role == NpcRole::Administrator)
            {
                villageAdministrators[village] = npc.Id();
            }
        }
    }
}
