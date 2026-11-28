#pragma once

// 레벨은 배분 포인트만 지급한다. 실제 능력치는 플레이어가 선택해서 올린다.
class PlayerProgress
{
public:
    enum class Stat
    {
        Attack,
        Vitality,
        Mobility
    };

    int Level() const
    {
        return level;
    }
    int Experience() const
    {
        return experience;
    }
    int TotalExperience() const
    {
        return totalExperience;
    }
    int RequiredExperience() const
    {
        return 60 + (level - 1) * 40;
    }
    int AvailablePoints() const
    {
        return points;
    }
    int SpentPoints() const
    {
        return attack + vitality + mobility;
    }
    int Rank(Stat stat) const
    {
        return stat == Stat::Attack ? attack : (stat == Stat::Vitality ? vitality : mobility);
    }
    float Damage() const
    {
        return 10.0f + attack * 3.0f;
    }
    float MaxHealth() const
    {
        return 100.0f + vitality * 20.0f;
    }
    float MoveSpeed() const
    {
        return 145.0f + mobility * 7.0f;
    }
    bool AtLevelCap() const
    {
        return level >= 20;
    }

    int AddExperience(int amount)
    {
        if (amount <= 0 || AtLevelCap())
        {
            return 0;
        }
        // 보상 입력을 제한하여 누적값의 오버플로를 방지한다.
        amount = amount > 100000 ? 100000 : amount;
        experience += amount;
        totalExperience += amount;
        int gained = 0;
        while (!AtLevelCap() && experience >= RequiredExperience())
        {
            experience -= RequiredExperience();
            ++level;
            points += 3;
            ++gained;
        }
        if (AtLevelCap())
        {
            experience = 0;
        }
        return gained;
    }

    bool Allocate(Stat stat)
    {
        if (points <= 0 || (stat != Stat::Attack && stat != Stat::Vitality && stat != Stat::Mobility))
        {
            return false;
        }
        --points;
        if (stat == Stat::Attack)
        {
            ++attack;
        }
        else if (stat == Stat::Vitality)
        {
            ++vitality;
        }
        else
        {
            ++mobility;
        }
        return true;
    }

    bool Restore(int total, int attackRank, int vitalityRank, int mobilityRank)
    {
        if (total < 0 || total > 120000 || attackRank < 0 || vitalityRank < 0 || mobilityRank < 0 ||
            attackRank > 57 || vitalityRank > 57 || mobilityRank > 57)
        {
            return false;
        }
        PlayerProgress restored;
        restored.AddExperience(total);
        int spent = attackRank + vitalityRank + mobilityRank;
        if (spent > restored.points)
        {
            return false;
        }
        restored.totalExperience = total;
        restored.attack = attackRank;
        restored.vitality = vitalityRank;
        restored.mobility = mobilityRank;
        restored.points -= spent;
        *this = restored;
        return true;
    }

private:
    int level = 1, experience = 0, totalExperience = 0, points = 0;
    int attack = 0, vitality = 0, mobility = 0;
};
