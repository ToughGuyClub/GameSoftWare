#include "stdafx.h"
#include "TutorialLevel.h"
#include "GuardCombat.h"

namespace
{
    std::string Region(Vec2 p)
    {
        // 화면 기준 방위. 소문은 이동 중인 대상의 실시간 좌표를 알려 주지 않는다.
        int village = VillageLayout::VillageAt(p);
        if (village >= 0)
        {
            return std::string(VillageLayout::Villages()[village].name) + " 부근";
        }
        Vec2 screen = Isometric::Project(p);
        if (std::abs(screen.x) > std::abs(screen.y))
        {
            return screen.x < 0 ? "서쪽 폐허" : "동쪽 폐허";
        }
        return screen.y < 0 ? "북쪽 폐허" : "남쪽 폐허";
    }
}

std::vector<ContactBody> TutorialLevel::ContactBodies() const
{
    std::vector<ContactBody> result;
    result.reserve(1 + npcs.size() + zombies.size());
    if (playerActor->ActiveInHierarchy() && health > 0)
    {
        result.push_back(
            {playerActor->Id(), CharacterKind::Player, "여행자", PlayerPosition(), &playerActor->awareness});
    }
    for (NpcActor* npc : npcs)
    {
        if (npc->ActiveInHierarchy())
        {
            result.push_back({npc->Id(), CharacterKind::Survivor, npc->displayName, npc->Position(), &npc->awareness});
        }
    }
    for (Zombie* zombie : zombies)
    {
        if (zombie->ActiveInHierarchy() && zombie->hp > 0)
        {
            result.push_back({zombie->Id(), CharacterKind::Zombie, "감염자", zombie->Position(), &zombie->awareness});
        }
    }
    return result;
}

void TutorialLevel::UpdateContacts(float dt)
{
    perceptionTime -= dt;
    if (perceptionTime > 0)
    {
        return;
    }
    perceptionTime = .2f;
    // 요청도 대화 직전에 고정하여 한 번의 갱신에서 여러 마을로 연쇄 전달되지 않게 한다.
    std::unordered_map<ActorId, VillageInteraction::Requests> outgoing;
    for (const NpcActor* npc : npcs)
    {
        if (npc->ActiveInHierarchy())
        {
            outgoing.emplace(npc->Id(), npc->interaction.KnownRequests());
        }
    }
    contacts.Update(
        ContactBodies(), worldTime,
        [this](Vec2 a, Vec2 b)
        {
            return layout.ClearSight(a, b);
        },
        [this, &outgoing](ActorId a, ActorId b)
        {
            auto* first = dynamic_cast<NpcActor*>(scene.Find(a));
            auto* second = dynamic_cast<NpcActor*>(scene.Find(b));
            if (!first || !second)
            {
                return;
            }
            first->interaction.Receive(outgoing.at(b), b, worldTime);
            second->interaction.Receive(outgoing.at(a), a, worldTime);
            if (first->interaction.Meet(second->interaction))
            {
                first->lastExchange =
                    second->displayName + "와 보급 교환 · " + std::to_string(static_cast<int>(worldTime)) + "초";
                second->lastExchange =
                    first->displayName + "와 보급 교환 · " + std::to_string(static_cast<int>(worldTime)) + "초";
            }
        });
    for (NpcActor* npc : npcs)
    {
        if (npc->ActiveInHierarchy())
        {
            npc->interaction.ObserveThreats(npc->Id(), npc->awareness, worldTime);
        }
    }
}

Vec2 TutorialLevel::Navigate(Vec2 from, Vec2 destination, CharacterNavigation& navigation, float speed, float dt,
                             bool avoidRefuges) const
{
    int targetX = static_cast<int>(std::floor(destination.x + .5f));
    int targetY = static_cast<int>(std::floor(destination.y + .5f));
    int x = static_cast<int>(std::floor(from.x + .5f)), y = static_cast<int>(std::floor(from.y + .5f));
    if (layout.Blocked(targetX, targetY) || layout.Blocked(x, y) ||
        (avoidRefuges && VillageLayout::IsRefuge(destination)))
    {
        return from;
    }
    int targetCell = WorldLayout::Index(targetX, targetY);
    const std::vector<int>* distances = nullptr;
    if (avoidRefuges)
    {
        // 같은 목표 셀은 공유하고, 캐시가 찬 뒤에도 각 몬스터의 직전 경로를 유지한다.
        // 종전에는 25번째 목표마다 전체 캐시가 지워져 100마리가 매 프레임 BFS를 반복할 수 있었다.
        if (navigation.targetCell != targetCell || navigation.distances.empty() || !navigation.avoidsRefuges)
        {
            auto found = sharedMonsterPaths.find(targetCell);
            if (found != sharedMonsterPaths.end())
            {
                navigation.distances = found->second;
            }
            else
            {
                layout.Distances(destination, navigation.distances, true);
                ++distanceFieldBuilds;
                if (sharedMonsterPaths.size() < 128)
                {
                    sharedMonsterPaths.emplace(targetCell, navigation.distances);
                }
            }
            navigation.targetCell = targetCell;
            navigation.avoidsRefuges = true;
        }
        distances = &navigation.distances;
    }
    else
    {
        if (navigation.targetCell != targetCell || navigation.distances.empty() || navigation.avoidsRefuges)
        {
            layout.Distances(destination, navigation.distances, false);
            ++distanceFieldBuilds;
            navigation.targetCell = targetCell;
            navigation.avoidsRefuges = false;
        }
        distances = &navigation.distances;
    }
    int current = WorldLayout::Index(x, y);
    int best = (*distances)[current];
    if (best < 0)
    {
        return from;
    }
    Vec2 waypoint = destination;
    if (best > 0)
    {
        waypoint = WorldLayout::Position(current);
        const Vec2 offsets[] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
        for (Vec2 offset : offsets)
        {
            int nx = x + static_cast<int>(offset.x), ny = y + static_cast<int>(offset.y);
            if (!layout.Blocked(nx, ny))
            {
                int candidate = (*distances)[WorldLayout::Index(nx, ny)];
                if (candidate >= 0 && candidate < best)
                {
                    best = candidate;
                    waypoint = {static_cast<float>(nx), static_cast<float>(ny)};
                }
            }
        }
    }
    auto stepToward = [&](Vec2 point)
    {
        Vec2 desired = Isometric::Project(point - from);
        float length = Length(desired);
        if (length < .01f)
        {
            return from;
        }
        Vec2 delta = Isometric::UnprojectGround(desired * ((std::min)(speed * dt, length) / length));
        int steps = (std::max)(1, static_cast<int>(std::ceil(Length(delta) / .1f)));
        Vec2 next = from;
        for (int i = 1; i <= steps; ++i)
        {
            Vec2 candidate = from + delta * (static_cast<float>(i) / steps);
            if (!CanStand(candidate, .26f) || (avoidRefuges && VillageLayout::IsRefuge(candidate)))
            {
                return from;
            }
            next = candidate;
        }
        return next;
    };
    Vec2 next = stepToward(waypoint);
    if (Length(next - from) < .00001f)
    {
        next = stepToward(WorldLayout::Position(current));
    }
    return next;
}

void TutorialLevel::UpdateNpcs(float dt)
{
    for (NpcActor* npc : npcs)
    {
        if (!npc->ActiveInHierarchy())
        {
            continue;
        }
        npc->hurt = (std::max)(0.f, npc->hurt - dt);
        npc->counterattack = (std::max)(0.f, npc->counterattack - dt);
        const auto* visitor = npc->awareness.Find(playerActor->Id());
        bool canSeeVisitor = visitor && visitor->visible && playerActor->ActiveInHierarchy() &&
                             Length(npc->Position() - PlayerPosition()) <= npc->awareness.Profile().sightRadius &&
                             layout.ClearSight(npc->Position(), PlayerPosition());
        if (npc->behavior.Role() == NpcRole::Guard && npc->interaction.Ammo() > 4)
        {
            // 출동 결정은 경비 자신이 받은 요청과 자기 마을에 대한 개인 기억만으로 한다.
            bool localDanger = false;
            for (const auto& memory : npc->awareness.Memories())
            {
                if (memory.kind == CharacterKind::Zombie && memory.alive && memory.Confidence(worldTime) >= .15f &&
                    worldTime - memory.observedAt < 15 &&
                    Length(memory.position - VillageLayout::Villages()[npc->behavior.Village()].center) < 16)
                {
                    localDanger = true;
                }
            }
            if (!localDanger)
            {
                for (const auto& request : npc->interaction.KnownRequests())
                {
                    if (request.Valid(worldTime) &&
                        npc->behavior.AcceptSupport(request.village, request.issuedAt, request.expiresAt, worldTime))
                    {
                        break;
                    }
                }
            }
        }
        int ammo = npc->interaction.Ammo();
        bool needsSupplies = npc->behavior.Role() == NpcRole::Guard && ammo <= 4 &&
                             (ammo == 0 || !GuardCombat::SelectTarget(npc->awareness, npc->Position(), worldTime));
        npc->behavior.Decide(npc->Position(), npc->awareness, worldTime, canSeeVisitor && health < growth.MaxHealth(),
                             needsSupplies);
        Vec2 before = npc->Position();
        if (npc->behavior.WantsMove())
        {
            npc->SetPosition(
                Navigate(before, npc->behavior.Destination(), npc->navigation, npc->behavior.MoveSpeed(), dt));
        }
        npc->moving = Length(npc->Position() - before) > .001f;
        if (npc->moving)
        {
            npc->facing = Isometric::Project(npc->Position() - before);
            npc->stride += dt * 8;
        }
        npc->interaction.Work(dt, !npc->moving && npc->behavior.Activity() == NpcActivity::Repairing);
        UpdateGuardCombat(*npc, dt);
        if (npc->behavior.Role() == NpcRole::Medic && npc->behavior.Activity() == NpcActivity::Treating &&
            canSeeVisitor && Length(npc->Position() - PlayerPosition()) < 1.5f &&
            layout.ClearSight(npc->Position(), PlayerPosition()))
        {
            health = (std::min)(growth.MaxHealth(), health + dt * 14);
        }
    }
}

void TutorialLevel::UpdateGuardCombat(NpcActor& npc, float dt)
{
    npc.shotCooldown = (std::max)(0.f, npc.shotCooldown - dt);
    npc.muzzleFlash = (std::max)(0.f, npc.muzzleFlash - dt);
    if (npc.behavior.Role() != NpcRole::Guard || !npc.behavior.AttackTarget())
    {
        return;
    }
    const auto* memory = npc.awareness.Find(npc.behavior.AttackTarget());
    auto* target = dynamic_cast<Zombie*>(scene.Find(npc.behavior.AttackTarget()));
    // 마지막 인식 갱신 이후 벽 뒤로 사라지거나 사망한 상대에게는 발사하지 않는다.
    if (!memory || !memory->visible || !target || !target->ActiveInHierarchy() || target->hp <= 0 ||
        Length(target->Position() - npc.Position()) > GuardCombat::Range ||
        !layout.ClearSight(npc.Position(), target->Position()))
    {
        return;
    }
    Vec2 screenDirection = Isometric::Project(target->Position() - npc.Position());
    float length = Length(screenDirection);
    if (length <= .01f)
    {
        return;
    }
    npc.facing = screenDirection * (1.f / length);
    if (npc.shotCooldown > 0)
    {
        return;
    }
    Vec2 start = npc.Position() + Isometric::UnprojectGround(npc.facing * (std::min)(18.f, length * .5f));
    if (!CanStand(start, .07f) || !layout.ClearSight(npc.Position(), start) || !npc.interaction.ConsumeRound())
    {
        return;
    }
    bolts.push_back(&scene.Create<BoltActor>(dynamicRoot, start, Isometric::UnprojectGround(npc.facing * 620.f), 1.3f,
                                             GuardCombat::Damage, npc.Id(), 23.f));
    npc.shotCooldown = GuardCombat::ShotInterval;
    npc.muzzleFlash = .12f;
}

void TutorialLevel::TalkToNpc(NpcActor& npc)
{
    const ContactBody player{playerActor->Id(), CharacterKind::Player, "여행자", PlayerPosition(),
                             &playerActor->awareness};
    const ContactBody resident{npc.Id(), CharacterKind::Survivor, npc.displayName, npc.Position(), &npc.awareness};
    if (!contacts.Converse(player, resident, worldTime,
                           [this](Vec2 a, Vec2 b)
                           {
                               return layout.ClearSight(a, b);
                           }))
    {
        return;
    }
    // 가까운 대화 자체도 직접 접촉이다. 접근한 프레임에 5Hz 관측을 기다리지 않는다.
    npc.awareness.Observe(npc.Id(), player.id, player.kind, player.name, player.position, worldTime);
    playerActor->awareness.Observe(player.id, npc.Id(), resident.kind, resident.name, resident.position, worldTime);
    const auto& village = VillageLayout::Villages()[npc.behavior.Village()];
    speaker = npc.displayName + " · " + npc.behavior.RoleName();
    dialogue = {std::string(village.name) + " 소속 " + npc.behavior.RoleName() + " " + npc.displayName +
                "입니다. 제가 확인했거나 직접 전해 들은 소식을 나눕니다."};
    switch (npc.behavior.Role())
    {
    case NpcRole::Administrator:
        dialogue.push_back(
            "이 마을의 최고관리자입니다. 집회소와 광장을 시찰하고 주민에게 직접 보고를 받습니다. 다른 마을의 일은 연락원이나 다녀온 사람을 만나야 알 수 있습니다.");
        break;
    case NpcRole::Guard:
        dialogue.push_back(
            "직접 보이는 감염자는 사격합니다. 소문만 들었을 때는 먼저 확인하고, 탄약이 부족하면 관리자에게 돌아가 보급받습니다.");
        dialogue.push_back("현재 탄약 " + std::to_string(npc.interaction.Ammo()) + "발, 감염자 처치 " +
                           std::to_string(npc.defeatedMonsters) + "마리입니다.");
        if (npc.behavior.SupportVillage() >= 0)
        {
            dialogue.push_back(std::string(VillageLayout::Villages()[npc.behavior.SupportVillage()].name) +
                               "의 지원 요청을 받아 출동 중입니다. 현장을 확인한 뒤 우리 마을로 복귀합니다.");
        }
        break;
    case NpcRole::Medic:
        dialogue.push_back("의무실과 광장을 오갑니다. 다친 상태로 가까이 오면 직접 확인하고 치료하겠습니다.");
        dialogue.push_back("대화를 마친 뒤 가까이서 F를 누르면 회복약을 구매합니다. 가격 " +
                           std::to_string(expedition.MedicinePrice(npc.behavior.Village())) +
                           " 크레딧. 마을 평판 30 이상이면 할인해 드립니다.");
        break;
    case NpcRole::Engineer:
        dialogue.push_back("대화를 마친 뒤 가까이서 F를 누르면 부품 3개로 회복약 하나를 제작합니다.");
        dialogue.push_back(
            "작업 중 보급 부품을 정비하고 광장에서 관리자에게 넘깁니다. 그 부품으로 경비의 탄약을 보충하거나 다른 마을과 교역합니다.");
        break;
    case NpcRole::Courier:
        dialogue.push_back(
            "네 마을의 광장을 순회합니다. 관리자를 직접 만나 보급품을 교환하고, 위협 소식과 지원 요청도 만난 사람에게 전합니다.");
        dialogue.push_back("운반 중인 보급품 " + std::to_string(npc.interaction.Cargo()) +
                           "개, 다른 마을에 전달한 횟수 " + std::to_string(npc.interaction.Deliveries()) + "회입니다.");
        break;
    }
    if (npc.behavior.Role() == NpcRole::Administrator)
    {
        dialogue.push_back("보급 창고에는 " + std::to_string(npc.interaction.Stock()) +
                           "개가 있습니다. 연락원에게 받은 물자 " + std::to_string(npc.interaction.ReceivedSupplies()) +
                           "개, 보낸 물자 " + std::to_string(npc.interaction.SentSupplies()) + "개입니다.");
    }
    if (!npc.lastExchange.empty())
    {
        dialogue.push_back("최근 교류: " + npc.lastExchange);
    }
    for (const auto& request : npc.interaction.KnownRequests())
    {
        if (request.Valid(worldTime))
        {
            dialogue.push_back(std::string(VillageLayout::Villages()[request.village].name) +
                               "에서 지원을 요청했다는 소식이 있습니다. " +
                               std::to_string(static_cast<int>(worldTime - request.issuedAt)) +
                               "초 전 요청으로, 도착할 때는 상황이 달라져 있을 수 있습니다.");
        }
    }
    const auto* administrator = npc.awareness.Find(villageAdministrators[npc.behavior.Village()]);
    if (administrator && administrator->alive && administrator->Confidence(worldTime) >= .15f)
    {
        dialogue.push_back("우리 마을의 최고관리자는 " + administrator->name +
                           "입니다. 최근 소식을 모아 보고하고 있습니다.");
    }
    const auto* threat = npc.awareness.Nearest(CharacterKind::Zombie, npc.Position(), worldTime);
    if (threat)
    {
        std::string source =
            threat->hops == 0 ? "제가 직접 본 소식이에요. " : threat->informantName + "에게 들은 소문이에요. ";
        std::string age = std::to_string(static_cast<int>((std::max)(0.f, worldTime - threat->observedAt)));
        dialogue.push_back(source + age + "초 전 " + Region(threat->position) +
                           "에서 감염자가 목격됐어요. 지금도 그곳에 있는지는 알 수 없어요.");
        if (threat->Confidence(worldTime) < .45f)
        {
            dialogue.push_back("시간이 지났거나 여러 사람을 거친 소식이라 정확하지 않을 수 있어요.");
        }
    }
    else
    {
        dialogue.push_back("최근에 확인한 감염자 소식은 없어요. 그렇다고 바깥이 안전하다는 뜻은 아니에요.");
    }
    const auto* acquaintance = npc.awareness.Nearest(CharacterKind::Survivor, npc.Position(), worldTime);
    if (acquaintance)
    {
        std::string source =
            acquaintance->hops == 0 ? "직접 봤어요. " : acquaintance->informantName + "에게 들었어요. ";
        dialogue.push_back(source + acquaintance->name + "의 마지막 소식은 " + Region(acquaintance->position) +
                           "에서 왔어요. 지도에도 그때의 위치만 표시해 둘게요.");
    }
    if (npc.behavior.Role() == NpcRole::Administrator && npc.behavior.Village() == 0)
    {
        dialogue.push_back(
            "감염자를 처치해 경험치를 모으세요. 레벨업마다 포인트 3개를 얻고, C에서 공격력·체력·이동 속도에 직접 배분할 수 있어요.");
    }
    TalkContracts(npc);
    dialogueLine = 0;
    ClearInput();
}

void TutorialLevel::ReportDefeat(const ContactBody& victim)
{
    contacts.WitnessDefeat(victim, ContactBodies(),
                           worldTime,
                           [this](Vec2 a, Vec2 b)
                           {
                               return layout.ClearSight(a, b);
                           });
}
