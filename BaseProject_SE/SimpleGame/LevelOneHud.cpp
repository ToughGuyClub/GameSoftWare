#include "stdafx.h"
#include "TutorialLevel.h"
#include <algorithm>
#include <cstdio>

namespace
{
    const Color Panel(.025f, .04f, .055f, .96f), Pale(.86f, .86f, .79f);
    const Color Amber(.95f, .61f, .26f), Cyan(.36f, .80f, .79f), Muted(.62f, .70f, .71f);
    std::string Number(float value)
    {
        char buffer[32]{};
        std::snprintf(buffer, sizeof(buffer), "%.0f", value);
        return buffer;
    }
}

void TutorialLevel::SetFrameTiming(double fps, double frameMilliseconds)
{
    char buffer[96]{};
    std::snprintf(buffer, sizeof(buffer), "FPS %.1f    프레임 %.2f ms", fps, frameMilliseconds);
    frameTimingText = buffer;
}

void TutorialLevel::DrawHud(Renderer& r)
{
    r.Rect(24, 20, 355, 172, Panel);
    r.Rect(24, 20, 3, 172, Amber);
    int currentVillage = VillageLayout::VillageAt(PlayerPosition());
    r.Text(42, 50, currentVillage >= 0 ? VillageLayout::Villages()[currentVillage].name : "마을 사이 · 황폐한 전장",
           Pale, true);
    r.Text(42, 78, "레벨 " + std::to_string(growth.Level()) + "    처치 " + std::to_string(kills), Amber);
    r.Text(42, 103, "체력 " + Number(health) + " / " + Number(growth.MaxHealth()), Pale);
    r.Rect(42, 112, 317, 10, Color(.15f, .20f, .23f));
    r.Rect(42, 112, 317 * (health / growth.MaxHealth()), 10, hurtTime > 0 ? Color(.9f, .28f, .23f) : Cyan);
    std::string xp = growth.AtLevelCap()
                         ? "최고 레벨"
                         : std::to_string(growth.Experience()) + " / " + std::to_string(growth.RequiredExperience());
    r.Text(42, 147, "경험치 " + xp, Pale);
    r.Rect(42, 155, 317, 6, Color(.15f, .20f, .23f));
    float ratio = growth.AtLevelCap() ? 1.f : static_cast<float>(growth.Experience()) / growth.RequiredExperience();
    r.Rect(42, 155, 317 * ratio, 6, Amber);
    r.Text(42, 184, "C 능력치    배분 가능 " + std::to_string(growth.AvailablePoints()) + "점",
           growth.AvailablePoints() > 0 ? Amber : Muted);

    r.Rect(826, 20, 428, 164, Panel);
    r.Text(846, 50, trainingComplete ? "훈련 완료 · 자유 사냥" : "성장의 첫걸음", trainingComplete ? Cyan : Amber,
           true);
    r.Text(846, 80, Objective(), Pale);
    bool done[] = {travelled >= 120, pickups > 0, kills > 0, growth.Level() >= 3, growth.SpentPoints() >= 6};
    for (int i = 0; i < 5; ++i)
    {
        r.Rect(846 + i * 77.f, 96, 67, 5, done[i] ? Cyan : Color(.22f, .27f, .28f));
    }
    r.Text(846, 124, "이동 · 획득 · 전투 · 레벨 3 · 배분 6점", Muted);
    int seconds = static_cast<int>(elapsed);
    r.Text(846, 151,
           "경과 " + std::to_string(seconds / 60) + "분 " + std::to_string(seconds % 60) + "초   공세 " +
               std::to_string(wave),
           Muted);
    bool refuge = VillageLayout::IsRefuge(PlayerPosition());
    r.Text(24, 218, refuge ? "마을 광장 · 체력 회복 중" : "마을 외곽 · 감염자 주의", refuge ? Cyan : Amber);

    if (noticeTime > 0)
    {
        r.Rect(310, 241, 660, 65, Panel);
        r.WrappedText(330, 268, 620, notice, Amber);
    }
    bool freeInput = !paused && !help && !statsOpen && dialogue.empty() && health > 0;
    if (freeInput)
    {
        Vec2 targetWorld;
        if (!trainingComplete && growth.AvailablePoints() == 0 && Target(targetWorld))
        {
            Vec2 target = Screen(targetWorld);
            Vec2 marker((std::max)(45.f, (std::min)(1235.f, target.x)),
                        (std::max)(230.f, (std::min)(630.f, target.y - 80)));
            r.Quad(marker + Vec2(0, -7), marker + Vec2(7, 0), marker + Vec2(0, 7), marker + Vec2(-7, 0), Amber);
        }
        if (selected >= 0)
        {
            Vec2 p = Screen(objects[selected]->Position());
            float x = (std::max)(10.f, (std::min)(1070.f, p.x - 70));
            float y = (std::max)(228.f, (std::min)(630.f, p.y - 105));
            r.Rect(x, y, 174, 30, Panel);
            r.Text(x + 12, y + 22, objects[selected]->kind == Kind::Survivor ? "E 대화 / 소식" : "E 보급품 획득",
                   Amber);
        }
        if (mouseAim)
        {
            r.Line(mouse + Vec2(-9, 0), mouse + Vec2(-3, 0), 1, Cyan);
            r.Line(mouse + Vec2(3, 0), mouse + Vec2(9, 0), 1, Cyan);
            r.Line(mouse + Vec2(0, -9), mouse + Vec2(0, -3), 1, Cyan);
            r.Line(mouse + Vec2(0, 3), mouse + Vec2(0, 9), 1, Cyan);
        }
    }
    r.Rect(24, 746, 1230, 34, Panel);
    r.Text(40, 769,
           "WASD 이동 · 마우스 조준 · 클릭 / Space 공격 · E 대화·획득 · C 능력치 · M 지도 · H 안내 · Esc 일시정지",
           Pale);
}

void TutorialLevel::DrawOverlays(Renderer& r)
{
    if (help)
    {
        r.Rect(280, 240, 720, 368, Panel);
        r.Text(306, 278, "마을 생활 테스트 안내", Amber, true);
        r.WrappedText(
            306, 315, 660,
            "네 마을에는 최고관리자·경비병·의무병·정비공·연락원이 한 명씩 있습니다. 이름 아래 행동을 확인하고 E로 대화하세요. 연락원은 마을 사이를 왕복합니다.",
            Pale);
        r.WrappedText(
            306, 390, 660,
            "각 마을 광장에서는 체력이 회복됩니다. 의무병은 가까이 보이는 부상자를 치료합니다. 경비병은 입구를 순찰하며, 정비공은 작업대와 장치를 점검합니다.",
            Pale);
        r.WrappedText(
            306, 465, 660,
            "외곽의 감염자를 처치해 경험치를 얻고 C에서 능력치를 배분하세요. 사망하면 R로 중앙 마을에서 재도전합니다. NPC와 플레이어 간 살상 전투는 다음 단계입니다.",
            Pale);
        r.Text(306, 570, "H / Esc 닫기 · M 전체 지도 · 새 맵: Esc → N 두 번", Muted);
        r.Text(306, 600, "F8 브라우저 모니터 · F9 백그라운드 진행 켜기/끄기", Muted);
    }
    if (statsOpen)
    {
        DrawStats(r);
    }
    if (!dialogue.empty())
    {
        r.Rect(184, 568, 912, 160, Panel);
        r.Text(208, 600, speaker, Amber, true);
        r.WrappedText(208, 634, 856, dialogue[dialogueLine], Pale);
        r.Text(208, 708, "E / Enter 다음", Muted);
    }
    if (health <= 0)
    {
        r.Rect(0, 0, 1280, 800, Color(.12f, 0, 0, .72f));
        r.Text(505, 356, "전투 불능", Color(1, .5f, .4f), true);
        r.Text(370, 401, "R 광장에서 재도전 · 경험치와 능력치는 유지됩니다", Pale);
    }
    if (paused)
    {
        r.Rect(0, 0, 1280, 800, Color(0, 0, 0, .76f));
        r.Text(554, 280, "일시정지", Amber, true);
        r.Text(354, 324, "Esc 계속하기    N 새 랜덤 맵 / 새 캐릭터", Pale);
        r.Text(354, 364, "현재 맵 시드: " + std::to_string(layout.Seed()), Muted);
        r.Text(354, 400, layout.LoadedFromCache() ? "맵: 저장된 캐시에서 로드" : "맵: 신규 생성", Muted);
        r.Text(354, 436,
               layout.CacheSaved() && modelCacheSaved ? "맵 캐시 준비 / Ashfall 모델 로드 완료"
                                                      : "맵 캐시 또는 모델 로드 실패 · 폴더 확인",
               Muted);
        r.WrappedText(354, 478, 590,
                      "성장치는 이번 실행 동안 유지됩니다. 앱을 다시 실행하면 같은 맵에서 새 캐릭터로 시작합니다.",
                      Pale);
        const auto metrics = scene.Stats(ScenePass::World);
        r.Text(354, 655,
               "씬 액터 " + std::to_string(scene.Size()) + " / 방문 " + std::to_string(metrics.visited) + " / 그리기 " +
                   std::to_string(metrics.submitted),
               Muted);
        r.Text(354, 681, "제외된 가지 " + std::to_string(metrics.culledBranches), Muted);
        if (confirmNewMap)
        {
            r.WrappedText(
                354, 552, 590,
                "현재 경험치와 배분을 초기화합니다. N을 한 번 더 누르면 새 맵을 생성하고 저장된 맵 캐시를 교체합니다. Esc로 취소합니다.",
                Amber);
        }
    }
}

void TutorialLevel::DrawStats(Renderer& r)
{
    r.Rect(0, 0, 1280, 800, Color(0, 0, 0, .56f));
    r.Rect(280, 180, 720, 446, Panel);
    r.Rect(280, 180, 720, 3, Cyan);
    r.Text(306, 223, "능력치 배분 · 전투 일시정지", Pale, true);
    r.Text(306, 259,
           "레벨 " + std::to_string(growth.Level()) + "    남은 포인트 " + std::to_string(growth.AvailablePoints()),
           Amber);
    r.Text(306, 289, "레벨업은 포인트만 지급합니다. 원하는 능력치에 직접 투자하세요.", Muted);
    const char* names[] = {"[1] 공격력 +3", "[2] 최대 체력 +20", "[3] 이동 속도 +7"};
    float values[] = {growth.Damage(), growth.MaxHealth(), growth.MoveSpeed()};
    for (int i = 0; i < 3; ++i)
    {
        float y = 313.f + i * 76;
        r.Rect(306, y, 668, 62, Color(.08f, .12f, .15f, .98f));
        r.Text(324, y + 28, names[i], growth.AvailablePoints() > 0 ? Amber : Muted);
        r.Text(664, y + 28, "현재 " + Number(values[i]), Pale);
        r.Text(324, y + 51, "투자 " + std::to_string(growth.Rank(static_cast<PlayerProgress::Stat>(i))) + "점", Muted);
    }
    r.Text(306, 578, "숫자 키를 누를 때마다 1점 적용 · C / Esc 닫기", Pale);
    r.Text(306, 607, "누적 배분 " + std::to_string(growth.SpentPoints()) + "점 / 훈련 목표 6점", Cyan);
}
