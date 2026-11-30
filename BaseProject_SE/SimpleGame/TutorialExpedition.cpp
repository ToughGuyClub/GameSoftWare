#include "stdafx.h"
#include "TutorialLevel.h"
#include "ExpeditionSave.h"
#include <iostream>

void TutorialLevel::UpdateExploration()
{
    int village = VillageLayout::VillageAt(PlayerPosition());
    if (expedition.Discover(village))
    {
        AddExperience(25);
        notice = std::string(VillageLayout::Villages()[village].name) + " 발견 · 경험치 +25 · 관리자에게 의뢰 받기";
        noticeTime = 5;
    }
}

std::string TutorialLevel::ContractObjective(int village) const
{
    const auto& quest = expedition.Quest(village);
    switch (quest.stage)
    {
    case ExpeditionProgress::Stage::Available:
        return "관리자에게 E 대화로 의뢰 수락";
    case ExpeditionProgress::Stage::Hunt:
        return "마을 반경 32칸 감염자 " + std::to_string(quest.kills) + "/5 처치 후 관리자에게 보고";
    case ExpeditionProgress::Stage::Supplies:
        return "부품 " + std::to_string(expedition.Scrap()) + "/3개를 모아 관리자에게 전달";
    case ExpeditionProgress::Stage::Delivery:
        return std::string(VillageLayout::Villages()[expedition.DeliveryTarget(village)].name) +
               " 관리자에게 서신 전달";
    case ExpeditionProgress::Stage::Complete:
        return "지역 의뢰 완료 · 다른 마을 탐험";
    }
    return {};
}

void TutorialLevel::TalkContracts(NpcActor& npc)
{
    if (npc.behavior.Role() != NpcRole::Administrator)
    {
        return;
    }
    const int village = npc.behavior.Village();
    for (int origin = 0; origin < VillageLayout::Count; ++origin)
    {
        int reward = expedition.Deliver(origin, village);
        if (reward > 0)
        {
            AddExperience(reward);
            dialogue.push_back(std::string(VillageLayout::Villages()[origin].name) +
                               "의 서신을 직접 받았습니다. 연락로 확보에 감사드립니다. 경험치 +100, 크레딧 +40.");
            npc.lastExchange = std::string("플레이어가 전달한 ") + VillageLayout::Villages()[origin].name + "의 서신";
        }
    }
    // 관리자와 만난 경우에만 본 마을의 의뢰를 수락하거나 한 단계를 보고한다.
    if (expedition.Accept(village))
    {
        dialogue.push_back(
            "첫 의뢰를 맡아 주세요. 이 마을 중심에서 32칸 이내 감염자 5마리를 처치한 뒤 돌아오세요. 경험치 60, 크레딧 20을 지급합니다.");
    }
    else
    {
        int reward = expedition.Report(village);
        if (reward > 0)
        {
            AddExperience(reward);
            if (expedition.Quest(village).stage == ExpeditionProgress::Stage::Supplies)
            {
                dialogue.push_back(
                    "토벌 보고를 확인했습니다. 경험치 +60, 크레딧 +20. 다음으로 감염자가 떨어뜨린 부품 3개를 가져오세요.");
            }
            else
            {
                npc.interaction.ReceivePlayerSupplies();
                dialogue.push_back(
                    "부품 3개를 받았습니다. 경험치 +60, 크레딧 +25. 이제 이 서신을 다음 마을 관리자에게 직접 전해 주세요.");
            }
        }
    }
    dialogue.push_back("현재 의뢰 · " + ContractObjective(village));
    dialogue.push_back("이 마을 평판 " + std::to_string(expedition.Reputation(village)) + " · 보유 크레딧 " +
                       std::to_string(expedition.Credits()));
}

void TutorialLevel::UseVillageService()
{
    SelectInteraction();
    NpcActor* npc = selected >= 0 ? dynamic_cast<NpcActor*>(objects[selected]) : nullptr;
    noticeTime = 3;
    if (!npc || !npc->ActiveInHierarchy() || npc->hp <= 0)
    {
        notice = "가까운 의무병에게 F 구매 · 정비공에게 F 제작";
        return;
    }
    if (npc->behavior.Role() == NpcRole::Medic)
    {
        int village = npc->behavior.Village();
        int price = expedition.MedicinePrice(village);
        notice = expedition.BuyMedicine(village)
                     ? "회복약 구매 · 크레딧 -" + std::to_string(price) + " · Q 사용"
                     : "구매 실패 · 가방 여유와 크레딧 " + std::to_string(price) + "개가 필요합니다.";
    }
    else if (npc->behavior.Role() == NpcRole::Engineer)
    {
        notice = expedition.CraftMedicine() ? "회복약 제작 · 부품 3개 사용 · Q 사용"
                                            : "제작에 부품 3개가 필요합니다. 감염자 전리품을 회수하세요.";
    }
    else
    {
        notice = "E로 소식과 의뢰 확인 · 의무병에게 회복약 구매 · 정비공에게 제작";
    }
}

void TutorialLevel::RestAtVillage()
{
    int village = VillageLayout::VillageAt(PlayerPosition());
    noticeTime = 4;
    if (village < 0 || Length(PlayerPosition() - VillageLayout::Villages()[village].center) > 3.5f)
    {
        notice = "마을 중앙 광장 3.5칸 이내에서 R로 휴식하고 부활 거점을 지정하세요.";
        return;
    }
    for (const auto& memory : playerActor->awareness.Memories())
    {
        if (memory.kind == CharacterKind::Zombie && memory.alive && memory.visible &&
            worldTime - memory.observedAt < 1 && Length(memory.position - PlayerPosition()) < 8)
        {
            notice = "가까운 감염자가 보입니다. 위협이 사라진 뒤 휴식하세요.";
            return;
        }
    }
    expedition.Discover(village);
    expedition.SetHome(village);
    health = growth.MaxHealth();
    ClearInput();
    notice = std::string(VillageLayout::Villages()[village].name) + " 휴식 완료 · 체력 회복 · 부활 거점 지정";
    SaveProgress();
}

int TutorialLevel::SupplyKey(const Object& object) const
{
    Vec2 p = object.Position();
    return WorldLayout::Index(static_cast<int>(std::round(p.x)), static_cast<int>(std::round(p.y))) * 2 +
           (object.kind == Kind::Medicine ? 0 : 1);
}

bool TutorialLevel::SaveProgress()
{
    ExpeditionSave save;
    save.seed = layout.Seed();
    save.growth = growth;
    save.expedition = expedition;
    save.position = PlayerPosition();
    save.health = health;
    save.worldTime = worldTime;
    save.travelled = travelled;
    save.kills = kills;
    save.pickups = pickups;
    save.collected = collectedSupplies;
    lastSaveSucceeded = RuntimeCache::Save(L"expedition.save", 1, save.Encode());
    autosaveTime = 0;
    if (!lastSaveSucceeded)
    {
        notice = "탐험 기록 저장 실패 · 실행 파일 옆 Cache 폴더 쓰기 권한을 확인하세요.";
        noticeTime = 8;
        std::cerr << notice << std::endl;
    }
    return lastSaveSucceeded;
}

bool TutorialLevel::LoadProgress()
{
    std::vector<unsigned char> bytes;
    ExpeditionSave save;
    if (!RuntimeCache::Load(L"expedition.save", 1, bytes) || !save.Decode(bytes, layout.Seed()))
    {
        return false;
    }
    growth = save.growth;
    expedition = save.expedition;
    health = save.health;
    worldTime = elapsed = save.worldTime;
    travelled = save.travelled;
    kills = save.kills;
    pickups = save.pickups;
    collectedSupplies = std::move(save.collected);
    Vec2 position = CanStand(save.position) ? save.position : VillageLayout::Villages()[expedition.Home()].center;
    playerActor->SetPosition(position);
    camera = position;
    // 고정 보급품만 재생성을 막는다. 사냥 전리품은 적과 함께 새 시뮬레이션에서 생성된다.
    for (Object* object : objects)
    {
        if ((object->kind == Kind::Medicine || object->kind == Kind::Cell) &&
            collectedSupplies.count(SupplyKey(*object)) != 0)
        {
            object->Destroy();
        }
    }
    objects.erase(std::remove_if(objects.begin(), objects.end(),
                                 [](const Object* object)
                                 {
                                     return object->PendingDestroy();
                                 }),
                  objects.end());
    scene.FlushDestroyed();
    SelectInteraction();
    CheckTraining();
    return true;
}
