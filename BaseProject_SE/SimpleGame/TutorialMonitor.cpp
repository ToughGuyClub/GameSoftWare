#include "stdafx.h"
#include "TutorialLevel.h"
#include <algorithm>

namespace
{
    Monitoring::Position Point(Vec2 p)
    {
        return {p.x, p.y};
    }
    std::string VillageId(int index)
    {
        return index < 0 ? "" : "village-" + std::to_string(index);
    }
    const char* RoleCode(NpcRole role)
    {
        switch (role)
        {
        case NpcRole::Administrator:
            return "administrator";
        case NpcRole::Guard:
            return "guard";
        case NpcRole::Medic:
            return "medic";
        case NpcRole::Engineer:
            return "engineer";
        case NpcRole::Courier:
            return "courier";
        default:
            return "unknown";
        }
    }
    const char* ActivityCode(NpcActivity activity)
    {
        switch (activity)
        {
        case NpcActivity::Moving:
            return "moving";
        case NpcActivity::Inspecting:
            return "inspecting";
        case NpcActivity::Patrolling:
            return "patrolling";
        case NpcActivity::Treating:
            return "treating";
        case NpcActivity::Repairing:
            return "repairing";
        case NpcActivity::Delivering:
            return "delivering";
        case NpcActivity::Resting:
            return "resting";
        case NpcActivity::Greeting:
            return "greeting";
        case NpcActivity::Cautious:
            return "cautious";
        case NpcActivity::Retreating:
            return "retreating";
        case NpcActivity::Defending:
            return "defending";
        case NpcActivity::Attacking:
            return "attacking";
        case NpcActivity::Resupplying:
            return "resupplying";
        case NpcActivity::Supporting:
            return "supporting";
        case NpcActivity::Returning:
            return "returning";
        default:
            return "unknown";
        }
    }
}

Monitoring::Snapshot TutorialLevel::CaptureMonitorSnapshot() const
{
    Monitoring::Snapshot result;
    result.worldRevision = monitorWorldRevision;
    result.seed = layout.Seed();
    result.worldTime = worldTime;
    result.mapHalfExtent = WorldLayout::Half + .5f;
    result.mapSide = WorldLayout::Side;
    result.monsterCapacity = MonsterPopulation;
    result.kills = kills;
    result.actors = scene.Size();
    const auto statistics = scene.Stats(ScenePass::World);
    result.submitted = statistics.submitted;
    result.culledBranches = statistics.culledBranches;
    result.simulationState = paused              ? "paused"
                             : health <= 0       ? "player_dead"
                             : help              ? "help"
                             : statsOpen         ? "stats"
                             : journalOpen       ? "journal"
                             : !dialogue.empty() ? "dialogue"
                                                 : "running";
    result.playerId = std::to_string(playerActor->Id());
    result.playerPosition = Point(PlayerPosition());
    result.playerHealth = health;
    result.playerMaxHealth = growth.MaxHealth();
    result.playerLevel = growth.Level();
    result.playerExperience = growth.Experience();
    result.playerPoints = growth.AvailablePoints();
    result.playerMedicine = expedition.Medicine();
    result.playerScrap = expedition.Scrap();
    result.playerCredits = expedition.Credits();
    result.completedContracts = expedition.CompletedCount();
    result.homeVillageId = VillageId(expedition.Home());
    result.saveSucceeded = lastSaveSucceeded;
    result.villages.reserve(VillageLayout::Count);
    for (int i = 0; i < VillageLayout::Count; ++i)
    {
        Monitoring::Village village;
        village.id = VillageId(i);
        village.name = VillageLayout::Villages()[i].name;
        village.center = Point(VillageLayout::Villages()[i].center);
        village.extent = VillageLayout::Extent;
        village.watchRadius = 16;
        village.administratorId = std::to_string(villageAdministrators[i]);
        village.discovered = expedition.Discovered(i);
        village.playerReputation = expedition.Reputation(i);
        village.questStage = static_cast<int>(expedition.Quest(i).stage);
        village.questKills = expedition.Quest(i).kills;
        village.questObjective = ContractObjective(i);
        result.villages.push_back(std::move(village));
    }
    for (const NpcActor* actor : npcs)
    {
        if (actor->PendingDestroy())
        {
            continue;
        }
        Monitoring::Npc npc;
        npc.id = std::to_string(actor->Id());
        npc.name = actor->displayName;
        npc.role = RoleCode(actor->behavior.Role());
        npc.roleLabel = actor->behavior.RoleName();
        npc.activity = ActivityCode(actor->behavior.Activity());
        npc.activityLabel = actor->behavior.ActivityName();
        int home = actor->behavior.Village();
        int current = VillageLayout::VillageAt(actor->Position());
        npc.homeVillageId = VillageId(home);
        npc.currentVillageId = VillageId(current);
        npc.position = Point(actor->Position());
        npc.destination = Point(actor->behavior.Destination());
        npc.active = actor->ActiveInHierarchy();
        npc.moving = actor->moving;
        npc.sightRadius = actor->awareness.Profile().sightRadius;
        npc.health = actor->hp;
        npc.maxHealth = NpcActor::MaxHealth;
        npc.ammunition = actor->interaction.Ammo();
        npc.defeatedMonsters = actor->defeatedMonsters;
        npc.cargo = actor->interaction.Cargo();
        npc.deliveries = actor->interaction.Deliveries();
        npc.supportVillageId = VillageId(actor->behavior.SupportVillage());
        npc.lastExchange = actor->lastExchange;
        for (const auto& request : actor->interaction.KnownRequests())
        {
            npc.helpRequests += request.Valid(worldTime) ? 1 : 0;
        }
        if (npc.active && actor->behavior.SupportVillage() >= 0)
        {
            ++result.villages[actor->behavior.SupportVillage()].supportingGuards;
        }
        for (const CharacterMemory& memory : actor->awareness.Memories())
        {
            float confidence = memory.Confidence(worldTime);
            if (confidence < .15f)
            {
                continue;
            }
            Monitoring::Memory copy;
            copy.subjectId = std::to_string(memory.subject);
            copy.witnessId = std::to_string(memory.witness);
            copy.informantId = std::to_string(memory.informant);
            copy.name = memory.name;
            copy.informantName = memory.informantName;
            copy.kind = memory.kind == CharacterKind::Zombie   ? "monster"
                        : memory.kind == CharacterKind::Player ? "player"
                                                               : "npc";
            copy.position = Point(memory.position);
            copy.ageSeconds = (std::max)(0.f, worldTime - memory.observedAt);
            copy.confidence = confidence;
            copy.hops = memory.hops;
            copy.visible = memory.visible;
            copy.alive = memory.alive;
            npc.visibleCharacters += memory.visible ? 1 : 0;
            npc.knownThreats += memory.kind == CharacterKind::Zombie && memory.alive ? 1 : 0;
            npc.memories.push_back(std::move(copy));
        }
        if (home >= 0 && home < VillageLayout::Count)
        {
            auto& village = result.villages[home];
            ++village.residents;
            village.inactive += npc.active ? 0 : 1;
            village.away += npc.active && current != home ? 1 : 0;
            village.alertedResidents += npc.active && (npc.activity == "cautious" || npc.activity == "retreating" ||
                                                       npc.activity == "defending" || npc.activity == "attacking")
                                            ? 1
                                            : 0;
            if (actor->Id() == villageAdministrators[home])
            {
                village.administratorName = npc.name;
                village.administratorActive = npc.active;
                village.administratorPresent = npc.active && current == home;
                village.supplies = actor->interaction.Stock();
                village.receivedSupplies = actor->interaction.ReceivedSupplies();
                village.sentSupplies = actor->interaction.SentSupplies();
            }
        }
        if (npc.active)
        {
            if (current >= 0)
            {
                ++result.villages[current].present;
                result.villages[current].visitors += home != current ? 1 : 0;
            }
            else
            {
                ++result.npcsOutside;
            }
        }
        result.npcs.push_back(std::move(npc));
    }
    for (const Zombie* actor : zombies)
    {
        if (actor->PendingDestroy() || !actor->ActiveInHierarchy() || actor->hp <= 0)
        {
            continue;
        }
        Monitoring::Monster monster;
        monster.id = std::to_string(actor->Id());
        monster.position = Point(actor->Position());
        monster.health = actor->hp;
        monster.maxHealth = actor->maxHp;
        const auto* target = actor->awareness.Nearest(CharacterKind::Player, actor->Position(), worldTime);
        monster.activity = target ? (target->visible ? "pursuing" : "searching") : "wandering";
        int current = VillageLayout::VillageAt(actor->Position());
        monster.currentVillageId = VillageId(current);
        if (current >= 0)
        {
            ++result.villages[current].monstersInside;
        }
        else
        {
            ++result.monstersOutside;
        }
        for (int i = 0; i < VillageLayout::Count; ++i)
        {
            if (Length(actor->Position() - VillageLayout::Villages()[i].center) <= result.villages[i].watchRadius)
            {
                ++result.villages[i].monstersNearby;
            }
        }
        result.monsters.push_back(std::move(monster));
    }
    for (auto& village : result.villages)
    {
        village.status = !village.administratorActive                                 ? "unmanaged"
                         : village.monstersInside > 0                                 ? "danger"
                         : village.monstersNearby > 0 || village.alertedResidents > 0 ? "watch"
                                                                                      : "quiet";
        int pressure = village.monstersInside * 18 + village.monstersNearby * 4 + village.alertedResidents * 3 +
                       village.inactive * 5 + village.away;
        int support = (std::min)(village.supplies / 8, 12) + village.supportingGuards * 3;
        village.moodScore = (std::max)(0, (std::min)(100, 75 + support - pressure));
        village.moodLabel = village.moodScore >= 70 ? "안정" : village.moodScore >= 40 ? "불안" : "공포";
    }
    return result;
}
