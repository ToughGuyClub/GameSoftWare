#include "ExpeditionProgress.h"
#include "ExpeditionSave.h"
#include <iostream>
#include <stdexcept>

void Require(bool condition, const char* message)
{
    if (!condition)
    {
        throw std::runtime_error(message);
    }
}

int main()
{
    ExpeditionProgress progress;
    Require(!progress.Accept(0), "Must discover the village first");
    Require(progress.Discover(0) && !progress.Discover(0), "Discovery is awarded once");
    Require(!progress.Discover(-1) && !progress.Discover(5), "Invalid village rejected");
    progress.RecordKill({0, 0});
    Require(progress.Accept(0) && !progress.Accept(0), "Accept once");
    Require(progress.Quest(0).kills == 0, "Earlier kills do not complete a new contract");
    progress.RecordKill({55, 0});
    Require(progress.Quest(0).kills == 0, "Distant kills do not count");
    Require(progress.Report(0) == 0, "Unfinished hunt has no reward");
    for (int i = 0; i < 8; ++i)
    {
        progress.RecordKill({15, 0});
    }
    Require(progress.Quest(0).kills == 5 && progress.Report(0) == 60, "Hunt caps and rewards once");
    Require(progress.Report(0) == 0, "Supply stage requires inventory");
    for (int i = 0; i < 3; ++i)
    {
        Require(progress.Collect(false), "Collect supplies");
    }
    Require(progress.Report(0) == 60 && progress.Scrap() == 0, "Donation consumes supplies");
    Require(progress.Report(0) == 0, "Donation cannot be claimed twice");
    Require(progress.Deliver(0, 2) == 0, "Wrong recipient rejected");
    Require(progress.Deliver(0, 1) == 100 && progress.Deliver(0, 1) == 0, "Delivery rewarded once");
    Require(progress.CompletedCount() == 1 && progress.Reputation(0) == 30, "Reputation follows completed work");
    int beforePurchase = progress.Credits();
    Require(progress.MedicinePrice(0) == 6 && progress.MedicinePrice(2) == 8, "Reputation discount is local");
    Require(progress.BuyMedicine(0) && progress.Credits() == beforePurchase - 6, "Discounted purchase charged once");
    Require(!progress.BuyMedicine(-1), "Invalid shop rejected");
    progress.SetHome(4);
    Require(progress.Home() == 0, "Undiscovered home rejected");
    progress.Discover(4);
    progress.SetHome(4);
    Require(progress.Home() == 4, "Discovered home accepted");
    while (progress.Collect(false))
    {
    }
    int credits = progress.Credits();
    Require(!progress.BuyMedicine() && progress.Credits() == credits, "Full bag cannot spend money");
    Require(progress.CraftMedicine(), "Crafting frees space in full bag");
    Require(progress.Medicine() + progress.Scrap() == 28, "Crafting inventory accounting");
    while (progress.UseMedicine())
    {
    }
    Require(!progress.UseMedicine(), "Medicine never becomes negative");
    ExpeditionSave save;
    save.seed = 42;
    save.expedition = progress;
    save.growth.AddExperience(180);
    save.growth.Allocate(PlayerProgress::Stat::Vitality);
    save.position = {12, -3};
    save.health = 118;
    save.collected = {18, 30};
    ExpeditionSave loaded;
    const auto bytes = save.Encode();
    Require(loaded.Decode(bytes, 42), "Valid save round trip");
    Require(loaded.growth.TotalExperience() == 180 && loaded.growth.AvailablePoints() == 5 &&
                loaded.growth.MaxHealth() == 120,
            "XP and manual allocation restored");
    Require(loaded.expedition.CompletedCount() == 1 && loaded.expedition.Home() == 4 &&
                loaded.collected == save.collected,
            "Quest rewards, home and consumed supplies persist");
    Require(!loaded.Decode(bytes, 43), "Save is bound to its map seed");
    for (size_t length = 0; length < bytes.size(); ++length)
    {
        std::vector<unsigned char> truncated(bytes.begin(), bytes.begin() + length);
        Require(!loaded.Decode(truncated, 42), "Truncated save rejected");
    }
    Require(loaded.growth.TotalExperience() == 180, "Failed load preserves previous state");
    auto trailing = bytes;
    trailing.push_back(0);
    Require(!loaded.Decode(trailing, 42), "Unexpected trailing data rejected");
    PlayerProgress growth;
    Require(!growth.Restore(0, 1, 0, 0), "Save cannot grant unearned points");
    Require(!growth.Restore(-1, 0, 0, 0), "Negative saved XP rejected");
    Require(growth.Restore(107000, 57, 0, 0) && growth.AtLevelCap() && growth.TotalExperience() == 107000,
            "Large cap-reaching reward round trips");
    std::cout << "PASS: discovery, local contracts, single rewards, inventory, services, respawn home\n";
    std::cout << "PASS: save round trip, truncation, wrong seed, invalid points, level cap\n";
}
