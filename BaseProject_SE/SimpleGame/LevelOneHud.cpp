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
    r.Text(846, 50, trainingComplete ? VillageLayout::Villages()[trackedVillage].name : "성장의 첫걸음",
           trainingComplete ? Cyan : Amber, true);
    r.WrappedText(846, 78, 382, Objective(), Pale);
    bool done[] = {travelled >= 120, pickups > 0, kills > 0, growth.Level() >= 3, growth.SpentPoints() >= 6};
    for (int i = 0; i < 5; ++i)
    {
        r.Rect(846 + i * 77.f, 110, 67, 5, done[i] ? Cyan : Color(.22f, .27f, .28f));
    }
    r.Text(846, 139, "J 탐험 일지 · 1~5 마을 추적", Muted);
    int seconds = static_cast<int>(elapsed);
    r.Text(846, 169,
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
    r.Text(24, 240,
           "회복약 " + std::to_string(expedition.Medicine()) + " · 부품 " + std::to_string(expedition.Scrap()) +
               " · 크레딧 " + std::to_string(expedition.Credits()),
           Pale);
    bool freeInput = !paused && !help && !statsOpen && !journalOpen && dialogue.empty() && health > 0;
    if (freeInput)
    {
        Vec2 targetWorld;
        if (Target(targetWorld))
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
    r.Text(
        40, 769,
        "WASD 이동 · 클릭/Space 공격 · E 대화·획득 · Q 회복약 · F 구매·제작 · R 휴식 · J 일지 · C 능력치 · M 지도 · H 안내",
        Pale);
}

void TutorialLevel::DrawOverlays(Renderer& r)
{
    if (help)
    {
        r.Rect(280, 240, 720, 368, Panel);
        r.Text(306, 278, "폐허 탐험 안내", Amber, true);
        r.WrappedText(
            306, 315, 660,
            "다섯 마을에 주민이 20명씩 생활합니다. E로 관리자에게 토벌·부품 보급·서신 전달 의뢰를 받으세요. J 일지에서 1~5로 추적할 마을을 선택합니다.",
            Pale);
        r.WrappedText(
            306, 390, 660,
            "Q 회복약 사용. 의무병 옆 F 구매, 정비공 옆 F 제작. 부품 3개로 회복약을 만듭니다. 마을 평판 30 이상이면 회복약 가격이 할인됩니다.",
            Pale);
        r.WrappedText(
            306, 465, 660,
            "광장 중앙에서 R로 쉬면 부활 거점이 지정됩니다. 사망 후 R로 그곳에서 재도전하세요. 경험치와 수동 배분은 보존됩니다. 소식은 가까이 만나야 전달됩니다.",
            Pale);
        r.Text(306, 570, "H / Esc 닫기 · M 전체 지도 · 새 맵: Esc → N 두 번", Muted);
        r.Text(306, 600, "F8 브라우저 모니터 · F9 백그라운드 진행 켜기/끄기", Muted);
    }
    if (journalOpen)
    {
        DrawJournal(r);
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
        r.Text(370, 401, "R 지정 거점에서 재도전 · 경험치와 능력치 보존", Pale);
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
        r.WrappedText(
            354, 478, 590,
            "30초마다, 휴식·일시정지·정상 종료 시 탐험 기록을 저장합니다. 성장·의뢰·가방·거점을 복원하며 NPC와 몬스터의 생활은 재실행 시 초기화됩니다.",
            Pale);
        r.Text(354, 622, lastSaveSucceeded ? "탐험 기록 저장 완료" : "저장 실패 · Cache 폴더 권한 확인",
               lastSaveSucceeded ? Cyan : Amber);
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

void TutorialLevel::DrawJournal(Renderer& r)
{
    r.Rect(0, 0, 1280, 800, Color(0, 0, 0, .7f));
    r.Rect(120, 100, 1040, 610, Panel);
    r.Rect(120, 100, 1040, 3, Cyan);
    r.Text(150, 143, "탐험 일지 · 일시정지", Pale, true);
    r.Text(150, 176,
           "발견 " + std::to_string(expedition.DiscoveredCount()) + "/5 · 지역 의뢰 완료 " +
               std::to_string(expedition.CompletedCount()) + "/5 · 부활 거점 " +
               VillageLayout::Villages()[expedition.Home()].name,
           Cyan);
    r.Text(150, 209,
           "가방 " + std::to_string(expedition.Medicine() + expedition.Scrap()) + "/30 · 회복약 " +
               std::to_string(expedition.Medicine()) + " · 부품 " + std::to_string(expedition.Scrap()) + " · 크레딧 " +
               std::to_string(expedition.Credits()),
           Pale);
    for (int i = 0; i < VillageLayout::Count; ++i)
    {
        float y = 230.f + i * 70;
        r.Rect(145, y, 990, 64, i == trackedVillage ? Color(.12f, .23f, .25f) : Color(.06f, .1f, .12f));
        std::string name = "[" + std::to_string(i + 1) + "] " + VillageLayout::Villages()[i].name;
        r.Text(160, y + 24, name + (expedition.Discovered(i) ? " · 발견" : " · 미방문"), Pale);
        r.Text(945, y + 24, "평판 " + std::to_string(expedition.Reputation(i)), Cyan);
        r.Text(175, y + 51, ContractObjective(i), i == trackedVillage ? Amber : Muted);
    }
    r.WrappedText(
        150, 609, 970,
        "토벌은 수락 후 해당 마을 중심 반경 32칸의 처치만 집계합니다. 보상과 서신 전달은 관리자에게 직접 E로 보고하세요.",
        Muted);
    r.Text(150, 663, "의무병 F 구매 · 정비공 F 제작(부품 3) · 평판 30부터 회복약 할인", Pale);
    r.Text(150, 694, "1~5 추적할 마을 선택 · J / Esc 닫기", Amber);
}
