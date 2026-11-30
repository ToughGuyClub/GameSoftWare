#pragma once
#include "VillageLayout.h"
#include "RuntimeCache.h"
#include <algorithm>
#include <array>

// 플레이어의 발견과 의뢰 기록. NPC의 인식 정보는 각 NPC가 계속 소유한다.
class ExpeditionProgress
{
public:
    enum class Stage
    {
        Available,
        Hunt,
        Supplies,
        Delivery,
        Complete
    };
    struct Contract
    {
        Stage stage = Stage::Available;
        int kills = 0;
    };
    static constexpr int Capacity = 30;
    static constexpr int HuntGoal = 5;
    static constexpr int SupplyGoal = 3;

    bool Discover(int village)
    {
        if (!ValidVillage(village) || discovered[village])
        {
            return false;
        }
        discovered[village] = true;
        return true;
    }
    bool Discovered(int village) const
    {
        return ValidVillage(village) && discovered[village];
    }
    int DiscoveredCount() const
    {
        return static_cast<int>(std::count(discovered.begin(), discovered.end(), true));
    }
    const Contract& Quest(int village) const
    {
        return contracts.at(village);
    }
    int Reputation(int village) const
    {
        return reputation.at(village);
    }
    int DeliveryTarget(int village) const
    {
        return (village + 1) % VillageLayout::Count;
    }
    int Home() const
    {
        return home;
    }
    void SetHome(int village)
    {
        if (Discovered(village))
        {
            home = village;
        }
    }
    int Medicine() const
    {
        return medicine;
    }
    int Scrap() const
    {
        return scrap;
    }
    int Credits() const
    {
        return credits;
    }
    bool Collect(bool medical)
    {
        if (medicine + scrap >= Capacity)
        {
            return false;
        }
        medical ? ++medicine : ++scrap;
        return true;
    }
    bool UseMedicine()
    {
        if (medicine <= 0)
        {
            return false;
        }
        --medicine;
        return true;
    }
    int MedicinePrice(int village) const
    {
        return Reputation(village) >= 30 ? 6 : 8;
    }
    bool BuyMedicine(int village = 0)
    {
        if (!ValidVillage(village) || credits < MedicinePrice(village) || medicine + scrap >= Capacity)
        {
            return false;
        }
        credits -= MedicinePrice(village);
        ++medicine;
        return true;
    }
    bool CraftMedicine()
    {
        if (scrap < 3)
        {
            return false;
        }
        scrap -= 3;
        ++medicine;
        return true;
    }
    void RecordKill(Vec2 position)
    {
        credits = (std::min)(1000000, credits + 2);
        for (int i = 0; i < VillageLayout::Count; ++i)
        {
            if (Length(position - VillageLayout::Villages()[i].center) <= 32 && contracts[i].stage == Stage::Hunt)
            {
                contracts[i].kills = (std::min)(HuntGoal, contracts[i].kills + 1);
            }
        }
    }
    bool Accept(int village)
    {
        if (!Discovered(village) || contracts[village].stage != Stage::Available)
        {
            return false;
        }
        contracts[village].stage = Stage::Hunt;
        return true;
    }
    // 관리자를 실제로 만난 호출만 진행시킨다. 반환값은 한 번 지급할 경험치다.
    int Report(int village)
    {
        if (!ValidVillage(village))
        {
            return 0;
        }
        Contract& quest = contracts[village];
        if (quest.stage == Stage::Hunt && quest.kills == HuntGoal)
        {
            quest.stage = Stage::Supplies;
            Reward(village, 20);
            return 60;
        }
        if (quest.stage == Stage::Supplies && scrap >= SupplyGoal)
        {
            scrap -= SupplyGoal;
            quest.stage = Stage::Delivery;
            Reward(village, 25);
            return 60;
        }
        return 0;
    }
    int Deliver(int origin, int recipient)
    {
        if (!ValidVillage(origin) || recipient != DeliveryTarget(origin) || contracts[origin].stage != Stage::Delivery)
        {
            return 0;
        }
        contracts[origin].stage = Stage::Complete;
        Reward(origin, 40);
        reputation[recipient] = (std::min)(100, reputation[recipient] + 10);
        return 100;
    }
    int CompletedCount() const
    {
        return static_cast<int>(std::count_if(contracts.begin(), contracts.end(),
                                              [](const Contract& quest)
                                              {
                                                  return quest.stage == Stage::Complete;
                                              }));
    }

    void Write(RuntimeCache::Writer& writer) const
    {
        writer.Put(medicine);
        writer.Put(scrap);
        writer.Put(credits);
        writer.Put(home);
        for (int i = 0; i < VillageLayout::Count; ++i)
        {
            writer.Put(static_cast<int>(discovered[i]));
            writer.Put(reputation[i]);
            writer.Put(static_cast<int>(contracts[i].stage));
            writer.Put(contracts[i].kills);
        }
    }
    bool Read(RuntimeCache::Reader& reader)
    {
        ExpeditionProgress restored;
        if (!reader.Get(restored.medicine) || !reader.Get(restored.scrap) || !reader.Get(restored.credits) ||
            !reader.Get(restored.home) || restored.medicine < 0 || restored.medicine > Capacity || restored.scrap < 0 ||
            restored.scrap > Capacity || restored.medicine + restored.scrap > Capacity || restored.credits < 0 ||
            restored.credits > 1000000 || !ValidVillage(restored.home))
        {
            return false;
        }
        for (int i = 0; i < VillageLayout::Count; ++i)
        {
            int visited = 0, stage = 0;
            Contract& quest = restored.contracts[i];
            if (!reader.Get(visited) || !reader.Get(restored.reputation[i]) || !reader.Get(stage) ||
                !reader.Get(quest.kills) || visited < 0 || visited > 1 || stage < 0 || stage > 4 ||
                restored.reputation[i] < 0 || restored.reputation[i] > 100 || quest.kills < 0 ||
                quest.kills > HuntGoal || (stage > 0 && !visited) || (stage == 0 && quest.kills != 0) ||
                (stage >= 2 && quest.kills != HuntGoal))
            {
                return false;
            }
            restored.discovered[i] = visited != 0;
            quest.stage = static_cast<Stage>(stage);
        }
        if (!restored.Discovered(restored.home))
        {
            return false;
        }
        *this = restored;
        return true;
    }

private:
    std::array<bool, VillageLayout::Count> discovered{};
    std::array<int, VillageLayout::Count> reputation{};
    std::array<Contract, VillageLayout::Count> contracts{};
    int medicine = 2, scrap = 0, credits = 0, home = 0;
    static bool ValidVillage(int village)
    {
        return village >= 0 && village < VillageLayout::Count;
    }
    void Reward(int village, int amount)
    {
        credits = (std::min)(1000000, credits + amount);
        reputation[village] = (std::min)(100, reputation[village] + 10);
    }
};
