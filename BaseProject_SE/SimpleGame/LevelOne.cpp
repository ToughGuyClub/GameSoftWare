#include "stdafx.h"
#include "TutorialLevel.h"
#include <algorithm>
#include <cctype>
#include <iostream>

namespace
{
    const Vec2 Camp(0, 0);
    constexpr float SafeRadius = 4.5f;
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
    zombies.clear();
    bolts.clear();
    bursts.clear();
    spawnPoints.clear();
    auto add = [&](Kind kind, Vec2 pos, float w, float d, float h, Color color, bool solid)
    {
        objects.push_back(&scene.Create<PropActor>(ChunkAt(pos), kind, pos, w, d, h, color, solid));
    };
    for (int index = 0; index < WorldLayout::Count; ++index)
    {
        Vec2 p = WorldLayout::Position(index);
        unsigned char tile = layout.At(static_cast<int>(p.x), static_cast<int>(p.y));
        scene.Create<TileActor>(ChunkAt(p), p, tile == WorldLayout::Water);
        uint32_t variant = Variation(layout.Seed(), index) % 6;
        if (tile == WorldLayout::Wall || tile == WorldLayout::Rubble)
        {
            bool wall = tile == WorldLayout::Wall;
            float height = wall ? 36.f + variant * 12.f : 8.f + variant * 3.f;
            Color color(.25f + variant * .008f, .28f + variant * .006f, .29f + variant * .004f);
            add(wall ? Kind::Pillar : Kind::Rubble, p, 1, 1, height, color, true);
        }
        else if (Length(p) >= 7 && Length(p) < 23 && index % 3 == 0 && layout.CanStand(p, .3f))
        {
            spawnPoints.push_back(p);
        }
    }
    // NPC와 보급품은 비충돌 장식이므로 검증된 바닥 통로를 다시 막지 않는다.
    const Vec2 residents[] = {{-1.5f, .5f}, {-3, 2}, {-1, 3}, {-4, -1}, {1, -2}, {-3, 4}};
    for (Vec2 p : residents)
    {
        add(Kind::Survivor, p, .4f, .4f, 34, Color(.43f, .48f, .38f), false);
    }
    add(Kind::Fire, {-2, 1.7f}, .55f, .55f, 9, Color(.16f, .15f, .13f), false);
    add(Kind::Medicine, {2, 1}, .65f, .5f, 19, Color(.45f, .48f, .36f), false);
    add(Kind::Cell, {2, -1}, .5f, .5f, 15, Color(.25f, .48f, .60f), false);
    std::sort(spawnPoints.begin(), spawnPoints.end(),
              [](Vec2 a, Vec2 b)
              {
                  float da = Length(a), db = Length(b);
                  if (da != db)
                  {
                      return da < db;
                  }
                  return a.x != b.x ? a.x < b.x : a.y < b.y;
              });
    // 외곽 보급품도 이동 가능한 타일 중심에만 배치한다.
    for (size_t i = 12; i < spawnPoints.size(); i += 47)
    {
        add(Kind::Medicine, spawnPoints[i], .65f, .5f, 19, Color(.45f, .48f, .36f), false);
    }
    SpawnWave();
    layout.Distances(PlayerPosition(), distances);
    SelectInteraction();
}

void TutorialLevel::Prepare(Renderer& r)
{
    for (const Object* oPtr : objects)
    {
        const Object& o = *oPtr;
        if (o.kind == Kind::Survivor)
        {
            continue;
        }
        int material = (o.kind == Kind::Pillar || o.kind == Kind::Rubble || o.kind == Kind::Fire) ? 1 : 2;
        r.PreparePrism(o.w, o.d, o.h, o.color, material);
    }
    // 전투 중 드롭 모델도 처음 실행 때 미리 생성한다.
    r.PreparePrism(.65f, .5f, 19, Color(.45f, .48f, .36f), 2);
    r.PreparePrism(.5f, .5f, 15, Color(.25f, .48f, .60f), 2);
    modelCacheSaved = r.SaveModels();
    modelsPrepared = true;
    std::cout << (layout.LoadedFromCache() ? "맵 캐시 로드" : "새 랜덤 맵 생성") << " / 시드 " << layout.Seed()
              << " / 모델 캐시 " << r.LoadedModelCount() << "종 로드" << std::endl;
    if (!layout.CacheSaved() || !modelCacheSaved)
    {
        std::cerr << "캐시 저장 실패: 실행 파일 옆 Cache 폴더의 쓰기 권한을 확인하세요. 현재 게임은 계속 진행됩니다."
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
    int wanted = (std::min)(12, 24 - alive);
    if (wanted <= 0 || spawnPoints.empty())
    {
        return;
    }
    size_t attempts = 0;
    while (wanted > 0 && attempts++ < spawnPoints.size())
    {
        Vec2 p = spawnPoints[static_cast<size_t>(nextSpawn++) % spawnPoints.size()];
        if (Length(p - PlayerPosition()) < 6 || Length(p - Camp) < 6)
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
        if (statsOpen)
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
            playerActor->SetPosition(Camp);
            camera = Camp;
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
            shotCooldown = navigationTime = 0;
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
}

void TutorialLevel::KeyUp(unsigned char key)
{
    keys[static_cast<unsigned char>(std::tolower(key))] = false;
}

void TutorialLevel::Update(float dt)
{
    if (paused || health <= 0 || help || statsOpen || !dialogue.empty())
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
    navigationTime -= dt;
    if (navigationTime <= 0)
    {
        layout.Distances(PlayerPosition(), distances);
        navigationTime = .3f;
    }
    UpdateCombat(dt);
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
    removeDestroyed(zombies);
    removeDestroyed(bolts);
    removeDestroyed(bursts);
    SelectInteraction();
    CheckTraining();
    scene.FlushDestroyed();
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

void TutorialLevel::Say(const std::string& who, std::initializer_list<std::string> lines)
{
    speaker = who;
    dialogue = lines;
    dialogueLine = 0;
    ClearInput();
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
        Say("마라의 훈련 안내",
            {"이곳은 제1구역, 폐허 훈련장입니다. 광장 바깥의 감염자를 처치하고 경험치를 모으세요.",
             "레벨이 오르면 능력치 포인트 3개를 얻습니다. C를 열고 1 공격력, 2 최대 체력, 3 이동 속도에 직접 배분하세요.",
             "보급품 획득, 감염자 처치, 캐릭터 레벨 3과 포인트 6개 배분을 달성하면 훈련 완료입니다. 광장에서는 회복할 수 있습니다."});
        return;
    }
    o.Destroy();
    objects.erase(objects.begin() + selected);
    ++pickups;
    if (o.kind == Kind::Medicine)
    {
        health = (std::min)(growth.MaxHealth(), health + 35.f);
        notice = "회복 보급품 획득 · 체력 최대 35 회복";
        noticeTime = 3;
    }
    else
    {
        AddExperience(10);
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

Vec2 TutorialLevel::Target() const
{
    if (pickups == 0)
    {
        for (const Object* oPtr : objects)
        {
            const Object& o = *oPtr;
            if (o.ActiveInHierarchy() && o.kind == Kind::Medicine)
            {
                return o.Position();
            }
        }
    }
    Vec2 target = Camp;
    float best = 10000;
    for (const Zombie* zPtr : zombies)
    {
        const Zombie& z = *zPtr;
        float distance = Length(z.Position() - PlayerPosition());
        if (z.hp > 0 && z.ActiveInHierarchy() && distance < best)
        {
            best = distance;
            target = z.Position();
        }
    }
    return target;
}

std::string TutorialLevel::Objective() const
{
    if (trainingComplete)
    {
        return "훈련 완료 · 자유 전투와 성장";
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
    if (paused || health <= 0 || !dialogue.empty() || help || statsOpen)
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
    bolts.push_back(&scene.Create<BoltActor>(dynamicRoot, start, worldDirection * 570.f, 1.45f, growth.Damage()));
    shotCooldown = .23f;
}

void TutorialLevel::UpdateCombat(float dt)
{
    shotCooldown = (std::max)(0.f, shotCooldown - dt);
    hurtTime = (std::max)(0.f, hurtTime - dt);
    if (trigger || keys[' '])
    {
        Shoot();
    }
    if (Length(PlayerPosition() - Camp) < SafeRadius)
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
        z.facing = Isometric::Project(PlayerPosition() - z.Position());
        float distance = Length(PlayerPosition() - z.Position());
        if (!playerActor->ActiveInHierarchy() || distance >= 14 || Length(PlayerPosition() - Camp) <= SafeRadius)
        {
            continue;
        }
        if (distance > .65f)
        {
            Vec2 target = PlayerPosition();
            int x = static_cast<int>(std::floor(z.Position().x + .5f)),
                y = static_cast<int>(std::floor(z.Position().y + .5f));
            int current = WorldLayout::Index(x, y);
            if (current < 0 || current >= static_cast<int>(distances.size()))
            {
                continue;
            }
            int best = distances[current];
            if (best < 0)
            {
                continue;
            }
            if (best > 0)
            {
                target = WorldLayout::Position(current);
                const Vec2 neighbors[] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
                for (Vec2 offset : neighbors)
                {
                    int nx = x + static_cast<int>(offset.x), ny = y + static_cast<int>(offset.y);
                    if (layout.Blocked(nx, ny))
                    {
                        continue;
                    }
                    int candidate = distances[WorldLayout::Index(nx, ny)];
                    if (candidate >= 0 && candidate < best)
                    {
                        best = candidate;
                        target = {static_cast<float>(nx), static_cast<float>(ny)};
                    }
                }
            }
            Vec2 desired = Isometric::Project(target - z.Position());
            float length = Length(desired);
            if (length < .01f)
            {
                continue;
            }
            Vec2 delta = Isometric::UnprojectGround(desired * ((std::min)(42.f * dt, length) / length));
            Vec2 next = z.Position() + delta;
            if (!CanStand(next, .26f))
            {
                // 곡선으로 모서리를 자르지 못할 때 현재 타일 중심으로 정렬한다.
                Vec2 center = WorldLayout::Position(current);
                desired = Isometric::Project(center - z.Position());
                length = Length(desired);
                if (length < .01f)
                {
                    continue;
                }
                next = z.Position() + Isometric::UnprojectGround(desired * ((std::min)(42.f * dt, length) / length));
            }
            if (CanStand(next, .26f) && Length(next - Camp) > SafeRadius)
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
                    z.SetPosition(next);
                    z.phase += dt * 5;
                }
            }
        }
        else if (z.cooldown <= 0 && hurtTime <= 0 && CanStand((PlayerPosition() + z.Position()) * .5f, .12f))
        {
            health = (std::max)(0.f, health - 12);
            hurtTime = .75f;
            z.cooldown = 1;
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
                z.hp = (std::max)(0.f, z.hp - bolt.damage);
                z.hit = .2f;
                if (z.hp <= 0)
                {
                    ++kills;
                    AddExperience(20);
                    bool medicine = kills % 3 == 0;
                    if (objects.size() < 4096)
                    {
                        objects.push_back(&scene.Create<PropActor>(
                            dynamicRoot, medicine ? Kind::Medicine : Kind::Cell, z.Position(), medicine ? .65f : .5f,
                            .5f, medicine ? 19.f : 15.f, medicine ? Color(.45f, .48f, .36f) : Color(.25f, .48f, .60f),
                            false));
                    }
                }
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
    if (zombies.size() <= 4 && respawnTime >= 8)
    {
        ++wave;
        SpawnWave();
        respawnTime = 0;
    }
}
