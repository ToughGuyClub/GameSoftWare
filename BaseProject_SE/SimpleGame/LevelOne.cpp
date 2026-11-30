#include "stdafx.h"
#include "TutorialLevel.h"
#include <algorithm>
#include <cctype>
#include <iostream>

namespace
{
    uint32_t Variation(uint32_t seed, uint32_t index)
    {
        uint32_t value = seed ^ (index * 374761393u);
        value = (value ^ (value >> 13)) * 1274126177u;
        return value ^ (value >> 16);
    }
}

TutorialLevel::TutorialLevel(bool freshMap)
{
    Reset(freshMap);
}

void TutorialLevel::BuildWorld()
{
    objects.clear();
    npcs.clear();
    zombies.clear();
    bolts.clear();
    bursts.clear();
    spawnPoints.clear();
    sharedMonsterPaths.clear();
    auto add = [&](Kind kind, Vec2 pos, float w, float d, float h, Color color, bool solid)
    {
        objects.push_back(&scene.Create<PropActor>(ChunkAt(pos), kind, pos, w, d, h, color, solid));
    };
    auto betweenVillages = [](Vec2 p)
    {
        for (int i = 1; i < VillageLayout::Count; ++i)
        {
            Vec2 destination = VillageLayout::Villages()[i].center;
            if (std::abs(destination.x) > std::abs(destination.y))
            {
                if (p.x * destination.x > 0 && std::abs(p.x) < std::abs(destination.x) && std::abs(p.y) <= 12)
                {
                    return true;
                }
            }
            else if (p.y * destination.y > 0 && std::abs(p.y) < std::abs(destination.y) && std::abs(p.x) <= 12)
            {
                return true;
            }
        }
        return false;
    };
    for (int index = 0; index < WorldLayout::Count; ++index)
    {
        Vec2 p = WorldLayout::Position(index);
        unsigned char tile = layout.At(static_cast<int>(p.x), static_cast<int>(p.y));
        scene.Create<TileActor>(ChunkAt(p), p, tile == WorldLayout::Water, tile == WorldLayout::Road);
        uint32_t variant = Variation(layout.Seed(), index) % 6;
        if (tile == WorldLayout::Wall || tile == WorldLayout::Rubble)
        {
            bool wall = tile == WorldLayout::Wall;
            float height = wall ? 36.f + variant * 12.f : 8.f + variant * 3.f;
            Color color(.25f + variant * .008f, .28f + variant * .006f, .29f + variant * .004f);
            add(wall ? Kind::Pillar : Kind::Rubble, p, 1, 1, height, color, true);
        }
        else if (VillageLayout::VillageAt(p, 11) < 0 && betweenVillages(p) && index % 3 == 0 &&
                 layout.CanStand(p, .3f))
        {
            spawnPoints.push_back(p);
        }
    }
    // 생존자는 독립적인 기억과 순찰 경로를 가진 동적 액터다.
    BuildVillages();
    SpawnResidents();
    std::sort(spawnPoints.begin(), spawnPoints.end(),
              [this](Vec2 a, Vec2 b)
              {
                  uint32_t da =
                      Variation(layout.Seed(), WorldLayout::Index(static_cast<int>(a.x), static_cast<int>(a.y)));
                  uint32_t db =
                      Variation(layout.Seed(), WorldLayout::Index(static_cast<int>(b.x), static_cast<int>(b.y)));
                  if (da != db)
                  {
                      return da < db;
                  }
                  return a.x != b.x ? a.x < b.x : a.y < b.y;
              });
    // 외곽 보급품도 이동 가능한 타일 중심에만 배치한다.
    for (size_t i = 12; i < spawnPoints.size(); i += 80)
    {
        add(Kind::Medicine, spawnPoints[i], .65f, .5f, 19, Color(.45f, .48f, .36f), false);
    }
    SpawnWave();
    UpdateContacts(0);
    SelectInteraction();
}

void TutorialLevel::Prepare(Renderer& r)
{
    const char* assets[] = {"warden", "survivor", "guard", "administrator", "infected", "spitter", "rubble_a",
                            "rubble_b", "rubble_c", "pillar", "wall_fragment", "medicine", "cell", "fire_stove", "building",
                            "building_ruined", "workbench", "relay", "barrel", "lantern", "floor", "road"};
    modelCacheSaved = true;
    for (const char* asset : assets)
    {
        modelCacheSaved = r.PreloadModel(asset) && modelCacheSaved;
    }
    const char* characters[] = {"warden", "survivor", "guard", "administrator", "infected", "spitter"};
    const char* clips[] = {"idle", "walk", "run", "attack", "hit"};
    for (const char* character : characters)
    {
        for (const char* clip : clips)
        {
            const int frames = std::string(clip) == "idle" ? 6 : std::string(clip) == "walk" ? 12 :
                               std::string(clip) == "run" ? 10 : std::string(clip) == "attack" ? 8 : 4;
            for (int frame = 0; frame < frames; ++frame)
            {
                std::string asset = std::string(character) + "_" + clip + "_" + std::to_string(frame);
                modelCacheSaved = r.PreloadModel(asset.c_str()) && modelCacheSaved;
            }
        }
    }
    modelsPrepared = true;
    std::cout << (layout.LoadedFromCache() ? "맵 캐시 로드" : "새 랜덤 맵 생성") << " / 시드 " << layout.Seed()
              << " / Ashfall 모델 " << r.LoadedModelCount() << "종 로드" << std::endl;
    if (!layout.CacheSaved() || !modelCacheSaved)
    {
        std::cerr << "맵 캐시 저장 또는 Ashfall 모델 로드 실패: Assets/Models 폴더를 확인하세요."
                  << std::endl;
    }
}

bool TutorialLevel::CanStand(Vec2 p, float radius) const
{
    return layout.CanStand(p, radius);
}

void TutorialLevel::SpawnWave()
{
    int alive = 0;
    for (const Zombie* zPtr : zombies)
    {
        const Zombie& z = *zPtr;
        if (z.hp > 0 && z.ActiveInHierarchy())
        {
            ++alive;
        }
    }
    int wanted = alive == 0 ? MonsterPopulation : (std::min)(12, MonsterPopulation - alive);
    if (wanted <= 0 || spawnPoints.empty())
    {
        return;
    }
    size_t attempts = 0;
    while (wanted > 0 && attempts++ < spawnPoints.size())
    {
        Vec2 p = spawnPoints[static_cast<size_t>(nextSpawn++) % spawnPoints.size()];
        if (Length(p - PlayerPosition()) < 10 || VillageLayout::VillageAt(p, 11) >= 0)
        {
            continue;
        }
        bool crowded = false;
        for (const Zombie* zPtr : zombies)
        {
            const Zombie& z = *zPtr;
            if (z.hp > 0 && z.ActiveInHierarchy() && Length(z.Position() - p) < 2)
            {
                crowded = true;
                break;
            }
        }
        if (crowded)
        {
            continue;
        }
        float hp = 30.f + (std::min)(wave - 1, 4) * 5.f;
        zombies.push_back(&scene.Create<ZombieActor>(dynamicRoot, p, static_cast<float>(nextSpawn % 6), hp));
        --wanted;
    }
}

void TutorialLevel::ClearInput()
{
    keys.fill(false);
    moving = trigger = false;
}

void TutorialLevel::KeyDown(unsigned char key)
{
    unsigned char k = static_cast<unsigned char>(std::tolower(key));
    if (keys[k])
    {
        return;
    }
    keys[k] = true;
    if (k == 27)
    {
        if (journalOpen)
        {
            journalOpen = false;
        }
        else if (statsOpen)
        {
            statsOpen = false;
        }
        else if (help)
        {
            help = false;
        }
        else
        {
            paused = !paused;
            if (paused)
            {
                SaveProgress();
            }
        }
        confirmNewMap = false;
        ClearInput();
        return;
    }
    if (paused)
    {
        if (k == 'n')
        {
            if (confirmNewMap)
            {
                Reset(true);
            }
            else
            {
                confirmNewMap = true;
            }
        }
        return;
    }
    if (health <= 0)
    {
        // 재도전은 맵과 누적 성장치를 보존한다. 적은 계속 남아 있다.
        if (k == 'r')
        {
            health = growth.MaxHealth();
            Vec2 home = VillageLayout::Villages()[expedition.Home()].center;
            playerActor->SetPosition(home);
            camera = home;
            for (Bolt* b : bolts)
            {
                b->Destroy();
            }
            for (Burst* b : bursts)
            {
                b->Destroy();
            }
            bolts.clear();
            bursts.clear();
            hurtTime = 1;
            shotCooldown = perceptionTime = 0;
            ClearInput();
            SelectInteraction();
        }
        return;
    }
    if (k == 'm')
    {
        showMap = !showMap;
        return;
    }
    if (!dialogue.empty())
    {
        if ((k == 'e' || k == 13) && ++dialogueLine >= static_cast<int>(dialogue.size()))
        {
            dialogue.clear();
            ClearInput();
        }
        return;
    }
    if (k == 'j')
    {
        journalOpen = !journalOpen;
        statsOpen = help = false;
        ClearInput();
        return;
    }
    if (journalOpen)
    {
        if (k >= '1' && k <= '5')
        {
            trackedVillage = k - '1';
        }
        return;
    }
    if (k == 'c')
    {
        statsOpen = !statsOpen;
        help = false;
        ClearInput();
        return;
    }
    if (k == 'h')
    {
        help = !help;
        statsOpen = false;
        ClearInput();
        return;
    }
    if (help)
    {
        return;
    }
    if (statsOpen)
    {
        if (k == '1')
        {
            Allocate(PlayerProgress::Stat::Attack);
        }
        if (k == '2')
        {
            Allocate(PlayerProgress::Stat::Vitality);
        }
        if (k == '3')
        {
            Allocate(PlayerProgress::Stat::Mobility);
        }
        return;
    }
    if (k == 'e')
    {
        SelectInteraction();
        Interact();
    }
    if (k == 'q')
    {
        if (health >= growth.MaxHealth())
        {
            notice = "체력이 이미 가득 찼습니다.";
        }
        else if (expedition.UseMedicine())
        {
            health = (std::min)(growth.MaxHealth(), health + 35.f);
            notice = "회복약 사용 · 체력 최대 35 회복";
        }
        else
        {
            notice = "회복약이 없습니다. 보급품을 찾거나 의무병에게 구입하세요.";
        }
        noticeTime = 3;
    }
    if (k == 'f')
    {
        UseVillageService();
    }
    if (k == 'r')
    {
        RestAtVillage();
    }
}

void TutorialLevel::KeyUp(unsigned char key)
{
    keys[static_cast<unsigned char>(std::tolower(key))] = false;
}

void TutorialLevel::Update(float dt)
{
    distanceFieldBuilds = 0;
    if (paused || health <= 0 || help || statsOpen || journalOpen || !dialogue.empty())
    {
        return;
    }
    worldTime += dt;
    elapsed += dt;
    noticeTime = (std::max)(0.f, noticeTime - dt);
    moving = false;
    Vec2 direction(static_cast<float>(keys['d']) - keys['a'], static_cast<float>(keys['s']) - keys['w']);
    if (playerActor->ActiveInHierarchy() && Length(direction) > .01f)
    {
        direction = direction * (1.f / Length(direction));
        if (!mouseAim)
        {
            facing = direction;
        }
        Vec2 delta = Isometric::UnprojectGround(direction * (growth.MoveSpeed() * dt));
        // 이동 능력치가 높아져도 얇은 벽을 건너뛰지 않도록 작은 구간으로 나눈다.
        int steps = (std::max)(1, static_cast<int>(std::ceil(Length(delta) / .1f)));
        Vec2 before = PlayerPosition();
        for (int i = 0; i < steps; ++i)
        {
            Vec2 next = PlayerPosition() + Vec2(delta.x / steps, 0);
            if (CanStand(next))
            {
                playerActor->SetPosition(next);
            }
            next = PlayerPosition() + Vec2(0, delta.y / steps);
            if (CanStand(next))
            {
                playerActor->SetPosition(next);
            }
        }
        float distance = Length(Isometric::Project(PlayerPosition() - before));
        travelled += distance;
        moving = distance > .001f;
        if (moving)
        {
            stride += dt * 10;
        }
    }
    camera = camera + (PlayerPosition() - camera) * (1 - std::exp(-6.f * dt));
    if (mouseAim && Length(mouse - Screen(PlayerPosition(), 45)) > 5)
    {
        facing = (mouse - Screen(PlayerPosition(), 45)) * (1.f / Length(mouse - Screen(PlayerPosition(), 45)));
    }
    UpdateContacts(dt);
    UpdateNpcs(dt);
    UpdateCombat(dt);
    UpdateExploration();
    scene.Update(dt);
    // 씬의 부모 삭제로 함께 제거되는 자식도 비소유 목록에서 먼저 정리한다.
    auto removeDestroyed = [](auto& actors)
    {
        actors.erase(std::remove_if(actors.begin(), actors.end(),
                                    [](const auto* actor)
                                    {
                                        return actor->PendingDestroy();
                                    }),
                     actors.end());
    };
    removeDestroyed(objects);
    removeDestroyed(npcs);
    removeDestroyed(zombies);
    removeDestroyed(bolts);
    removeDestroyed(bursts);
    SelectInteraction();
    CheckTraining();
    scene.FlushDestroyed();
    autosaveTime += dt;
    if (autosaveTime >= 30)
    {
        SaveProgress();
    }
}

void TutorialLevel::SelectInteraction()
{
    selected = -1;
    float best = 1.6f;
    for (int i = 0; i < static_cast<int>(objects.size()); ++i)
    {
        const Object& o = *objects[i];
        if (!o.ActiveInHierarchy() || (o.kind != Kind::Survivor && o.kind != Kind::Medicine && o.kind != Kind::Cell))
        {
            continue;
        }
        float distance = Length(o.Position() - PlayerPosition());
        if (distance >= best)
        {
            continue;
        }
        // 벽 너머의 보급품을 획득하지 않도록 사이 경로도 확인한다.
        bool clear = true;
        for (int step = 1; step <= 8; ++step)
        {
            if (!CanStand(PlayerPosition() + (o.Position() - PlayerPosition()) * (step / 8.f), .08f))
            {
                clear = false;
                break;
            }
        }
        if (clear && distance < best)
        {
            best = distance;
            selected = i;
        }
    }
}

void TutorialLevel::Interact()
{
    if (selected < 0)
    {
        return;
    }
    Object& o = *objects[selected];
    if (!o.ActiveInHierarchy())
    {
        return;
    }
    if (o.kind == Kind::Survivor)
    {
        for (NpcActor* npc : npcs)
        {
            if (npc->Id() == o.Id())
            {
                TalkToNpc(*npc);
                break;
            }
        }
        return;
    }
    if (!expedition.Collect(o.kind == Kind::Medicine))
    {
        notice = "가방이 가득 찼습니다. 회복약을 사용하거나 의뢰에 부품을 전달하세요.";
        noticeTime = 3;
        return;
    }
    if (o.Parent() != dynamicRoot)
    {
        collectedSupplies.insert(SupplyKey(o));
    }
    o.Destroy();
    objects.erase(objects.begin() + selected);
    ++pickups;
    if (o.kind == Kind::Medicine)
    {
        notice = "회복약 획득 · Q 사용 · 보유 " + std::to_string(expedition.Medicine());
        noticeTime = 3;
    }
    else
    {
        AddExperience(10);
        notice = "부품 획득 · 보유 " + std::to_string(expedition.Scrap()) + " · 관리자 의뢰에 사용";
    }
    selected = -1;
    CheckTraining();
}

void TutorialLevel::AddExperience(int amount)
{
    int gained = growth.AddExperience(amount);
    notice = gained > 0
                 ? "레벨 " + std::to_string(growth.Level()) + " 달성! C에서 능력치 포인트를 배분하세요."
                 : (growth.AtLevelCap() ? "현재 성장 상한은 레벨 20입니다." : "경험치 +" + std::to_string(amount));
    noticeTime = gained > 0 ? 6.f : 2.f;
}

void TutorialLevel::Allocate(PlayerProgress::Stat stat)
{
    float oldMax = growth.MaxHealth();
    if (!growth.Allocate(stat))
    {
        return;
    }
    // 최대 체력 투자 시 늘어난 만큼 현재 체력도 보충한다. 레벨업 자체로는 변화하지 않는다.
    health += growth.MaxHealth() - oldMax;
    notice = "능력치 적용 완료 · 남은 포인트 " + std::to_string(growth.AvailablePoints());
    noticeTime = 3;
    CheckTraining();
}

void TutorialLevel::CheckTraining()
{
    if (!trainingComplete && travelled >= 120 && pickups > 0 && kills > 0 && growth.Level() >= 3 &&
        growth.SpentPoints() >= 6)
    {
        trainingComplete = true;
        notice = "제1구역 훈련 완료! 자유롭게 경험치를 더 모을 수 있습니다.";
        noticeTime = 8;
    }
}

bool TutorialLevel::Target(Vec2& position) const
{
    const auto& quest = expedition.Quest(trackedVillage);
    if (quest.stage == ExpeditionProgress::Stage::Delivery)
    {
        position = VillageLayout::Villages()[expedition.DeliveryTarget(trackedVillage)].center;
        return true;
    }
    if (trainingComplete || quest.stage != ExpeditionProgress::Stage::Available)
    {
        // 지도는 마을의 공용 위치를 안내한다. NPC의 현재 위치는 접촉 정보로만 표시한다.
        position = VillageLayout::Villages()[trackedVillage].center;
        return true;
    }
    if (pickups == 0)
    {
        for (const Object* oPtr : objects)
        {
            const Object& o = *oPtr;
            if (o.ActiveInHierarchy() && o.kind == Kind::Medicine)
            {
                position = o.Position();
                return true;
            }
        }
    }
    const auto* knownEnemy = playerActor->awareness.Nearest(CharacterKind::Zombie, PlayerPosition(), worldTime);
    if (knownEnemy)
    {
        position = knownEnemy->position;
        return true;
    }
    return false;
}

std::string TutorialLevel::Objective() const
{
    if (trainingComplete)
    {
        return ContractObjective(trackedVillage);
    }
    if (travelled < 120)
    {
        return "WASD로 광장을 둘러보세요";
    }
    if (pickups == 0)
    {
        return "가까운 보급품에 접근해 E로 획득";
    }
    if (kills == 0)
    {
        return "광장 밖 감염자를 조준하고 처치";
    }
    if (growth.AvailablePoints() > 0)
    {
        return "C 능력치 → 1 / 2 / 3으로 배분";
    }
    if (growth.Level() < 3)
    {
        return "전투로 경험치를 모아 레벨 3 달성";
    }
    return "C를 열어 능력치 포인트 6개 배분";
}

void TutorialLevel::MouseButton(bool down)
{
    if (paused || health <= 0 || !dialogue.empty() || help || statsOpen || journalOpen)
    {
        trigger = false;
        return;
    }
    if (down && (mouse.y > 735 || mouse.y < 180 || (showMap && mouse.x > 1005 && mouse.y > 438)))
    {
        trigger = false;
        return;
    }
    trigger = down;
}

void TutorialLevel::Shoot()
{
    if (shotCooldown > 0 || !playerActor->ActiveInHierarchy())
    {
        return;
    }
    Vec2 worldDirection = Isometric::UnprojectGround(facing);
    Vec2 start = PlayerPosition() + Isometric::UnprojectGround(facing * 17.f);
    for (int step = 1; step <= 8; ++step)
    {
        if (!CanStand(PlayerPosition() + (start - PlayerPosition()) * (step / 8.f), .08f))
        {
            return;
        }
    }
    bolts.push_back(&scene.Create<BoltActor>(dynamicRoot, start, worldDirection * 570.f, 1.45f, growth.Damage(),
                                             playerActor->Id()));
    shotCooldown = .23f;
}

void TutorialLevel::DamageZombie(Zombie& z, float damage, ActorId attacker)
{
    z.hp = (std::max)(0.f, z.hp - damage);
    z.hit = .2f;
    if (attacker == playerActor->Id())
    {
        z.lastPlayerHit = worldTime;
    }
    if (z.hp <= 0)
    {
        ReportDefeat({z.Id(), CharacterKind::Zombie, "감염자", z.Position(), nullptr});
        if (auto* npc = dynamic_cast<NpcActor*>(scene.Find(attacker)))
        {
            ++npc->defeatedMonsters;
        }
        // 경비의 독자 처치는 플레이어 성장에 합산하지 않는다. 최근에 직접 맞힌 적은 협공으로 인정한다.
        if (attacker == playerActor->Id() || worldTime - z.lastPlayerHit <= 8)
        {
            ++kills;
            expedition.RecordKill(z.Position());
            AddExperience(20);
            bool medicine = kills % 3 == 0;
            if (objects.size() < static_cast<size_t>(WorldLayout::Count + 512))
            {
                objects.push_back(&scene.Create<PropActor>(
                    dynamicRoot, medicine ? Kind::Medicine : Kind::Cell, z.Position(),
                    medicine ? .65f : .5f, .5f, medicine ? 19.f : 15.f,
                    medicine ? Color(.45f, .48f, .36f) : Color(.25f, .48f, .60f), false));
            }
        }
    }
}

void TutorialLevel::UpdateCombat(float dt)
{
    shotCooldown = (std::max)(0.f, shotCooldown - dt);
    hurtTime = (std::max)(0.f, hurtTime - dt);
    if (trigger || keys[' '])
    {
        Shoot();
    }
    if (VillageLayout::IsRefuge(PlayerPosition()))
    {
        health = (std::min)(growth.MaxHealth(), health + dt * 12);
    }
    for (Zombie* zPtr : zombies)
    {
        Zombie& z = *zPtr;
        if (z.hp <= 0 || !z.ActiveInHierarchy())
        {
            continue;
        }
        z.cooldown = (std::max)(0.f, z.cooldown - dt);
        z.hit = (std::max)(0.f, z.hit - dt);
        z.moving = false;
        const auto* knownTarget = z.awareness.ZombiePrey(z.Position(), worldTime);
        Vec2 rememberedPosition;
        if (!knownTarget)
        {
            z.wanderTime -= dt;
            if (z.wanderTime <= 0)
            {
                uint32_t choice = Variation(static_cast<uint32_t>(z.Id()), static_cast<uint32_t>(++z.wanderStep));
                Vec2 candidate = z.home + Vec2(static_cast<float>(static_cast<int>(choice % 9) - 4),
                                               static_cast<float>(static_cast<int>((choice / 9) % 9) - 4));
                z.wanderTarget = CanStand(candidate, .3f) && !VillageLayout::IsRefuge(candidate) ? candidate : z.home;
                z.wanderTime = 5.f + choice % 6;
            }
            rememberedPosition = z.wanderTarget;
        }
        else
        {
            rememberedPosition = knownTarget->position;
        }
        z.facing = Isometric::Project(rememberedPosition - z.Position());
        if (Length(rememberedPosition - z.Position()) > .35f)
        {
            Vec2 next = Navigate(z.Position(), rememberedPosition, z.navigation, knownTarget ? 42.f : 22.f, dt, true);
            if (CanStand(next, .26f) && !VillageLayout::IsRefuge(next))
            {
                bool crowded = false;
                for (const Zombie* otherPtr : zombies)
                {
                    const Zombie& other = *otherPtr;
                    if (&other != &z && other.hp > 0 && other.ActiveInHierarchy() &&
                        Length(next - other.Position()) < .44f)
                    {
                        crowded = true;
                        break;
                    }
                }
                if (!crowded)
                {
                    z.moving = Length(next - z.Position()) > .001f;
                    z.SetPosition(next);
                    z.phase += dt * 5;
                }
            }
        }
        // 피해 판정만 실제 충돌 위치를 확인한다. 인식하지 못한 상대를 추적/공격하지 않는다.
        if (!knownTarget || !knownTarget->visible || z.cooldown > 0)
        {
            continue;
        }
        Actor* victim = scene.Find(knownTarget->subject);
        if (!victim || !victim->ActiveInHierarchy() || VillageLayout::IsRefuge(victim->Position()) ||
            Length(victim->Position() - z.Position()) >= .65f || !layout.ClearSight(z.Position(), victim->Position()))
        {
            continue;
        }
        if (victim == playerActor && health > 0 && hurtTime <= 0)
        {
            health = (std::max)(0.f, health - 12);
            hurtTime = .75f;
            z.cooldown = 1;
        }
        else if (auto* npc = dynamic_cast<NpcActor*>(victim))
        {
            if (npc->hurt > 0 || npc->hp <= 0)
            {
                continue;
            }
            z.cooldown = 1;
            npc->hp = (std::max)(0.f, npc->hp - 12);
            npc->hurt = .75f;
            npc->awareness.Observe(npc->Id(), z.Id(), CharacterKind::Zombie, "감염자", z.Position(), worldTime);
            if (npc->hp <= 0)
            {
                ReportDefeat({npc->Id(), CharacterKind::Survivor, npc->displayName, npc->Position(), nullptr});
                npc->Destroy();
            }
            else if (npc->behavior.Role() != NpcRole::Guard || npc->interaction.Ammo() == 0)
            {
                npc->counterattack = .25f;
                npc->facing = Isometric::Project(z.Position() - npc->Position());
                DamageZombie(z, 6, npc->Id());
            }
        }
    }
    for (Bolt* boltPtr : bolts)
    {
        Bolt& bolt = *boltPtr;
        if (!bolt.ActiveInHierarchy())
        {
            continue;
        }
        bolt.life -= dt;
        if (bolt.life <= 0)
        {
            continue;
        }
        Vec2 delta = bolt.velocity * dt;
        int steps = (std::max)(1, static_cast<int>(std::ceil(Length(delta) / .1f)));
        for (int step = 0; step < steps; ++step)
        {
            Vec2 next = bolt.Position() + delta * (1.f / steps);
            if (!CanStand(next, .07f))
            {
                SpawnBurst(bolt.Position());
                bolt.life = 0;
                break;
            }
            bolt.SetPosition(next);
            for (Zombie* zPtr : zombies)
            {
                Zombie& z = *zPtr;
                if (z.hp <= 0 || !z.ActiveInHierarchy() || Length(z.Position() - bolt.Position()) >= .48f)
                {
                    continue;
                }
                DamageZombie(z, bolt.damage, bolt.owner);
                SpawnBurst(z.Position());
                bolt.life = 0;
                break;
            }
            if (bolt.life <= 0)
            {
                break;
            }
        }
    }
    for (Bolt* b : bolts)
    {
        if (b->life <= 0)
        {
            b->Destroy();
        }
    }
    for (Zombie* z : zombies)
    {
        if (z->hp <= 0)
        {
            z->Destroy();
        }
    }
    bolts.erase(std::remove_if(bolts.begin(), bolts.end(),
                               [](const Bolt* b)
                               {
                                   return b->PendingDestroy();
                               }),
                bolts.end());
    zombies.erase(std::remove_if(zombies.begin(), zombies.end(),
                                 [](const Zombie* z)
                                 {
                                     return z->PendingDestroy();
                                 }),
                  zombies.end());
    respawnTime += dt;
    if (zombies.size() < MonsterPopulation && respawnTime >= 3)
    {
        ++wave;
        SpawnWave();
        respawnTime = 0;
    }
}
