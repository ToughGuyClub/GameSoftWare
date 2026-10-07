#include "stdafx.h"
#include "TutorialLevel.h"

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
    contacts.Update(ContactBodies(), worldTime,
                    [this](Vec2 a, Vec2 b)
                    {
                        return layout.ClearSight(a, b);
                    });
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
    if (navigation.targetCell != targetCell || navigation.distances.empty() || navigation.avoidsRefuges != avoidRefuges)
    {
        layout.Distances(destination, navigation.distances, avoidRefuges);
        navigation.targetCell = targetCell;
        navigation.avoidsRefuges = avoidRefuges;
    }
    int current = WorldLayout::Index(x, y);
    int best = navigation.distances[current];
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
                int candidate = navigation.distances[WorldLayout::Index(nx, ny)];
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
        const auto* visitor = npc->awareness.Find(playerActor->Id());
        bool canSeeVisitor = visitor && visitor->visible && playerActor->ActiveInHierarchy() &&
                             Length(npc->Position() - PlayerPosition()) <= npc->awareness.Profile().sightRadius &&
                             layout.ClearSight(npc->Position(), PlayerPosition());
        npc->behavior.Decide(npc->Position(), npc->awareness, worldTime, canSeeVisitor && health < growth.MaxHealth());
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
        if (npc->behavior.Role() == NpcRole::Medic && npc->behavior.Activity() == NpcActivity::Treating &&
            canSeeVisitor && Length(npc->Position() - PlayerPosition()) < 1.5f &&
            layout.ClearSight(npc->Position(), PlayerPosition()))
        {
            health = (std::min)(growth.MaxHealth(), health + dt * 14);
        }
    }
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
        dialogue.push_back("네 입구를 순찰합니다. 위협을 목격하거나 소식을 들으면 해당 입구로 이동해 경계합니다.");
        break;
    case NpcRole::Medic:
        dialogue.push_back("의무실과 광장을 오갑니다. 다친 상태로 가까이 오면 직접 확인하고 치료하겠습니다.");
        break;
    case NpcRole::Engineer:
        dialogue.push_back("작업대와 중계 장치를 차례로 점검합니다. 아직 장거리 통신은 연결되지 않았습니다.");
        break;
    case NpcRole::Courier:
        dialogue.push_back(
            std::string(VillageLayout::Villages()[(npc.behavior.Village() + 1) % VillageLayout::Count].name) +
            "까지 왕복합니다. 만난 주민들과만 소식을 교환하므로 전달에는 시간이 걸립니다.");
        break;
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
    dialogueLine = 0;
    ClearInput();
}

void TutorialLevel::ReportDefeat(const Zombie& victim)
{
    contacts.WitnessDefeat({victim.Id(), CharacterKind::Zombie, "감염자", victim.Position(), nullptr}, ContactBodies(),
                           worldTime,
                           [this](Vec2 a, Vec2 b)
                           {
                               return layout.ClearSight(a, b);
                           });
}
